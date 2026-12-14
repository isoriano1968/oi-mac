/*
 * This file and its contents are supplied under the terms of the
 * Common Development and Distribution License ("CDDL"), version 1.0.
 * You may only use this file in accordance with the terms of version
 * 1.0 of the CDDL.
 *
 * A full copy of the text of the CDDL should have accompanied this
 * source.  A copy of the CDDL is also available via the Internet at
 * http://www.illumos.org/license/CDDL.
 */

/*
 * Copyright 2026 isoriano1968
 */

/*
 * The proplib(3) subset of <prop/proplib.h>: reference counted objects,
 * dictionaries kept in insertion order, and the XML property list format
 * (<dict>, <key>, <string>, <integer>, <data> in base64, <true/>,
 * <false/>) for the database file.
 */

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

#include <prop/proplib.h>

struct _prop_object {
	prop_type_t	po_type;
	unsigned int	po_ref;
	/* string, keysym (the key), data */
	char		*po_str;
	void		*po_data;
	size_t		po_size;
	/* number */
	int64_t		po_num;
	bool		po_unsigned;
	/* bool */
	bool		po_bool;
	/* keysym: the value; dictionary: the keysyms */
	prop_object_t	po_value;
	prop_object_t	*po_keys;
	size_t		po_nkeys;
};

struct _prop_iter {
	prop_dictionary_t pi_dict;
	size_t		pi_next;
};

static prop_object_t
prop_new(prop_type_t type)
{
	prop_object_t po = calloc(1, sizeof (*po));

	if (po != NULL) {
		po->po_type = type;
		po->po_ref = 1;
	}
	return (po);
}

prop_type_t
prop_object_type(prop_object_t po)
{
	return (po == NULL ? PROP_TYPE_UNKNOWN : po->po_type);
}

void
prop_object_retain(prop_object_t po)
{
	if (po != NULL)
		po->po_ref++;
}

void
prop_object_release(prop_object_t po)
{
	size_t i;

	if (po == NULL || --po->po_ref > 0)
		return;
	for (i = 0; i < po->po_nkeys; i++)
		prop_object_release(po->po_keys[i]);
	free(po->po_keys);
	prop_object_release(po->po_value);
	free(po->po_str);
	free(po->po_data);
	free(po);
}

/*
 * ------------------------------------------------------------------
 * dictionaries
 * ------------------------------------------------------------------
 */

prop_dictionary_t
prop_dictionary_create(void)
{
	return (prop_new(PROP_TYPE_DICTIONARY));
}

static prop_dictionary_keysym_t
prop_dict_find(prop_dictionary_t d, const char *key, size_t *idx)
{
	size_t i;

	if (prop_object_type(d) != PROP_TYPE_DICTIONARY || key == NULL)
		return (NULL);
	for (i = 0; i < d->po_nkeys; i++) {
		if (strcmp(d->po_keys[i]->po_str, key) == 0) {
			if (idx != NULL)
				*idx = i;
			return (d->po_keys[i]);
		}
	}
	return (NULL);
}

prop_object_t
prop_dictionary_get(prop_dictionary_t d, const char *key)
{
	prop_dictionary_keysym_t ks = prop_dict_find(d, key, NULL);

	return (ks == NULL ? NULL : ks->po_value);
}

bool
prop_dictionary_set(prop_dictionary_t d, const char *key, prop_object_t po)
{
	prop_dictionary_keysym_t ks;
	prop_object_t *keys;

	if (prop_object_type(d) != PROP_TYPE_DICTIONARY || po == NULL ||
	    key == NULL)
		return (false);
	if ((ks = prop_dict_find(d, key, NULL)) != NULL) {
		prop_object_retain(po);
		prop_object_release(ks->po_value);
		ks->po_value = po;
		return (true);
	}
	if ((ks = prop_new(PROP_TYPE_DICT_KEYSYM)) == NULL)
		return (false);
	if ((ks->po_str = strdup(key)) == NULL) {
		free(ks);
		return (false);
	}
	keys = realloc(d->po_keys, (d->po_nkeys + 1) * sizeof (*keys));
	if (keys == NULL) {
		prop_object_release(ks);
		return (false);
	}
	prop_object_retain(po);
	ks->po_value = po;
	d->po_keys = keys;
	d->po_keys[d->po_nkeys++] = ks;
	return (true);
}

void
prop_dictionary_remove(prop_dictionary_t d, const char *key)
{
	size_t i;
	prop_dictionary_keysym_t ks = prop_dict_find(d, key, &i);

	if (ks == NULL)
		return;
	memmove(&d->po_keys[i], &d->po_keys[i + 1],
	    (d->po_nkeys - i - 1) * sizeof (*d->po_keys));
	d->po_nkeys--;
	prop_object_release(ks);
}

prop_object_t
prop_dictionary_get_keysym(prop_dictionary_t d, prop_dictionary_keysym_t ks)
{
	(void) d;
	return (prop_object_type(ks) == PROP_TYPE_DICT_KEYSYM ?
	    ks->po_value : NULL);
}

const char *
prop_dictionary_keysym_value(prop_dictionary_keysym_t ks)
{
	return (prop_object_type(ks) == PROP_TYPE_DICT_KEYSYM ?
	    ks->po_str : NULL);
}

prop_object_iterator_t
prop_dictionary_iterator(prop_dictionary_t d)
{
	prop_object_iterator_t it;

	if (prop_object_type(d) != PROP_TYPE_DICTIONARY)
		return (NULL);
	if ((it = calloc(1, sizeof (*it))) == NULL)
		return (NULL);
	prop_object_retain(d);
	it->pi_dict = d;
	return (it);
}

prop_object_t
prop_object_iterator_next(prop_object_iterator_t it)
{
	if (it == NULL || it->pi_next >= it->pi_dict->po_nkeys)
		return (NULL);
	return (it->pi_dict->po_keys[it->pi_next++]);
}

void
prop_object_iterator_release(prop_object_iterator_t it)
{
	if (it == NULL)
		return;
	prop_object_release(it->pi_dict);
	free(it);
}

/*
 * ------------------------------------------------------------------
 * values
 * ------------------------------------------------------------------
 */

static prop_object_t
prop_number_new(int64_t v, bool uns)
{
	prop_object_t po = prop_new(PROP_TYPE_NUMBER);

	if (po != NULL) {
		po->po_num = v;
		po->po_unsigned = uns;
	}
	return (po);
}

static prop_object_t
prop_string_new(const char *s)
{
	prop_object_t po = prop_new(PROP_TYPE_STRING);

	if (po != NULL && (po->po_str = strdup(s)) == NULL) {
		free(po);
		po = NULL;
	}
	return (po);
}

static prop_object_t
prop_bool_new(bool v)
{
	prop_object_t po = prop_new(PROP_TYPE_BOOL);

	if (po != NULL)
		po->po_bool = v;
	return (po);
}

prop_data_t
prop_data_create_nocopy(const void *p, size_t len)
{
	/* a copy all the same: the callers' buffers may be static */
	return (prop_data_create_copy(p, len));
}

prop_data_t
prop_data_create_copy(const void *p, size_t len)
{
	prop_object_t po = prop_new(PROP_TYPE_DATA);

	if (po == NULL)
		return (NULL);
	if ((po->po_data = malloc(len > 0 ? len : 1)) == NULL) {
		free(po);
		return (NULL);
	}
	if (len > 0)
		memcpy(po->po_data, p, len);
	po->po_size = len;
	return (po);
}

/* set a new object and drop the creator's reference */
static bool
prop_dictionary_set_new(prop_dictionary_t d, const char *key,
    prop_object_t po)
{
	bool ok;

	if (po == NULL)
		return (false);
	ok = prop_dictionary_set(d, key, po);
	prop_object_release(po);
	return (ok);
}

bool
prop_dictionary_set_bool(prop_dictionary_t d, const char *key, bool v)
{
	return (prop_dictionary_set_new(d, key, prop_bool_new(v)));
}

bool
prop_dictionary_set_int(prop_dictionary_t d, const char *key, int v)
{
	return (prop_dictionary_set_new(d, key, prop_number_new(v, false)));
}

bool
prop_dictionary_set_int32(prop_dictionary_t d, const char *key, int32_t v)
{
	return (prop_dictionary_set_new(d, key, prop_number_new(v, false)));
}

bool
prop_dictionary_set_uint(prop_dictionary_t d, const char *key,
    unsigned int v)
{
	return (prop_dictionary_set_new(d, key, prop_number_new(v, true)));
}

bool
prop_dictionary_set_uint16(prop_dictionary_t d, const char *key, uint16_t v)
{
	return (prop_dictionary_set_new(d, key, prop_number_new(v, true)));
}

bool
prop_dictionary_set_string(prop_dictionary_t d, const char *key,
    const char *s)
{
	return (prop_dictionary_set_new(d, key, prop_string_new(s)));
}

bool
prop_dictionary_set_string_nocopy(prop_dictionary_t d, const char *key,
    const char *s)
{
	return (prop_dictionary_set_string(d, key, s));
}

bool
prop_dictionary_set_data(prop_dictionary_t d, const char *key,
    const void *p, size_t len)
{
	return (prop_dictionary_set_new(d, key, prop_data_create_copy(p, len)));
}

bool
prop_dictionary_get_uint(prop_dictionary_t d, const char *key,
    unsigned int *vp)
{
	prop_object_t po = prop_dictionary_get(d, key);

	if (prop_object_type(po) != PROP_TYPE_NUMBER || po->po_num < 0 ||
	    po->po_num > UINT32_MAX)
		return (false);
	*vp = (unsigned int)po->po_num;
	return (true);
}

bool
prop_dictionary_get_uint16(prop_dictionary_t d, const char *key,
    uint16_t *vp)
{
	prop_object_t po = prop_dictionary_get(d, key);

	if (prop_object_type(po) != PROP_TYPE_NUMBER || po->po_num < 0 ||
	    po->po_num > UINT16_MAX)
		return (false);
	*vp = (uint16_t)po->po_num;
	return (true);
}

const void *
prop_data_value(prop_data_t po)
{
	return (prop_object_type(po) == PROP_TYPE_DATA ? po->po_data : NULL);
}

size_t
prop_data_size(prop_data_t po)
{
	return (prop_object_type(po) == PROP_TYPE_DATA ? po->po_size : 0);
}

const char *
prop_string_value(prop_string_t po)
{
	return (prop_object_type(po) == PROP_TYPE_STRING ? po->po_str : NULL);
}

bool
prop_string_equals_string(prop_string_t po, const char *s)
{
	return (prop_object_type(po) == PROP_TYPE_STRING &&
	    strcmp(po->po_str, s) == 0);
}

int64_t
prop_number_signed_value(prop_number_t po)
{
	return (prop_object_type(po) == PROP_TYPE_NUMBER ? po->po_num : 0);
}

bool
prop_bool_true(prop_bool_t po)
{
	return (prop_object_type(po) == PROP_TYPE_BOOL && po->po_bool);
}

/*
 * ------------------------------------------------------------------
 * XML property list
 * ------------------------------------------------------------------
 */

static const char b64[] =
	"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static void
xml_indent(FILE *f, int depth)
{
	while (depth-- > 0)
		(void) fputc('\t', f);
}

static void
xml_text(FILE *f, const char *s)
{
	for (; *s != '\0'; s++) {
		switch (*s) {
		case '&': (void) fputs("&amp;", f); break;
		case '<': (void) fputs("&lt;", f); break;
		case '>': (void) fputs("&gt;", f); break;
		case '"': (void) fputs("&quot;", f); break;
		default: (void) fputc(*s, f); break;
		}
	}
}

static void
xml_object(FILE *f, prop_object_t po, int depth)
{
	const uint8_t *p;
	size_t i, n;
	uint32_t v;

	switch (prop_object_type(po)) {
	case PROP_TYPE_DICTIONARY:
		xml_indent(f, depth);
		(void) fputs("<dict>\n", f);
		for (i = 0; i < po->po_nkeys; i++) {
			xml_indent(f, depth + 1);
			(void) fputs("<key>", f);
			xml_text(f, po->po_keys[i]->po_str);
			(void) fputs("</key>\n", f);
			xml_object(f, po->po_keys[i]->po_value, depth + 1);
		}
		xml_indent(f, depth);
		(void) fputs("</dict>\n", f);
		break;
	case PROP_TYPE_STRING:
		xml_indent(f, depth);
		(void) fputs("<string>", f);
		xml_text(f, po->po_str);
		(void) fputs("</string>\n", f);
		break;
	case PROP_TYPE_NUMBER:
		xml_indent(f, depth);
		if (po->po_unsigned)
			(void) fprintf(f, "<integer>0x%llx</integer>\n",
			    (unsigned long long)po->po_num);
		else
			(void) fprintf(f, "<integer>%lld</integer>\n",
			    (long long)po->po_num);
		break;
	case PROP_TYPE_BOOL:
		xml_indent(f, depth);
		(void) fputs(po->po_bool ? "<true/>\n" : "<false/>\n", f);
		break;
	case PROP_TYPE_DATA:
		xml_indent(f, depth);
		(void) fputs("<data>", f);
		p = po->po_data;
		for (i = 0; i < po->po_size; i += 3) {
			n = po->po_size - i;
			v = (uint32_t)p[i] << 16;
			if (n > 1)
				v |= (uint32_t)p[i + 1] << 8;
			if (n > 2)
				v |= p[i + 2];
			(void) fputc(b64[(v >> 18) & 63], f);
			(void) fputc(b64[(v >> 12) & 63], f);
			(void) fputc(n > 1 ? b64[(v >> 6) & 63] : '=', f);
			(void) fputc(n > 2 ? b64[v & 63] : '=', f);
		}
		(void) fputs("</data>\n", f);
		break;
	default:
		break;
	}
}

char *
prop_dictionary_externalize(prop_dictionary_t d)
{
	char *buf = NULL;
	size_t len = 0;
	FILE *f;

	if (prop_object_type(d) != PROP_TYPE_DICTIONARY)
		return (NULL);
	if ((f = open_memstream(&buf, &len)) == NULL)
		return (NULL);
	(void) fputs("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
	    "<!DOCTYPE plist PUBLIC \"-//Apple Computer//DTD PLIST 1.0//EN\" "
	    "\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
	    "<plist version=\"1.0\">\n", f);
	xml_object(f, d, 0);
	(void) fputs("</plist>\n", f);
	if (fclose(f) != 0) {
		free(buf);
		return (NULL);
	}
	return (buf);
}

bool
prop_dictionary_externalize_to_file(prop_dictionary_t d, const char *path)
{
	char tmp[1024], *xml;
	size_t len;
	int fd, e;

	if ((xml = prop_dictionary_externalize(d)) == NULL)
		return (false);
	if (snprintf(tmp, sizeof (tmp), "%s.XXXXXX", path) >=
	    (int)sizeof (tmp)) {
		free(xml);
		errno = ENAMETOOLONG;
		return (false);
	}
	if ((fd = mkstemp(tmp)) == -1) {
		free(xml);
		return (false);
	}
	len = strlen(xml);
	if (write(fd, xml, len) != (ssize_t)len || fsync(fd) != 0 ||
	    fchmod(fd, 0644) != 0 || close(fd) != 0 ||
	    rename(tmp, path) != 0) {
		e = errno;
		(void) close(fd);
		(void) unlink(tmp);
		free(xml);
		errno = e;
		return (false);
	}
	free(xml);
	return (true);
}

/* the parser: a cursor in the whole file */
struct xml {
	const char	*x_p;
	const char	*x_end;
};

static void
xml_skip(struct xml *x)
{
	for (;;) {
		while (x->x_p < x->x_end && isspace((unsigned char)*x->x_p))
			x->x_p++;
		/* <?xml ...?>, <!DOCTYPE ...>, <!-- ... --> */
		if (x->x_end - x->x_p >= 2 && x->x_p[0] == '<' &&
		    (x->x_p[1] == '?' || x->x_p[1] == '!')) {
			const char *e = memchr(x->x_p, '>',
			    x->x_end - x->x_p);
			if (e == NULL) {
				x->x_p = x->x_end;
				return;
			}
			x->x_p = e + 1;
			continue;
		}
		return;
	}
}

/* the next tag's name, without the angle brackets, into buf */
static bool
xml_tag(struct xml *x, char *buf, size_t len)
{
	const char *e;
	size_t n;

	xml_skip(x);
	if (x->x_p >= x->x_end || *x->x_p != '<')
		return (false);
	if ((e = memchr(x->x_p, '>', x->x_end - x->x_p)) == NULL)
		return (false);
	n = e - x->x_p - 1;
	if (n >= len)
		return (false);
	memcpy(buf, x->x_p + 1, n);
	buf[n] = '\0';
	x->x_p = e + 1;
	return (true);
}

/* the text before </name>, entities resolved; malloc'd */
static char *
xml_content(struct xml *x, const char *name)
{
	char close[32], *s, *d;
	const char *e, *p;
	size_t cl;

	(void) snprintf(close, sizeof (close), "</%s>", name);
	cl = strlen(close);
	for (e = x->x_p; e + cl <= x->x_end; e++) {
		if (memcmp(e, close, cl) == 0)
			break;
	}
	if (e + cl > x->x_end)
		return (NULL);
	if ((s = malloc(e - x->x_p + 1)) == NULL)
		return (NULL);
	for (p = x->x_p, d = s; p < e; ) {
		if (*p == '&') {
			if (strncmp(p, "&amp;", 5) == 0) {
				*d++ = '&'; p += 5; continue;
			} else if (strncmp(p, "&lt;", 4) == 0) {
				*d++ = '<'; p += 4; continue;
			} else if (strncmp(p, "&gt;", 4) == 0) {
				*d++ = '>'; p += 4; continue;
			} else if (strncmp(p, "&quot;", 6) == 0) {
				*d++ = '"'; p += 6; continue;
			} else if (strncmp(p, "&apos;", 6) == 0) {
				*d++ = '\''; p += 6; continue;
			}
		}
		*d++ = *p++;
	}
	*d = '\0';
	x->x_p = e + cl;
	return (s);
}

static prop_object_t
xml_data(const char *s)
{
	prop_object_t po;
	uint8_t *buf;
	size_t n = 0;
	uint32_t v = 0;
	int bits = 0;
	const char *c;

	if ((buf = malloc(strlen(s) * 3 / 4 + 3)) == NULL)
		return (NULL);
	for (; *s != '\0' && *s != '='; s++) {
		if ((c = strchr(b64, *s)) == NULL || *s == '\0')
			continue;	/* white space */
		v = (v << 6) | (uint32_t)(c - b64);
		if ((bits += 6) >= 8) {
			bits -= 8;
			buf[n++] = (v >> bits) & 0xff;
		}
	}
	po = prop_data_create_copy(buf, n);
	free(buf);
	return (po);
}

static prop_object_t xml_parse(struct xml *, const char *);

static prop_object_t
xml_dict(struct xml *x)
{
	prop_dictionary_t d = prop_dictionary_create();
	prop_object_t po;
	char tag[32], *key;

	if (d == NULL)
		return (NULL);
	for (;;) {
		if (!xml_tag(x, tag, sizeof (tag)))
			goto fail;
		if (strcmp(tag, "/dict") == 0)
			return (d);
		if (strcmp(tag, "key") != 0 ||
		    (key = xml_content(x, "key")) == NULL)
			goto fail;
		if (!xml_tag(x, tag, sizeof (tag)) ||
		    (po = xml_parse(x, tag)) == NULL) {
			free(key);
			goto fail;
		}
		if (!prop_dictionary_set(d, key, po)) {
			free(key);
			prop_object_release(po);
			goto fail;
		}
		free(key);
		prop_object_release(po);
	}
fail:
	prop_object_release(d);
	return (NULL);
}

/* the object whose opening tag was just read */
static prop_object_t
xml_parse(struct xml *x, const char *tag)
{
	prop_object_t po = NULL;
	char *s, *end;
	int64_t v;

	if (strcmp(tag, "dict") == 0)
		return (xml_dict(x));
	if (strcmp(tag, "dict/") == 0)
		return (prop_dictionary_create());
	if (strcmp(tag, "true/") == 0)
		return (prop_bool_new(true));
	if (strcmp(tag, "false/") == 0)
		return (prop_bool_new(false));
	if (strcmp(tag, "string") == 0 || strcmp(tag, "integer") == 0 ||
	    strcmp(tag, "data") == 0) {
		if ((s = xml_content(x, tag)) == NULL)
			return (NULL);
		if (tag[0] == 's') {
			po = prop_string_new(s);
		} else if (tag[0] == 'i') {
			errno = 0;
			v = strtoll(s, &end, 0);
			if (errno == 0 && end != s)
				po = prop_number_new(v,
				    strncmp(s, "0x", 2) == 0);
		} else {
			po = xml_data(s);
		}
		free(s);
	}
	return (po);
}

prop_dictionary_t
prop_dictionary_internalize(const char *xml)
{
	prop_dictionary_t d = NULL;
	struct xml x;
	char tag[32];

	if (xml == NULL)
		return (NULL);
	x.x_p = xml;
	x.x_end = xml + strlen(xml);
	if (xml_tag(&x, tag, sizeof (tag)) &&
	    strncmp(tag, "plist", 5) == 0 &&
	    xml_tag(&x, tag, sizeof (tag)) && strcmp(tag, "dict") == 0)
		d = xml_dict(&x);
	return (d);
}

prop_dictionary_t
prop_dictionary_internalize_from_file(const char *path)
{
	prop_dictionary_t d;
	char *buf;
	FILE *f;
	long len;

	if ((f = fopen(path, "r")) == NULL)
		return (NULL);
	if (fseek(f, 0, SEEK_END) != 0 || (len = ftell(f)) < 0 ||
	    fseek(f, 0, SEEK_SET) != 0 || (buf = malloc(len + 1)) == NULL) {
		(void) fclose(f);
		return (NULL);
	}
	if (fread(buf, 1, len, f) != (size_t)len) {
		free(buf);
		(void) fclose(f);
		return (NULL);
	}
	(void) fclose(f);
	buf[len] = '\0';
	d = prop_dictionary_internalize(buf);
	free(buf);
	return (d);
}
