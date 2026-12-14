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
 * <prop/proplib.h>: the part of NetBSD's proplib(3) that btdevctl(8)
 * and bthcid(8) use: dictionaries of dictionaries, data, strings,
 * numbers and booleans, kept as XML property lists (the format NetBSD
 * writes, so /var/db/btdevctl.plist and /var/db/bthcid.keys read the
 * same on both).  Not a general proplib: no arrays, no ioctl transport
 * (btdevctl talks to bthub with a fixed structure, <netbt/bthub_io.h>).
 */

#ifndef _PROP_PROPLIB_H
#define	_PROP_PROPLIB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef	__cplusplus
extern "C" {
#endif

typedef enum {
	PROP_TYPE_UNKNOWN = 0,
	PROP_TYPE_BOOL,
	PROP_TYPE_NUMBER,
	PROP_TYPE_STRING,
	PROP_TYPE_DATA,
	PROP_TYPE_DICTIONARY,
	PROP_TYPE_DICT_KEYSYM
} prop_type_t;

typedef struct _prop_object *prop_object_t;
typedef struct _prop_object *prop_dictionary_t;
typedef struct _prop_object *prop_data_t;
typedef struct _prop_object *prop_string_t;
typedef struct _prop_object *prop_number_t;
typedef struct _prop_object *prop_bool_t;
typedef struct _prop_object *prop_dictionary_keysym_t;
typedef struct _prop_iter *prop_object_iterator_t;

prop_type_t	prop_object_type(prop_object_t);
void		prop_object_retain(prop_object_t);
void		prop_object_release(prop_object_t);

prop_dictionary_t prop_dictionary_create(void);
prop_object_t	prop_dictionary_get(prop_dictionary_t, const char *);
bool		prop_dictionary_set(prop_dictionary_t, const char *,
		    prop_object_t);
void		prop_dictionary_remove(prop_dictionary_t, const char *);
prop_object_t	prop_dictionary_get_keysym(prop_dictionary_t,
		    prop_dictionary_keysym_t);
const char	*prop_dictionary_keysym_value(prop_dictionary_keysym_t);
prop_object_iterator_t prop_dictionary_iterator(prop_dictionary_t);
prop_object_t	prop_object_iterator_next(prop_object_iterator_t);
void		prop_object_iterator_release(prop_object_iterator_t);

bool	prop_dictionary_set_bool(prop_dictionary_t, const char *, bool);
bool	prop_dictionary_set_int(prop_dictionary_t, const char *, int);
bool	prop_dictionary_set_int32(prop_dictionary_t, const char *, int32_t);
bool	prop_dictionary_set_uint(prop_dictionary_t, const char *,
	    unsigned int);
bool	prop_dictionary_set_uint16(prop_dictionary_t, const char *, uint16_t);
bool	prop_dictionary_set_string(prop_dictionary_t, const char *,
	    const char *);
bool	prop_dictionary_set_string_nocopy(prop_dictionary_t, const char *,
	    const char *);
bool	prop_dictionary_set_data(prop_dictionary_t, const char *,
	    const void *, size_t);
bool	prop_dictionary_get_uint(prop_dictionary_t, const char *,
	    unsigned int *);
bool	prop_dictionary_get_uint16(prop_dictionary_t, const char *,
	    uint16_t *);

prop_data_t	prop_data_create_copy(const void *, size_t);
prop_data_t	prop_data_create_nocopy(const void *, size_t);
const void	*prop_data_value(prop_data_t);
size_t		prop_data_size(prop_data_t);
const char	*prop_string_value(prop_string_t);
bool		prop_string_equals_string(prop_string_t, const char *);
int64_t		prop_number_signed_value(prop_number_t);
bool		prop_bool_true(prop_bool_t);

prop_dictionary_t prop_dictionary_internalize(const char *);
char		*prop_dictionary_externalize(prop_dictionary_t);
prop_dictionary_t prop_dictionary_internalize_from_file(const char *);
bool	prop_dictionary_externalize_to_file(prop_dictionary_t, const char *);

#ifdef	__cplusplus
}
#endif

#endif	/* _PROP_PROPLIB_H */
