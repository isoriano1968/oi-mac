import sys
sys.path.insert(0, sys.argv[2])
from edlib import Ed
e = Ed(sys.argv[1])

# --- includes: the illumos compat header instead of OpenBSD's kernel headers
a = e.s.index('#include "bpfilter.h"')
b = e.s.index('#include <dev/ic/bwfmvar.h>')
e.s = e.s[:a] + '#include "bwfm_compat.h"\n\n' + e.s[b:]

# --- prototypes of the ifnet/OpenBSD-net80211 functions this port drops
for old in [
"""void	 bwfm_start(struct ifnet *);
void	 bwfm_init(struct ifnet *);
void	 bwfm_stop(struct ifnet *);
void	 bwfm_iff(struct bwfm_softc *);
void	 bwfm_watchdog(struct ifnet *);
void	 bwfm_update_node(void *, struct ieee80211_node *);
void	 bwfm_update_nodes(struct bwfm_softc *);
int	 bwfm_ioctl(struct ifnet *, u_long, caddr_t);
int	 bwfm_media_change(struct ifnet *);
""",
"""int	 bwfm_set_key(struct ieee80211com *, struct ieee80211_node *,
	     struct ieee80211_key *);
void	 bwfm_delete_key(struct ieee80211com *, struct ieee80211_node *,
	     struct ieee80211_key *);
int	 bwfm_send_mgmt(struct ieee80211com *, struct ieee80211_node *,
	     int, int, int);
int	 bwfm_newstate(struct ieee80211com *, enum ieee80211_state, int);
""",
"""void	 bwfm_set_key_cb(struct bwfm_softc *, void *);
void	 bwfm_delete_key_cb(struct bwfm_softc *, void *);
""",
"""struct mbuf *bwfm_newbuf(void);
""",
"""extern void ieee80211_node2req(struct ieee80211com *,
	     const struct ieee80211_node *, struct ieee80211_nodereq *);
extern void ieee80211_req2node(struct ieee80211com *,
	     const struct ieee80211_nodereq *, struct ieee80211_node *);
""",
"""struct cfdriver bwfm_cd = {
	NULL, "bwfm", DV_IFNET
};
""",
"""int	 bwfm_fwvar_var_set_int(struct bwfm_softc *, char *, uint32_t);
""",
"""void	 bwfm_scan(struct bwfm_softc *);
void	 bwfm_scan_abort(struct bwfm_softc *);
""",
]:
    e.rep(old, "")

e.rep("""void	 bwfm_scan_node(struct bwfm_softc *, struct bwfm_bss_info *, size_t);
""", """void	 bwfm_scan_node(struct bwfm_softc *, struct bwfm_bss_info *, size_t);

/* The rate sets net80211 needs per mode (OpenBSD's ieee80211_std_*). */
static const struct ieee80211_rateset bwfm_rateset_11b =
	{ 4, { 2, 4, 11, 22 } };
static const struct ieee80211_rateset bwfm_rateset_11g =
	{ 12, { 2, 4, 11, 22, 12, 18, 24, 36, 48, 72, 96, 108 } };
static const struct ieee80211_rateset bwfm_rateset_11a =
	{ 8, { 12, 18, 24, 36, 48, 72, 96, 108 } };
""")

# --- attach: the net80211 part is done by the illumos attachment
e.func_replace("bwfm_attach", """void
bwfm_attach(struct bwfm_softc *sc)
{
	struct ieee80211com *ic = &sc->sc_ic;

	TAILQ_INIT(&sc->sc_bcdc_rxctlq);

	/* Init host async commands ring. */
	sc->sc_cmdq.cur = sc->sc_cmdq.next = sc->sc_cmdq.queued = 0;
	sc->sc_taskq = taskq_create(DEVNAME(sc), 1, IPL_SOFTNET, 0);
	task_set(&sc->sc_task, bwfm_task, sc);
	ml_init(&sc->sc_evml);

	ic->ic_phytype = IEEE80211_T_OFDM;	/* not only, but not used */
	ic->ic_opmode = IEEE80211_M_STA;	/* default to BSS mode */
	ic->ic_state = IEEE80211_S_INIT;
	ic->ic_maxrssi = 100;			/* dBm + 100, see scan */

	ic->ic_caps =
	    IEEE80211_C_WEP |
	    IEEE80211_C_WPA |		/* WPA/RSN, 4-way handshake by wpad */
	    IEEE80211_C_SHPREAMBLE |
	    IEEE80211_C_SHSLOT;

	/* the channels and rates follow from the firmware: bwfm_preinit */
}
""")
e.func_delete("bwfm_attachhook")

e.rep("""	if (bwfm_fwvar_var_get_data(sc, "cur_etheraddr", ic->ic_myaddr,
	    sizeof(ic->ic_myaddr))) {
		printf("%s: could not read mac address\\n", DEVNAME(sc));
		return 1;
	}

	printf("%s: address %s\\n", DEVNAME(sc), ether_sprintf(ic->ic_myaddr));
""", """	if (bwfm_fwvar_var_get_data(sc, "cur_etheraddr", ic->ic_macaddr,
	    sizeof(ic->ic_macaddr))) {
		printf("%s: could not read mac address\\n", DEVNAME(sc));
		return 1;
	}

	bwfm_log("%s: address %s\\n", DEVNAME(sc), ether_sprintf(ic->ic_macaddr));
""")
e.rep("""	struct ieee80211com *ic = &sc->sc_ic;
	struct ifnet *ifp = &ic->ic_if;
	int i, j, nbands, nmode, vhtmode;
	uint32_t bandlist[3], tmp;
""", """	struct ieee80211com *ic = &sc->sc_ic;
	int i, j, nbands;
	uint32_t nmode, vhtmode;
	uint32_t bandlist[3], tmp;
""")
e.rep("""	if (bwfm_fwvar_var_get_int(sc, "scan_ver", &sc->sc_scan_ver))
		sc->sc_scan_ver = 0;""", """	if (bwfm_fwvar_var_get_int(sc, "scan_ver", &tmp))
		sc->sc_scan_ver = 0;
	else
		sc->sc_scan_ver = tmp;""")
e.rep("""			ic->ic_sup_rates[IEEE80211_MODE_11B] =
			    ieee80211_std_rateset_11b;
			ic->ic_sup_rates[IEEE80211_MODE_11G] =
			    ieee80211_std_rateset_11g;

			for (j = 0; j < nitems(bwfm_2ghz_channels); j++) {
				uint8_t chan = bwfm_2ghz_channels[j];
				ic->ic_channels[chan].ic_freq =
				    ieee80211_ieee2mhz(chan, IEEE80211_CHAN_2GHZ);
				ic->ic_channels[chan].ic_flags =
				    IEEE80211_CHAN_CCK | IEEE80211_CHAN_OFDM |
				    IEEE80211_CHAN_DYN | IEEE80211_CHAN_2GHZ;
				if (nmode)
					ic->ic_channels[chan].ic_flags |=
					    IEEE80211_CHAN_HT;
				/* VHT is 5GHz only */
			}""", """			ic->ic_sup_rates[IEEE80211_MODE_11B] =
			    bwfm_rateset_11b;
			ic->ic_sup_rates[IEEE80211_MODE_11G] =
			    bwfm_rateset_11g;

			for (j = 0; j < nitems(bwfm_2ghz_channels); j++) {
				uint8_t chan = bwfm_2ghz_channels[j];
				ic->ic_sup_channels[chan].ich_freq =
				    ieee80211_ieee2mhz(chan, IEEE80211_CHAN_2GHZ);
				ic->ic_sup_channels[chan].ich_flags =
				    IEEE80211_CHAN_CCK | IEEE80211_CHAN_OFDM |
				    IEEE80211_CHAN_DYN | IEEE80211_CHAN_2GHZ;
				/*
				 * HT/VHT are the firmware's business (FullMAC):
				 * illumos net80211 only keeps the legacy modes.
				 */
			}""")
e.rep("""			ic->ic_sup_rates[IEEE80211_MODE_11A] =
			    ieee80211_std_rateset_11a;

			for (j = 0; j < nitems(bwfm_5ghz_channels); j++) {
				uint8_t chan = bwfm_5ghz_channels[j];
				ic->ic_channels[chan].ic_freq =
				    ieee80211_ieee2mhz(chan, IEEE80211_CHAN_5GHZ);
				ic->ic_channels[chan].ic_flags =
				    IEEE80211_CHAN_A;
				if (nmode)
					ic->ic_channels[chan].ic_flags |=
					    IEEE80211_CHAN_HT;
				if (vhtmode)
					ic->ic_channels[chan].ic_flags |=
					    IEEE80211_CHAN_VHT;
			}""", """			ic->ic_sup_rates[IEEE80211_MODE_11A] =
			    bwfm_rateset_11a;

			for (j = 0; j < nitems(bwfm_5ghz_channels); j++) {
				uint8_t chan = bwfm_5ghz_channels[j];
				ic->ic_sup_channels[chan].ich_freq =
				    ieee80211_ieee2mhz(chan, IEEE80211_CHAN_5GHZ);
				ic->ic_sup_channels[chan].ich_flags =
				    IEEE80211_CHAN_5GHZ | IEEE80211_CHAN_OFDM;
			}""")
e.rep("""	/* Configure channel information obtained from firmware. */
	ieee80211_channel_init(ifp);

	/* Configure MAC address. */
	if (if_setlladdr(ifp, ic->ic_myaddr))
		printf("%s: could not set MAC address\\n", DEVNAME(sc));

	ieee80211_media_init(ifp, bwfm_media_change, ieee80211_media_status);
	return 0;
}""", """	return 0;
}""")

e.func_replace("bwfm_detach", """int
bwfm_detach(struct bwfm_softc *sc, int flags)
{
	task_del(sc->sc_taskq, &sc->sc_task);
	taskq_barrier(sc->sc_taskq);
	taskq_destroy(sc->sc_taskq);

	bwfm_cleanup(sc);
	return 0;
}""")
e.func_delete("bwfm_activate")
e.func_delete("bwfm_start")

e.func_replace("bwfm_init", """int
bwfm_init(struct bwfm_softc *sc)
{
	struct ieee80211com *ic = &sc->sc_ic;
	uint8_t evmask[BWFM_EVENT_MASK_LEN];
	struct bwfm_join_pref_params join_pref[2];
	int pm;

	if (!sc->sc_initialized) {
		if (sc->sc_bus_ops->bs_preinit != NULL &&
		    sc->sc_bus_ops->bs_preinit(sc)) {
			printf("%s: could not init bus\\n", DEVNAME(sc));
			return EIO;
		}
		if (bwfm_preinit(sc)) {
			printf("%s: could not init\\n", DEVNAME(sc));
			return EIO;
		}
		sc->sc_initialized = 1;
	} else {
		/* Update MAC in case the upper layers changed it. */
		if (bwfm_fwvar_var_set_data(sc, "cur_etheraddr",
		    ic->ic_macaddr, sizeof(ic->ic_macaddr))) {
			printf("%s: could not write MAC address\\n",
			    DEVNAME(sc));
			return EIO;
		}
	}

	if (bwfm_fwvar_var_set_int(sc, "mpc", 1)) {
		printf("%s: could not set mpc\\n", DEVNAME(sc));
		return EIO;
	}

	/* Select target by RSSI (boost on 5GHz) */
	join_pref[0].type = BWFM_JOIN_PREF_RSSI_DELTA;
	join_pref[0].len = 2;
	join_pref[0].rssi_gain = BWFM_JOIN_PREF_RSSI_BOOST;
	join_pref[0].band = BWFM_JOIN_PREF_BAND_5G;
	join_pref[1].type = BWFM_JOIN_PREF_RSSI;
	join_pref[1].len = 2;
	join_pref[1].rssi_gain = 0;
	join_pref[1].band = 0;
	if (bwfm_fwvar_var_set_data(sc, "join_pref", join_pref,
	    sizeof(join_pref))) {
		printf("%s: could not set join pref\\n", DEVNAME(sc));
		return EIO;
	}

#define BWFM_EVENT(event) evmask[(event) / 8] |= 1 << ((event) % 8)
	memset(evmask, 0, sizeof(evmask));
	BWFM_EVENT(BWFM_E_IF);
	BWFM_EVENT(BWFM_E_LINK);
	BWFM_EVENT(BWFM_E_AUTH);
	BWFM_EVENT(BWFM_E_ASSOC);
	BWFM_EVENT(BWFM_E_EAPOL_MSG);
	BWFM_EVENT(BWFM_E_DEAUTH);
	BWFM_EVENT(BWFM_E_DISASSOC);
	BWFM_EVENT(BWFM_E_ESCAN_RESULT);
#undef BWFM_EVENT

	if (bwfm_fwvar_var_set_data(sc, "event_msgs", evmask, sizeof(evmask))) {
		printf("%s: could not set event mask\\n", DEVNAME(sc));
		return EIO;
	}

	if (bwfm_fwvar_cmd_set_int(sc, BWFM_C_SET_SCAN_CHANNEL_TIME,
	    BWFM_DEFAULT_SCAN_CHANNEL_TIME)) {
		printf("%s: could not set scan channel time\\n", DEVNAME(sc));
		return EIO;
	}
	if (bwfm_fwvar_cmd_set_int(sc, BWFM_C_SET_SCAN_UNASSOC_TIME,
	    BWFM_DEFAULT_SCAN_UNASSOC_TIME)) {
		printf("%s: could not set scan unassoc time\\n", DEVNAME(sc));
		return EIO;
	}
	if (bwfm_fwvar_cmd_set_int(sc, BWFM_C_SET_SCAN_PASSIVE_TIME,
	    BWFM_DEFAULT_SCAN_PASSIVE_TIME)) {
		printf("%s: could not set scan passive time\\n", DEVNAME(sc));
		return EIO;
	}

	/* Fast power saving: we are a station. */
	pm = BWFM_PM_FAST_PS;
	if (bwfm_fwvar_cmd_set_int(sc, BWFM_C_SET_PM, pm)) {
		printf("%s: could not set power\\n", DEVNAME(sc));
		return EIO;
	}
	sc->sc_pm_set = pm;
	/* as brcmf_cfg80211_set_power_mgmt */
	if (bwfm_fwvar_var_set_int(sc, "pm2_sleep_ret", bwfm_pm2_sleep_ret))
		printf("%s: could not set pm2_sleep_ret\\n", DEVNAME(sc));
	sc->sc_pm2_set = bwfm_pm2_sleep_ret;
	sc->sc_btc_set = -1;
	bwfm_apply_tunables(sc);

	bwfm_fwvar_var_set_int(sc, "txbf", 1);
	bwfm_fwvar_cmd_set_int(sc, BWFM_C_UP, 0);
	bwfm_fwvar_cmd_set_int(sc, BWFM_C_SET_INFRA, 1);
	bwfm_fwvar_cmd_set_int(sc, BWFM_C_SET_AP, 0);

	/*
	 * Disable all offloading (ARP, NDP, TCP/UDP cksum).  Keeping ND
	 * offload off matters on the 4355/4364 (t2linux 9006: with ndoe
	 * on, their firmware answers neighbour solicitations wrongly).
	 */
	bwfm_fwvar_var_set_int(sc, "arp_ol", 0);
	bwfm_fwvar_var_set_int(sc, "arpoe", 0);
	bwfm_fwvar_var_set_int(sc, "ndoe", 0);
	bwfm_fwvar_var_set_int(sc, "toe", 0);

	/*
	 * The firmware supplicant can handle the WPA handshake for
	 * us, but we honestly want to do this ourselves, so disable
	 * the firmware supplicant and let our stack handle it
	 * (illumos: wpad, EAPOL as data frames).
	 */
	bwfm_fwvar_var_set_int(sc, "sup_wpa", 0);

	bwfm_iff(sc);

	sc->sc_running = 1;
	return 0;
}""")

e.func_replace("bwfm_stop", """void
bwfm_stop(struct bwfm_softc *sc)
{
	struct ieee80211com *ic = &sc->sc_ic;
	struct bwfm_join_params join;

	sc->sc_tx_timer = 0;
	sc->sc_running = 0;

	ieee80211_new_state(ic, IEEE80211_S_INIT, -1);

	memset(&join, 0, sizeof(join));
	bwfm_fwvar_cmd_set_data(sc, BWFM_C_SET_SSID, &join, sizeof(join));
	bwfm_fwvar_cmd_set_int(sc, BWFM_C_DOWN, 1);
	bwfm_fwvar_cmd_set_int(sc, BWFM_C_SET_AP, 0);
	bwfm_fwvar_cmd_set_int(sc, BWFM_C_SET_INFRA, 0);
	bwfm_fwvar_cmd_set_int(sc, BWFM_C_UP, 1);
	bwfm_fwvar_cmd_set_int(sc, BWFM_C_SET_PM, BWFM_PM_FAST_PS);
	bwfm_fwvar_var_set_int(sc, "mpc", 1);

	if (sc->sc_bus_ops->bs_stop)
		sc->sc_bus_ops->bs_stop(sc);
}""")

e.func_replace("bwfm_iff", """void
bwfm_iff(struct bwfm_softc *sc)
{
	size_t mcastlen;
	char *mcast;
	uint32_t n;
	int allmulti;

	/* the addresses come from mc_multicst(9E): bwfm_illumos.c */
	allmulti = sc->sc_promisc || sc->sc_nmcast > BWFM_MCAST_MAX;
	n = allmulti ? 0 : sc->sc_nmcast;

	mcastlen = sizeof(uint32_t) + n * ETHER_ADDR_LEN;
	mcast = malloc(mcastlen, M_TEMP, M_WAITOK);
	n = htole32(n);
	memcpy(mcast, &n, sizeof(n));
	if (!allmulti)
		memcpy(mcast + sizeof(uint32_t), sc->sc_mcast,
		    sc->sc_nmcast * ETHER_ADDR_LEN);

	bwfm_fwvar_var_set_data(sc, "mcast_list", mcast, mcastlen);
	bwfm_fwvar_var_set_int(sc, "allmulti", allmulti);
	bwfm_fwvar_cmd_set_int(sc, BWFM_C_SET_PROMISC, !!sc->sc_promisc);

	free(mcast, M_TEMP, mcastlen);
}""")
for f in ["bwfm_watchdog", "bwfm_rate2vhtmcs", "bwfm_rate2htmcs",
          "bwfm_update_node", "bwfm_update_nodes", "bwfm_ioctl",
          "bwfm_media_change", "bwfm_newbuf", "bwfm_send_mgmt",
          "bwfm_set_key", "bwfm_delete_key", "bwfm_delete_key_cb"]:
    e.func_delete(f)
e.rep("""/*
 * Tx-rate to MCS conversion might lie since some rates map to multiple MCS.
 * But this is the best we can do given that firmware only reports kbit/s.
 */

""", "")

# --- connect: the security settings come from wpad (WL_SETOPTIE)
e.func_replace("bwfm_connect", """void
bwfm_connect(struct bwfm_softc *sc)
{
	struct ieee80211com *ic = &sc->sc_ic;
	struct ieee80211_node *in = ic->ic_bss;
	struct bwfm_ext_join_params *params;
	const uint8_t *ssid;
	int ssidlen;

	/*
	 * OPEN: Open or WEP or WPA/WPA2 on newer Chips/Firmware.
	 * illumos: wpad hands the WPA/RSN IE of the (re)association
	 * request down with WL_SETOPTIE (ic_opt_ie); the firmware adds it
	 * and the cipher/AKM settings follow from it.
	 */
	if ((ic->ic_flags & IEEE80211_F_WPA) && ic->ic_opt_ie != NULL &&
	    ic->ic_opt_ie_len > 0) {
		uint32_t wsec = 0;
		uint32_t wpa = 0;

		bwfm_fwvar_var_set_data(sc, "wpaie", ic->ic_opt_ie,
		    ic->ic_opt_ie_len);
		(void) bwfm_wpa_ie_params(ic->ic_opt_ie, ic->ic_opt_ie_len,
		    &wpa, &wsec);
		bwfm_fwvar_var_set_int(sc, "wpa_auth", wpa);
		bwfm_fwvar_var_set_int(sc, "wsec", wsec);
	} else if (ic->ic_flags & IEEE80211_F_PRIVACY) {
		bwfm_fwvar_var_set_data(sc, "wpaie", NULL, 0);
		bwfm_fwvar_var_set_int(sc, "wpa_auth", BWFM_WPA_AUTH_DISABLED);
		bwfm_fwvar_var_set_int(sc, "wsec", BWFM_WSEC_WEP);
	} else {
		bwfm_fwvar_var_set_data(sc, "wpaie", NULL, 0);
		bwfm_fwvar_var_set_int(sc, "wpa_auth", BWFM_WPA_AUTH_DISABLED);
		bwfm_fwvar_var_set_int(sc, "wsec", BWFM_WSEC_NONE);
	}
	bwfm_fwvar_var_set_int(sc, "auth", BWFM_AUTH_OPEN);
	bwfm_fwvar_var_set_int(sc, "mfp", BWFM_MFP_NONE);

	if (ic->ic_des_esslen > 0) {
		ssid = ic->ic_des_essid;
		ssidlen = ic->ic_des_esslen;
	} else {
		ssid = in->in_essid;
		ssidlen = in->in_esslen;
	}
	if (ssidlen > 0 && ssidlen <= BWFM_MAX_SSID_LEN) {
		struct bwfm_join_params *join;
		size_t len, jlen;
		uint16_t cs = 0;

		/*
		 * As Linux brcmf_cfg80211_connect: when the BSS's channel is
		 * known, the firmware's join scan covers only that chanspec,
		 * with long dwell times; without it the firmware sweeps every
		 * channel with its short default dwell, which takes many
		 * seconds and misses 5 GHz BSSs.
		 */
		if (in->in_chan != NULL && in->in_chan != IEEE80211_CHAN_ANYC)
			cs = bwfm_chan2spec(sc, in->in_chan);
		len = sizeof(*params) + (cs != 0 ? sizeof(uint16_t) : 0);
		params = malloc(len, M_TEMP, M_WAITOK | M_ZERO);
		memcpy(params->ssid.ssid, ssid, ssidlen);
		params->ssid.len = htole32(ssidlen);
		memcpy(params->assoc.bssid, in->in_bssid,
		    sizeof(params->assoc.bssid));
		params->scan.scan_type = -1;
		params->scan.home_time = htole32(-1);
		if (cs != 0) {
			params->assoc.chanspec_num = htole32(1);
			params->assoc.chanspec_list[0] = htole16(cs);
			params->scan.active_time =
			    htole32(BWFM_JOIN_ACTIVE_DWELL_MS);
			params->scan.passive_time =
			    htole32(BWFM_JOIN_PASSIVE_DWELL_MS);
			params->scan.nprobes = htole32(
			    BWFM_JOIN_ACTIVE_DWELL_MS / BWFM_JOIN_PROBE_INTERVAL_MS);
		} else {
			params->scan.nprobes = htole32(-1);
			params->scan.active_time = htole32(-1);
			params->scan.passive_time = htole32(-1);
		}
		if (bwfm_fwvar_var_set_data(sc, "join", params, len)) {
			/* no "join" iovar: SET_SSID, as Linux's fallback */
			jlen = sizeof(*join) + (cs != 0 ? sizeof(uint16_t) : 0);
			join = malloc(jlen, M_TEMP, M_WAITOK | M_ZERO);
			memcpy(join->ssid.ssid, ssid, ssidlen);
			join->ssid.len = htole32(ssidlen);
			memcpy(join->assoc.bssid, in->in_bssid,
			    sizeof(join->assoc.bssid));
			if (cs != 0) {
				join->assoc.chanspec_num = htole32(1);
				join->assoc.chanspec_list[0] = htole16(cs);
			}
			bwfm_fwvar_cmd_set_data(sc, BWFM_C_SET_SSID, join,
			    jlen);
			free(join, M_TEMP, jlen);
		}
		free(params, M_TEMP, len);
	}
}""")

# --- rx: illumos has no EAPOL input in net80211 (wpad reads EAPOL from
# the data link), stats are kept in the softc
e.rep("""		m0 = m_dup_pkt(m, ETHER_ALIGN, M_DONTWAIT);
		m_freem(m);
		if (m0 == NULL) {
			ifp->if_ierrors++;
			return;
		}""", """		m0 = m_dup_pkt(m, ETHER_ALIGN, M_DONTWAIT);
		m_freem(m);
		if (m0 == NULL) {
			sc->sc_ierrors++;
			return;
		}""")
e.rep("""	struct ieee80211com *ic = &sc->sc_ic;
	struct ifnet *ifp = &ic->ic_if;
	struct ieee80211_node *ni;
	uint32_t datalen;
	struct bwfm_event *e;
""", """	struct ieee80211com *ic = &sc->sc_ic;
	uint32_t datalen;
	struct bwfm_event *e;
""")
e.rep("""		if (datalen > m->m_len - sizeof(*e)) {
			m_freem(m);
			ifp->if_ierrors++;
			return;
		}""", """		if (datalen > m->m_len - sizeof(*e)) {
			m_freem(m);
			sc->sc_ierrors++;
			return;
		}""")
e.rep("""	if (rx_type != BWFM_RX_ANY && rx_type != BWFM_RX_FRAME) {
		m_freem(m);
		ifp->if_ierrors++;
		return;
	}""", """	if (rx_type != BWFM_RX_ANY && rx_type != BWFM_RX_FRAME) {
		m_freem(m);
		sc->sc_ierrors++;
		return;
	}""")
a = e.s.index("""	if ((ic->ic_flags & IEEE80211_F_RSNON) &&
	    m->m_len >= sizeof(e->ehdr) &&""")
b = e.s.index("""	} else
		ml_enqueue(ml, m);
}""") + len("""	} else
		ml_enqueue(ml, m);
}""")
e.s = e.s[:a] + """	/* EAPOL included: wpad does the handshake over the data link */
	ml_enqueue(ml, m);
}""" + e.s[b:]

# --- events: called with the ring lock held from the interrupt; every
# state change goes to the task (net80211 may sleep).
e.func_replace("bwfm_rx_event", """void
bwfm_rx_event(struct bwfm_softc *sc, struct mbuf *m)
{
	struct bwfm_event *e = mtod(m, void *);

	switch (ntohl(e->msg.event_type)) {
	case BWFM_E_EAPOL_MSG:
		m_freem(m);
		return;
	default:
		break;
	}

	mutex_enter(&sc->sc_cmd_mtx);
	ml_enqueue(&sc->sc_evml, m);
	mutex_exit(&sc->sc_cmd_mtx);

	task_add(sc->sc_taskq, &sc->sc_task);
}""")

e.rep("""	struct ieee80211com *ic = &sc->sc_ic;
	struct ifnet *ifp = &ic->ic_if;
	struct bwfm_event *e = mtod(m, void *);
	size_t len = m->m_len, remain;
""", """	struct ieee80211com *ic = &sc->sc_ic;
	struct bwfm_event *e = mtod(m, void *);
	size_t len = m->m_len, remain;
""")
e.rep("""		if (ntohl(e->msg.status) == BWFM_E_STATUS_SUCCESS) {
			ieee80211_end_scan(ifp);
			break;
		}""", """		if (ntohl(e->msg.status) == BWFM_E_STATUS_SUCCESS) {
			sc->sc_scanning = 0;
			ieee80211_end_scan(ic);
			break;
		}""")
e.rep("""	case BWFM_E_AUTH:
		if (ntohl(e->msg.status) != BWFM_E_STATUS_SUCCESS &&
		    ic->ic_state == IEEE80211_S_AUTH)
			ieee80211_begin_scan(ifp);
		break;
	case BWFM_E_ASSOC:
		if (ntohl(e->msg.status) != BWFM_E_STATUS_SUCCESS &&
		    ic->ic_state == IEEE80211_S_ASSOC)
			ieee80211_begin_scan(ifp);
		break;
	case BWFM_E_DEAUTH:
	case BWFM_E_DISASSOC:
		if (ic->ic_state > IEEE80211_S_SCAN)
			ieee80211_begin_scan(ifp);
		break;
	case BWFM_E_LINK:
		/* Link status has changed */
		if (ic->ic_state > IEEE80211_S_SCAN)
			ieee80211_begin_scan(ifp);
		break;""", """	/*
	 * illumos: the state changes OpenBSD makes in bwfm_rx_event
	 * (interrupt) happen here, in the task, as net80211 may sleep.
	 * A failure or loss of the link goes back to INIT: net80211 and
	 * wpad/NWAM decide whether to scan and connect again.
	 */
	case BWFM_E_AUTH:
		if (ntohl(e->msg.status) == BWFM_E_STATUS_SUCCESS) {
			if (ic->ic_state == IEEE80211_S_AUTH)
				ieee80211_new_state(ic, IEEE80211_S_ASSOC, -1);
		} else if (ic->ic_state == IEEE80211_S_AUTH)
			ieee80211_new_state(ic, IEEE80211_S_INIT, -1);
		break;
	case BWFM_E_ASSOC:
		if (ntohl(e->msg.status) == BWFM_E_STATUS_SUCCESS) {
			if (ic->ic_state == IEEE80211_S_ASSOC)
				ieee80211_new_state(ic, IEEE80211_S_RUN, -1);
		} else if (ntohl(e->msg.status) != BWFM_E_STATUS_UNSOLICITED &&
		    ic->ic_state == IEEE80211_S_ASSOC)
			ieee80211_new_state(ic, IEEE80211_S_INIT, -1);
		break;
	case BWFM_E_DEAUTH:
	case BWFM_E_DISASSOC:
		if (ic->ic_state > IEEE80211_S_SCAN)
			ieee80211_new_state(ic, IEEE80211_S_INIT, -1);
		break;
	case BWFM_E_LINK:
		/* Link status has changed */
		if (ntohl(e->msg.status) == BWFM_E_STATUS_SUCCESS &&
		    ntohl(e->msg.reason) == 0) {
			/* link up: firmware reports it after the assoc */
			if (ic->ic_state == IEEE80211_S_ASSOC)
				ieee80211_new_state(ic, IEEE80211_S_RUN, -1);
		} else if (ic->ic_state > IEEE80211_S_SCAN)
			ieee80211_new_state(ic, IEEE80211_S_INIT, -1);
		break;""")

e.func_replace("bwfm_scan_node", """void
bwfm_scan_node(struct bwfm_softc *sc, struct bwfm_bss_info *bss, size_t len)
{
	struct ieee80211com *ic = &sc->sc_ic;
	mblk_t *mp;
	int chan, rssi;
	uint32_t chanidx;

	/*
	 * A fake beacon frame lets net80211 do all the parsing and add
	 * the BSS to its scan table (bwfm_scan_beacon, bwfm_illumos.c).
	 */
	mp = bwfm_scan_beacon(sc, (const uint8_t *)bss, len, &rssi);
	if (mp == NULL)
		return;

	/* Channel mask equals IEEE80211_CHAN_MAX */
	chanidx = bwfm_spec2chan(sc, letoh32(bss->chanspec));
	chan = chanidx & IEEE80211_CHAN_MAX;
	if (ic->ic_sup_channels[chan].ich_flags == 0) {
		freemsg(mp);
		return;
	}
	/* net80211 takes the frame as received on the current channel */
	ic->ic_curchan = &ic->ic_sup_channels[chan];
	(void) ieee80211_input(ic, mp, ic->ic_bss, rssi, 0);
}""")

# --- the task: the event list and the command ring have their own lock
e.func_replace("bwfm_task", """void
bwfm_task(void *arg)
{
	struct bwfm_softc *sc = arg;
	struct bwfm_host_cmd_ring *ring = &sc->sc_cmdq;
	struct bwfm_host_cmd *cmd;
	struct mbuf *m;

	mutex_enter(&sc->sc_cmd_mtx);
	while (ring->next != ring->cur) {
		cmd = &ring->cmd[ring->next];
		mutex_exit(&sc->sc_cmd_mtx);
		cmd->cb(sc, cmd->data);
		mutex_enter(&sc->sc_cmd_mtx);
		ring->queued--;
		ring->next = (ring->next + 1) % BWFM_HOST_CMD_RING_COUNT;
	}

	while ((m = ml_dequeue(&sc->sc_evml)) != NULL) {
		mutex_exit(&sc->sc_cmd_mtx);
		bwfm_rx_event_cb(sc, m);
		mutex_enter(&sc->sc_cmd_mtx);
	}
	mutex_exit(&sc->sc_cmd_mtx);
}""")
e.func_replace("bwfm_do_async", """void
bwfm_do_async(struct bwfm_softc *sc,
    void (*cb)(struct bwfm_softc *, void *), void *arg, int len)
{
	struct bwfm_host_cmd_ring *ring = &sc->sc_cmdq;
	struct bwfm_host_cmd *cmd;

	mutex_enter(&sc->sc_cmd_mtx);
	/* illumos: a full ring drops the command (KASSERT on OpenBSD) */
	if (ring->queued >= BWFM_HOST_CMD_RING_COUNT) {
		printf("%s: command ring full\\n", DEVNAME(sc));
		mutex_exit(&sc->sc_cmd_mtx);
		return;
	}
	cmd = &ring->cmd[ring->cur];
	cmd->cb = cb;
	ASSERT(len <= sizeof(cmd->data));
	memcpy(cmd->data, arg, len);
	ring->cur = (ring->cur + 1) % BWFM_HOST_CMD_RING_COUNT;
	ring->queued++;
	mutex_exit(&sc->sc_cmd_mtx);
	task_add(sc->sc_taskq, &sc->sc_task);
}""")

# --- keys: net80211's cs_key_set/cs_key_delete; wpad calls them from
# thread context, so the firmware is told at once.
e.func_replace("bwfm_set_key_cb", """int
bwfm_key_set(struct ieee80211com *ic, const struct ieee80211_key *k,
    const uint8_t *mac)
{
	struct bwfm_softc *sc = (struct bwfm_softc *)ic;
	struct bwfm_wsec_key key;
	uint32_t wsec, wsec_enable;
	int ext_key = 0;

	if ((k->wk_flags & IEEE80211_KEY_GROUP) == 0 &&
	    k->wk_cipher->ic_cipher != IEEE80211_CIPHER_WEP)
		ext_key = 1;

	memset(&key, 0, sizeof(key));
	if (ext_key && mac != NULL && !ETHER_IS_MULTICAST(mac))
		memcpy(key.ea, mac, sizeof(key.ea));
	key.index = htole32(k->wk_keyix);
	key.len = htole32(k->wk_keylen);
	memcpy(key.data, k->wk_key, MIN(sizeof(key.data), k->wk_keylen));
	if (!ext_key)
		key.flags = htole32(BWFM_WSEC_PRIMARY_KEY);

	switch (k->wk_cipher->ic_cipher) {
	case IEEE80211_CIPHER_WEP:
		key.algo = htole32(k->wk_keylen <= 5 ?
		    BWFM_CRYPTO_ALGO_WEP1 : BWFM_CRYPTO_ALGO_WEP128);
		wsec_enable = BWFM_WSEC_WEP;
		break;
	case IEEE80211_CIPHER_TKIP:
		key.algo = htole32(BWFM_CRYPTO_ALGO_TKIP);
		wsec_enable = BWFM_WSEC_TKIP;
		/*
		 * The dongle wants the Rx MIC key first in station mode
		 * (brcmf_cfg80211_add_key swaps the two MIC keys).
		 */
		if (k->wk_keylen >= 32) {
			uint8_t mic[8];

			memcpy(mic, &key.data[24], 8);
			memcpy(&key.data[24], &key.data[16], 8);
			memcpy(&key.data[16], mic, 8);
		}
		break;
	case IEEE80211_CIPHER_AES_CCM:
		key.algo = htole32(BWFM_CRYPTO_ALGO_AES_CCM);
		wsec_enable = BWFM_WSEC_AES;
		break;
	default:
		printf("%s: cipher %x not supported\\n", DEVNAME(sc),
		    k->wk_cipher->ic_cipher);
		return 0;
	}

	DELAY(100);

	bwfm_fwvar_var_set_data(sc, "wsec_key", &key, sizeof(key));
	if (bwfm_fwvar_var_get_int(sc, "wsec", &wsec))
		wsec = 0;
	wsec &= ~(BWFM_WSEC_WEP | BWFM_WSEC_TKIP | BWFM_WSEC_AES);
	wsec |= wsec_enable;
	bwfm_fwvar_var_set_int(sc, "wsec", wsec);
	return 1;
}

int
bwfm_key_delete(struct ieee80211com *ic, const struct ieee80211_key *k)
{
	struct bwfm_softc *sc = (struct bwfm_softc *)ic;
	struct bwfm_wsec_key key;

	if (k->wk_keyix == IEEE80211_KEYIX_NONE)
		return 1;
	memset(&key, 0, sizeof(key));
	key.index = htole32(k->wk_keyix);
	key.flags = htole32(BWFM_WSEC_PRIMARY_KEY);
	bwfm_fwvar_var_set_data(sc, "wsec_key", &key, sizeof(key));
	return 1;
}""")

e.func_replace("bwfm_newstate", """int
bwfm_newstate(struct ieee80211com *ic, enum ieee80211_state nstate, int arg)
{
	struct bwfm_softc *sc = (struct bwfm_softc *)ic;
	enum ieee80211_state ostate = ic->ic_state;

	switch (nstate) {
	case IEEE80211_S_INIT:
		if (sc->sc_scanning) {
			bwfm_scan_abort(sc);
			sc->sc_scanning = 0;
		}
		/* illumos: disconnect-wifi and wpad's deauth end up here */
		if (ostate > IEEE80211_S_SCAN)
			bwfm_fwvar_cmd_set_data(sc, BWFM_C_DISASSOC, NULL, 0);
		break;
	case IEEE80211_S_SCAN:
		/* If we tried to connect, abort. */
		if (ostate > IEEE80211_S_SCAN) {
			bwfm_fwvar_cmd_set_data(sc, BWFM_C_DISASSOC, NULL, 0);
			mac_link_update(ic->ic_mach, LINK_STATE_DOWN);
		}
		/*
		 * The firmware scans all channels at once (escan); net80211
		 * gets the results as beacons and ends the scan when the
		 * firmware reports it done.  net80211 stepping through the
		 * channels (ieee80211_next_scan) only lands here again.
		 */
		mutex_enter(&ic->ic_genlock);	/* IEEE80211_LOCK */
		if (ostate != IEEE80211_S_SCAN)
			ieee80211_node_table_reset(&ic->ic_scan);
		ic->ic_flags |= IEEE80211_F_SCAN | IEEE80211_F_ASCAN;
		ic->ic_state = nstate;
		mutex_exit(&ic->ic_genlock);
		if (!sc->sc_scanning) {
			sc->sc_scanning = 1;
			bwfm_scan(sc);
		}
		return 0;
	case IEEE80211_S_AUTH:
		/* the firmware authenticates and associates by itself */
		bwfm_connect(sc);
		ic->ic_state = nstate;
		return 0;
	case IEEE80211_S_ASSOC:
		ic->ic_state = nstate;
		return 0;
	default:
		break;
	}
	return sc->sc_newstate(ic, nstate, arg);
}""")

# --- firmware names: Apple's board-type candidates (brcmfmac order)
e.func_replace("bwfm_loadfirmware", """int
bwfm_loadfirmware(struct bwfm_softc *sc, const char *chip, const char *bus,
    u_char **ucode, size_t *size, u_char **nvram, size_t *nvsize, size_t *nvlen)
{
	char (*bt)[128];
	char name[192];
	int nbt, i;

	*ucode = *nvram = NULL;
	*size = *nvsize = *nvlen = 0;

	/*
	 * illumos: the board types as brcmfmac tries them, most specific
	 * first (brcmf_pcie_prepare_fw_request + t2linux 9007), then the
	 * chip's generic name; the same list for each of the four files.
	 */
	bt = malloc(BWFM_MAX_BOARD_TYPES * sizeof(*bt), M_TEMP,
	    M_WAITOK | M_ZERO);
	nbt = bwfm_board_types(sc->sc_board_type, sc->sc_module,
	    sc->sc_vendor, sc->sc_modrev, sc->sc_antenna_sku,
	    sc->sc_otp_valid, sc->sc_chip.ch_chip, sc->sc_chip.ch_chiprev,
	    bt, BWFM_MAX_BOARD_TYPES);

#define	BWFM_FW_TRY(ext, bufp, sizep)					\\
	for (i = 0; i <= nbt && *(sizep) == 0; i++) {			\\
		if (i < nbt)						\\
			snprintf(name, sizeof(name), "%sbrcmfmac%s%s.%s.%s", \\
			    sc->sc_fwdir, chip, bus, bt[i], (ext));	\\
		else							\\
			snprintf(name, sizeof(name), "%sbrcmfmac%s%s.%s", \\
			    sc->sc_fwdir, chip, bus, (ext));		\\
		if (loadfirmware(name, (bufp), (sizep)) != 0)		\\
			*(sizep) = 0;					\\
		else							\\
			bwfm_log("%s: %s\\n", DEVNAME(sc), name);	\\
	}

	BWFM_FW_TRY("bin", ucode, size);
	if (*size == 0) {
		printf("%s: no firmware brcmfmac%s%s[.<board>].bin "
		    "in /kernel/firmware/bwfm (bwfm-firmware(8))\\n",
		    DEVNAME(sc), chip, bus);
		free(bt, M_TEMP, BWFM_MAX_BOARD_TYPES * sizeof(*bt));
		return 1;
	}

	BWFM_FW_TRY("txt", nvram, nvsize);
	if (*nvsize != 0) {
		if (bwfm_nvram_convert(sc->sc_node, nvram, nvsize, nvlen)) {
			printf("%s: failed to process file %s\\n",
			    DEVNAME(sc), name);
			free(*ucode, M_DEVBUF, *size);
			free(*nvram, M_DEVBUF, *nvsize);
			free(bt, M_TEMP, BWFM_MAX_BOARD_TYPES * sizeof(*bt));
			return 1;
		}
	}

	BWFM_FW_TRY("clm_blob", &sc->sc_clm, &sc->sc_clmsize);
	BWFM_FW_TRY("txcap_blob", &sc->sc_txcap, &sc->sc_txcapsize);
#undef	BWFM_FW_TRY

	free(bt, M_TEMP, BWFM_MAX_BOARD_TYPES * sizeof(*bt));
	return 0;
}""")
e.func_replace("bwfm_init_board_type", """void
bwfm_init_board_type(struct bwfm_softc *sc)
{
	/*
	 * illumos: the board type is Apple's ACPI module-instance, set by
	 * the PCI attachment (bwfm_illumos.c) before the chip is attached.
	 */
}""")

# --- PCIe only: the BCDC protocol (SDIO/USB) is not built
e.rep("""int	 bwfm_proto_bcdc_query_dcmd(struct bwfm_softc *, int,
	     int, char *, size_t *);
int	 bwfm_proto_bcdc_set_dcmd(struct bwfm_softc *, int,
	     int, char *, size_t);
void	 bwfm_proto_bcdc_rx(struct bwfm_softc *, struct mbuf *,
	     struct mbuf_list *, enum bwfm_rx_type);
int	 bwfm_proto_bcdc_txctl(struct bwfm_softc *, int, char *, size_t *);
void	 bwfm_proto_bcdc_rxctl(struct bwfm_softc *, char *, size_t);
""", "")
e.rep("""struct bwfm_proto_ops bwfm_proto_bcdc_ops = {
	.proto_query_dcmd = bwfm_proto_bcdc_query_dcmd,
	.proto_set_dcmd = bwfm_proto_bcdc_set_dcmd,
	.proto_rx = bwfm_proto_bcdc_rx,
	.proto_rxctl = bwfm_proto_bcdc_rxctl,
};
""", "")
for f in ["bwfm_proto_bcdc_query_dcmd", "bwfm_proto_bcdc_set_dcmd",
          "bwfm_proto_bcdc_txctl", "bwfm_proto_bcdc_rxctl",
          "bwfm_proto_bcdc_rx"]:
    e.func_delete(f)
e.rep("""/* BCDC protocol implementation */
""", "", 1)

# --- channels: illumos net80211 names
e.rep("chanspec = ieee80211_mhz2ieee(c->ic_freq, 0) & BWFM_CHANSPEC_CHAN_MASK;",
      "chanspec = ieee80211_chan2ieee(&sc->sc_ic, c) & BWFM_CHANSPEC_CHAN_MASK;", 2)

# delay(9) is in microseconds on OpenBSD
import re
e.s = re.sub(r"(?<![_a-zA-Z])delay\(", "DELAY(", e.s)
e.save()
e = Ed(sys.argv[1])
e.rep("struct bwfm_softc *sc = (struct bwfm_softc *)ic;", "struct bwfm_softc *sc = BWFM_IC2SC(ic);", 3)
e.save()

# stop: no empty SET_SSID.  newstate(INIT) above has already sent DISASSOC
# when the link was associated (Linux's brcmf_link_down from
# brcmf_cfg80211_down; Linux never sends an empty join).  On the BCM43602
# (firmware 7.35.177.61) with the radio down by "mpc" (not associated),
# the empty SET_SSID is taken from the control ring but never completed:
# "ioctl 0x1a timed out" when NWAM unplumbed bwfm0 (MacBook Pro 14,3,
# 2026-12-05), and the dongle answered no further ioctl.
e = Ed(sys.argv[1])
e.rep("""	ieee80211_new_state(ic, IEEE80211_S_INIT, -1);

	memset(&join, 0, sizeof(join));
	bwfm_fwvar_cmd_set_data(sc, BWFM_C_SET_SSID, &join, sizeof(join));
	bwfm_fwvar_cmd_set_int(sc, BWFM_C_DOWN, 1);
""", """	ieee80211_new_state(ic, IEEE80211_S_INIT, -1);

	bwfm_fwvar_cmd_set_int(sc, BWFM_C_DOWN, 1);
""")
e.rep("""	struct ieee80211com *ic = &sc->sc_ic;
	struct bwfm_join_params join;

	sc->sc_tx_timer = 0;
	sc->sc_running = 0;
""", """	struct ieee80211com *ic = &sc->sc_ic;

	sc->sc_tx_timer = 0;
	sc->sc_running = 0;
""")
e.save()

# 23520.2: throughput.  On the MacBook Pro 16,1 (BCM4364 B3) the dongle
# received one frame per interrupt at ~350 frames/s (0.5 MB/s, a 6 Mb/s
# air rate) with the host path idle, and the driver could not tell what
# the firmware had negotiated.
#  - the firmware and CLM versions and the CLM/txcap load status at init,
#    as brcmf_c_preinit_dcmds logs them (a CLM the firmware rejects
#    leaves it on its built-in minimal locale)
#  - Linux's settings OpenBSD lacks: frame bursting (BRCMF_C_SET_FAKEFRAG,
#    brcmf_config_dongle); the power save mode as a tunable (bwfm_pm,
#    default PM_FAST as Linux's default)
#  - at each link up: the firmware's chanspec, 11n/11ac modes, chains,
#    country, power, PM, rate, RSSI, the HT/VHT capabilities of our
#    (re)association request and of the AP's response (assoc_info,
#    assoc_req_ies, assoc_resp_ies) and the AP's sta_info (flags, rates,
#    retries), as brcmf_get_assoc_ies/brcmf_cfg80211_get_station get them
#  - the link speed (ifspeed) from sta_info's last TX rate in place of a
#    fixed 54 Mb/s; with bwfm_rate_log set, each query is logged
#  - pm2_sleep_ret 2000 ms as Linux; bwfm_pm, bwfm_pm2_sleep_ret and
#    bwfm_btc_mode (Bluetooth coexistence) applied at runtime at the next
#    link speed query; sta_info at its real (aligned) offsets; more
#    power/aggregation/coexistence state in the link report
#  - 23520.4: all of it log-only (cmn_err "!"), one link-up line;
#    the details with bwfm_rate_log
#  - NVRAM text parsed as Linux's brcmf_nvram_strip: a value ends at the
#    first character outside 0x20-0x7e (Apple's files end some values
#    with tabs: "rxchain=0x7<TAB><TAB>"), blank-led lines and bad keys
e = Ed(sys.argv[1])
e.rep("""int
bwfm_init(struct bwfm_softc *sc)
{
""", """/* illumos: Linux's BRCMF_C_SET_FAKEFRAG (frame bursting) */
#define	BWFM_C_SET_FAKEFRAG	219

/* power save mode: BWFM_PM_CAM 0 (off), _PS 1, _FAST_PS 2 (Linux) */
int bwfm_pm = BWFM_PM_FAST_PS;
/* log the firmware's TX/RX rate at each link speed query */
int bwfm_rate_log = 0;
/* PM2 stay-awake time after traffic, ms (Linux: min(ps_timeout, 2000)) */
int bwfm_pm2_sleep_ret = 2000;
/* Bluetooth coexistence mode: -1 firmware default, else btc_mode */
int bwfm_btc_mode = -1;

int
bwfm_init(struct bwfm_softc *sc)
{
""")
e.rep("""	/* Fast power saving: we are a station. */
	pm = BWFM_PM_FAST_PS;
""", """	/* Power saving: fast (Linux's default) unless bwfm_pm says. */
	pm = (bwfm_pm >= BWFM_PM_CAM && bwfm_pm <= BWFM_PM_FAST_PS) ?
	    bwfm_pm : BWFM_PM_FAST_PS;
""")
e.rep("""	bwfm_fwvar_var_set_int(sc, "txbf", 1);
	bwfm_fwvar_cmd_set_int(sc, BWFM_C_UP, 0);
	bwfm_fwvar_cmd_set_int(sc, BWFM_C_SET_INFRA, 1);
	bwfm_fwvar_cmd_set_int(sc, BWFM_C_SET_AP, 0);
""", """	bwfm_fwvar_var_set_int(sc, "txbf", 1);
	bwfm_fwvar_cmd_set_int(sc, BWFM_C_UP, 0);
	bwfm_fwvar_cmd_set_int(sc, BWFM_C_SET_INFRA, 1);
	bwfm_fwvar_cmd_set_int(sc, BWFM_C_SET_AP, 0);
	/* frame bursting, as brcmf_config_dongle */
	if (bwfm_fwvar_cmd_set_int(sc, BWFM_C_SET_FAKEFRAG, 1))
		printf("%s: could not enable frame bursting\\n", DEVNAME(sc));
""")
e.rep("""		off += len;
		remain -= len;
	}

out:
	free(data, M_TEMP, sizeof(*data) + BWFM_DLOAD_MAX_LEN);
""", """		off += len;
		remain -= len;
	}

out:
	/* illumos: the firmware's verdict, as brcmf_c_download_blob */
	{
		char stat[32];
		uint32_t st;

		snprintf(stat, sizeof(stat), "%s_status", var);
		if (bwfm_fwvar_var_get_int(sc, stat, &st) != 0)
			bwfm_log("%s: %s: %lu bytes, no %s\\n", DEVNAME(sc), var,
			    (ulong_t)*blobsize, stat);
		else if (st == 0)
			bwfm_log("%s: %s: %lu bytes, status 0 (ok)\\n",
			    DEVNAME(sc), var, (ulong_t)*blobsize);
		else
			printf("%s: %s: %lu bytes REJECTED, status %u\\n",
			    DEVNAME(sc), var, (ulong_t)*blobsize, st);
	}
	free(data, M_TEMP, sizeof(*data) + BWFM_DLOAD_MAX_LEN);
""")
e.rep("""	bwfm_process_blob(sc, "calload", &sc->sc_cal, &sc->sc_calsize);
""", """	bwfm_process_blob(sc, "calload", &sc->sc_cal, &sc->sc_calsize);
	bwfm_print_fwstr(sc, "ver");
	bwfm_print_fwstr(sc, "clmver");
""")
e.rep("""			/* link up: firmware reports it after the assoc */
			if (ic->ic_state == IEEE80211_S_ASSOC)
				ieee80211_new_state(ic, IEEE80211_S_RUN, -1);
""", """			/* link up: firmware reports it after the assoc */
			if (ic->ic_state == IEEE80211_S_ASSOC)
				ieee80211_new_state(ic, IEEE80211_S_RUN, -1);
			/* illumos: what the firmware negotiated */
			bwfm_link_report(sc);
""")

# NVRAM text as brcmf_nvram_strip
e.rep("""	uint32_t token;
	int skip = 0;
""", """	uint32_t token;
	enum { NV_IDLE, NV_KEY, NV_VALUE, NV_SKIP } st = NV_IDLE;
""")
e.rep("""	for (src = *bufp, dst = newbuf; src != end; ++src) {
		if (*src == '\\n') {
			if (count > 0)
				*dst++ = '\\0';
			count = 0;
			skip = 0;
			continue;
		}
		if (skip)
			continue;
		if (*src == '#' && count == 0) {
			skip = 1;
			continue;
		}
		if (*src == '\\r')
			continue;
		*dst++ = *src;
		++count;
	}
""", """	/*
	 * illumos: Linux's brcmf_nvram_strip parser.  Blanks before a key
	 * are skipped, '#' there starts a comment; a key ends at '=' (a
	 * blank or control character in it drops the line, as RAW1); the
	 * value ends at '#' or the first character outside 0x20-0x7e, the
	 * rest of the line is a comment.  OpenBSD kept trailing tabs in
	 * values ("rxchain=0x7<TAB><TAB>" in Apple's 4364 files) and
	 * blank-led lines.  count: length of the key being copied.
	 */
	for (src = *bufp, dst = newbuf; src != end; ++src) {
		u_char c = *src;

		if (c == '\\n' || c == '\\r') {
			if (st == NV_VALUE)
				*dst++ = '\\0';
			else if (st == NV_KEY)
				dst -= count;
			st = NV_IDLE;
			count = 0;
			continue;
		}
		switch (st) {
		case NV_IDLE:
			if (c == ' ' || c == '\\t')
				continue;
			if (c == '#') {
				st = NV_SKIP;
				continue;
			}
			st = NV_KEY;
			count = 0;
			/* FALLTHROUGH */
		case NV_KEY:
			if (c == '=' && count > 0 && !(count == 4 &&
			    memcmp(dst - 4, "RAW1", 4) == 0)) {
				*dst++ = c;
				st = NV_VALUE;
			} else if (c <= 0x20 || c >= 0x7f || c == '#' ||
			    c == '=') {
				dst -= count;
				count = 0;
				st = NV_SKIP;
			} else {
				*dst++ = c;
				count++;
			}
			continue;
		case NV_VALUE:
			if (c < 0x20 || c >= 0x7f || c == '#') {
				*dst++ = '\\0';
				st = NV_SKIP;
			} else
				*dst++ = c;
			continue;
		case NV_SKIP:
			continue;
		}
	}
	if (st == NV_VALUE)
		*dst++ = '\\0';
	else if (st == NV_KEY)
		dst -= count;
""")

e.s = e.s.replace("""void	 bwfm_init_board_type(struct bwfm_softc *);
""", """void	 bwfm_init_board_type(struct bwfm_softc *);
static void	 bwfm_print_fwstr(struct bwfm_softc *, char *);
static void	 bwfm_apply_tunables(struct bwfm_softc *);
""", 1)

e.s += r'''
/*
 * illumos: the firmware's view of the link.
 */
static uint32_t
bwfm_le32(const uint8_t *p)
{
	return ((uint32_t)p[0] | ((uint32_t)p[1] << 8) |
	    ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24));
}

static uint16_t
bwfm_le16(const uint8_t *p)
{
	return ((uint16_t)(p[0] | (p[1] << 8)));
}

/* a string variable ("ver", "clmver") on one line */
static void
bwfm_print_fwstr(struct bwfm_softc *sc, char *var)
{
	char *buf;
	size_t i, n;

	buf = malloc(512, M_TEMP, M_WAITOK | M_ZERO);
	if (bwfm_fwvar_var_get_data(sc, var, buf, 511) == 0) {
		buf[511] = '\0';
		n = strlen(buf);
		while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == ' '))
			buf[--n] = '\0';
		for (i = 0; i < n; i++)
			if (buf[i] == '\n' || buf[i] == '\t')
				buf[i] = ' ';
		bwfm_log("%s: %s: %s\n", DEVNAME(sc), var, buf);
	}
	free(buf, M_TEMP, 512);
}

static const char *
bwfm_chanspec_bw(struct bwfm_softc *sc, uint32_t cs)
{
	if (sc->sc_io_type == BWFM_IO_TYPE_D11N) {
		switch (cs & BWFM_CHANSPEC_D11N_BW_MASK) {
		case BWFM_CHANSPEC_D11N_BW_20:	return "20";
		case BWFM_CHANSPEC_D11N_BW_40:	return "40";
		default:			return "?";
		}
	}
	switch (cs & BWFM_CHANSPEC_D11AC_BW_MASK) {
	case BWFM_CHANSPEC_D11AC_BW_20:		return "20";
	case BWFM_CHANSPEC_D11AC_BW_40:		return "40";
	case BWFM_CHANSPEC_D11AC_BW_80:		return "80";
	case BWFM_CHANSPEC_D11AC_BW_160:	return "160";
	case BWFM_CHANSPEC_D11AC_BW_8080:	return "80+80";
	default:				return "?";
	}
}

/* HT (45) and VHT (191) capabilities in a list of IEs */
static void
bwfm_ies_caps(struct bwfm_softc *sc, const char *what, const uint8_t *ie,
    size_t len)
{
	char ht[24], vht[48];
	size_t off = 0;

	snprintf(ht, sizeof(ht), "none");
	snprintf(vht, sizeof(vht), "none");
	while (off + 2 <= len && off + 2 + ie[off + 1] <= len) {
		const uint8_t *p = ie + off + 2;
		uint8_t id = ie[off], l = ie[off + 1];

		if (id == 45 && l >= 2)
			snprintf(ht, sizeof(ht), "0x%04x", bwfm_le16(p));
		else if (id == 191 && l >= 8)
			snprintf(vht, sizeof(vht), "0x%08x rx-mcs 0x%04x",
			    bwfm_le32(p), bwfm_le16(p + 4));
		off += 2 + l;
	}
	bwfm_log("%s: %s: %lu bytes of IEs, HT cap %s, VHT cap %s\n",
	    DEVNAME(sc), what, (ulong_t)len, ht, vht);
}

#define	BWFM_STA_INFO_LEN	512	/* > sizeof (brcmf_sta_info_le) */
#define	BWFM_ASSOC_INFO_MAX	512

/*
 * The AP's entry (sta_info version 4 of the 4364's 9.30 firmware,
 * little-endian, naturally aligned -- not packed as Linux declares
 * brcmf_sta_info_le; read off a dump): flags 8, tx_pkts 52,
 * tx_failures 56, rx_ucast_pkts 60, tx_rate 68 and rx_rate 72 (kb/s),
 * rssi[4] 144, tx_pkts_retries 176, rx_pkts_retried 192,
 * tx_rate_fallback 196.
 */
void
bwfm_sta_rates(struct bwfm_softc *sc, int log)
{
	ieee80211com_t *ic = &sc->sc_ic;
	uint8_t *b;
	uint16_t ver;
	uint32_t flags;

	if (ic->ic_bss == NULL)
		return;
	b = malloc(BWFM_STA_INFO_LEN, M_TEMP, M_WAITOK | M_ZERO);
	memcpy(b, ic->ic_bss->in_bssid, ETHER_ADDR_LEN);
	if (bwfm_fwvar_var_get_data(sc, "sta_info", b,
	    BWFM_STA_INFO_LEN) != 0) {
		if (log)
			bwfm_log("%s: sta_info: not available\n", DEVNAME(sc));
		goto out;
	}
	ver = bwfm_le16(b);
	flags = bwfm_le32(b + 8);
	if (ver >= 3) {
		sc->sc_txrate_kbps = bwfm_le32(b + 68);
		sc->sc_rxrate_kbps = bwfm_le32(b + 72);
	}
	if (!log)
		goto out;
	bwfm_log("%s: sta_info v%u: flags 0x%x%s%s%s%s%s%s, tx %u kb/s, "
	    "rx %u kb/s\n", DEVNAME(sc), ver, flags,
	    (flags & BWFM_STA_WME) ? " WME" : "",
	    (flags & BWFM_STA_N_CAP) ? " HT" : "",
	    (flags & BWFM_STA_VHT_CAP) ? " VHT" : "",
	    (flags & BWFM_STA_AMPDU_CAP) ? " AMPDU" : "",
	    (flags & BWFM_STA_AMSDU_CAP) ? " AMSDU" : "",
	    (flags & BWFM_STA_PS) ? " PS" : "",
	    sc->sc_txrate_kbps, sc->sc_rxrate_kbps);
	if (ver >= 4)
		bwfm_log("%s: sta_info: tx %u pkts %u failed %u retries, rx %u "
		    "ucast %u retried, rssi %d/%d/%d, tx fallback %u kb/s\n",
		    DEVNAME(sc), bwfm_le32(b + 52), bwfm_le32(b + 56),
		    bwfm_le32(b + 176), bwfm_le32(b + 60), bwfm_le32(b + 192),
		    (int8_t)b[144], (int8_t)b[145], (int8_t)b[146],
		    bwfm_le32(b + 196));
out:
	free(b, M_TEMP, BWFM_STA_INFO_LEN);
}

/*
 * bwfm_pm, bwfm_pm2_sleep_ret and bwfm_btc_mode changed with mdb -kw
 * take effect at the next link speed query (kstat ifspeed), without a
 * restart of the interface.
 */
static void
bwfm_apply_tunables(struct bwfm_softc *sc)
{
	uint32_t v;

	if (bwfm_pm >= BWFM_PM_CAM && bwfm_pm <= BWFM_PM_FAST_PS &&
	    bwfm_pm != sc->sc_pm_set) {
		bwfm_fwvar_cmd_set_int(sc, BWFM_C_SET_PM, bwfm_pm);
		sc->sc_pm_set = bwfm_pm;
		v = 0;
		bwfm_fwvar_cmd_get_int(sc, BWFM_C_GET_PM, &v);
		bwfm_log("%s: PM %d (firmware %u)\n", DEVNAME(sc), bwfm_pm, v);
	}
	if (bwfm_pm2_sleep_ret > 0 &&
	    bwfm_pm2_sleep_ret != sc->sc_pm2_set) {
		bwfm_fwvar_var_set_int(sc, "pm2_sleep_ret",
		    bwfm_pm2_sleep_ret);
		sc->sc_pm2_set = bwfm_pm2_sleep_ret;
		bwfm_log("%s: pm2_sleep_ret %d ms\n", DEVNAME(sc),
		    bwfm_pm2_sleep_ret);
	}
	if (bwfm_btc_mode >= 0 && bwfm_btc_mode != sc->sc_btc_set) {
		bwfm_fwvar_var_set_int(sc, "btc_mode", bwfm_btc_mode);
		sc->sc_btc_set = bwfm_btc_mode;
		v = 0;
		bwfm_fwvar_var_get_int(sc, "btc_mode", &v);
		bwfm_log("%s: btc_mode %d (firmware %u)\n", DEVNAME(sc),
		    bwfm_btc_mode, v);
	}
}

void
bwfm_rate_cb(struct bwfm_softc *sc, void *arg)
{
	if (sc->sc_running)
		bwfm_apply_tunables(sc);
	if (sc->sc_ic.ic_state == IEEE80211_S_RUN)
		bwfm_sta_rates(sc, bwfm_rate_log);
	sc->sc_rate_queued = 0;
}

void
bwfm_link_report(struct bwfm_softc *sc)
{
	struct {
		char		abbrev[4];
		uint32_t	rev;
		char		ccode[4];
	} cc;
	struct {
		uint32_t	val;
		uint8_t		ea[ETHER_ADDR_LEN];
	} scb;
	uint32_t cs = 0, nmode = 0, vhtmode = 0, txc = 0, rxc = 0;
	uint32_t pm = 0, rate = 0, qtx = 0, ampdu = 0;
	uint32_t reqlen = 0, resplen = 0;
	uint8_t *b;

	bwfm_fwvar_var_get_int(sc, "chanspec", &cs);
	bwfm_fwvar_var_get_int(sc, "nmode", &nmode);
	bwfm_fwvar_var_get_int(sc, "vhtmode", &vhtmode);
	bwfm_fwvar_var_get_int(sc, "txchain", &txc);
	bwfm_fwvar_var_get_int(sc, "rxchain", &rxc);
	bwfm_fwvar_var_get_int(sc, "ampdu", &ampdu);
	bwfm_fwvar_cmd_get_int(sc, BWFM_C_GET_PM, &pm);
	bwfm_fwvar_cmd_get_int(sc, BWFM_C_GET_RATE, &rate);
	memset(&cc, 0, sizeof(cc));
	bwfm_fwvar_var_get_data(sc, "country", &cc, sizeof(cc));
	cc.abbrev[3] = cc.ccode[3] = '\0';
	bwfm_fwvar_var_get_int(sc, "qtxpower", &qtx);
	memset(&scb, 0, sizeof(scb));
	bwfm_fwvar_cmd_get_data(sc, BWFM_C_GET_RSSI, &scb, sizeof(scb));
	/* one line in the log; the rest with bwfm_rate_log */
	bwfm_log("%s: link up: channel %u %s MHz, %s, chains 0x%x/0x%x, "
	    "%u.%u Mb/s, RSSI %d dBm, PM %u, country %s, %u.%02u dBm\n",
	    DEVNAME(sc), cs & BWFM_CHANSPEC_CHAN_MASK,
	    bwfm_chanspec_bw(sc, cs),
	    vhtmode ? "11ac" : (nmode ? "11n" : "legacy"), txc, rxc,
	    rate / 2, (rate & 1) ? 5 : 0, (int)letoh32(scb.val), pm,
	    cc.ccode, (qtx & 0xff) / 4, (qtx & 3) * 25);
	if (!bwfm_rate_log)
		return;
	bwfm_log("%s: link: chanspec 0x%04x, nmode %u, vhtmode %u, "
	    "ampdu %u, country %s/%d%s\n", DEVNAME(sc), cs, nmode, vhtmode,
	    ampdu, cc.abbrev, (int)letoh32(cc.rev),
	    (qtx & 0x80000000U) ? ", power override" : "");
	{
		static char *vars[] = { "pm2_sleep_ret", "bcn_li_dtim",
		    "bcn_li_bcn", "btc_mode", "btc_wire", "ampdu_ba_wsize",
		    "ampdu_rx_factor", "ampdu_mpdu", "amsdu",
		    "rx_amsdu_in_ampdu", "roam_off", "mpc", "apsta",
		    "rsdb_mode" };
		char line[320];
		size_t o = 0;
		uint32_t v;
		int i;

		for (i = 0; i < nitems(vars) && o < sizeof(line) - 40; i++) {
			if (bwfm_fwvar_var_get_int(sc, vars[i], &v) != 0)
				o += snprintf(line + o, sizeof(line) - o,
				    " %s -", vars[i]);
			else
				o += snprintf(line + o, sizeof(line) - o,
				    " %s %d", vars[i], (int)v);
		}
		bwfm_log("%s: link:%s\n", DEVNAME(sc), line);
	}

	b = malloc(BWFM_ASSOC_INFO_MAX, M_TEMP, M_WAITOK | M_ZERO);
	if (bwfm_fwvar_var_get_data(sc, "assoc_info", b,
	    BWFM_ASSOC_INFO_MAX) == 0) {
		reqlen = bwfm_le32(b);
		resplen = bwfm_le32(b + 4);
	}
	if (reqlen > 0) {
		memset(b, 0, BWFM_ASSOC_INFO_MAX);
		if (bwfm_fwvar_var_get_data(sc, "assoc_req_ies", b,
		    BWFM_ASSOC_INFO_MAX) == 0)
			bwfm_ies_caps(sc, "our assoc request", b,
			    MIN(reqlen, BWFM_ASSOC_INFO_MAX));
	}
	if (resplen > 0) {
		memset(b, 0, BWFM_ASSOC_INFO_MAX);
		if (bwfm_fwvar_var_get_data(sc, "assoc_resp_ies", b,
		    BWFM_ASSOC_INFO_MAX) == 0)
			bwfm_ies_caps(sc, "AP's assoc response", b,
			    MIN(resplen, BWFM_ASSOC_INFO_MAX));
	}
	free(b, M_TEMP, BWFM_ASSOC_INFO_MAX);

	bwfm_sta_rates(sc, 1);
}
'''
# --- 5 GHz on the BCM43602 (MacBook Pro 14,3).
# An escan that names the desired ESSID makes the firmware report that
# network only, and in RUN illumos keeps the table of the last scan, so
# dladm scan-wifi and NWAM never saw any other network (VERYFAST_APPLE
# while joined to FAST_APPLE).  Name the ESSID and the wildcard (an
# empty SSID), as Linux's brcmf_escan_prep with wpa_supplicant's list:
# a directed probe for a hidden network, every BSS in the results.
e.rep("""	    ic->ic_des_esslen && ic->ic_des_esslen <= BWFM_MAX_SSID_LEN)
		nssid = 1;
""", """	    ic->ic_des_esslen && ic->ic_des_esslen <= BWFM_MAX_SSID_LEN)
		nssid = 2;	/* the ESSID and the wildcard (length 0) */
""", 2)

# what the firmware allows, once at init: country, bands, channels
e.rep("""static void	 bwfm_apply_tunables(struct bwfm_softc *);
""", """static void	 bwfm_apply_tunables(struct bwfm_softc *);
static void	 bwfm_print_regulatory(struct bwfm_softc *);
""")
e.rep("""	bwfm_print_fwstr(sc, "clmver");
""", """	bwfm_print_fwstr(sc, "clmver");
	bwfm_print_regulatory(sc);
""")

# every step of a join in the log, with the firmware's status and reason
e.rep("""	switch (ntohl(e->msg.event_type)) {
	case BWFM_E_ESCAN_RESULT: {
		struct bwfm_escan_results *res;
""", """	switch (ntohl(e->msg.event_type)) {
	case BWFM_E_SET_SSID:
	case BWFM_E_AUTH:
	case BWFM_E_DEAUTH:
	case BWFM_E_DEAUTH_IND:
	case BWFM_E_ASSOC:
	case BWFM_E_REASSOC:
	case BWFM_E_DISASSOC:
	case BWFM_E_DISASSOC_IND:
	case BWFM_E_LINK:
	case BWFM_E_PSK_SUP:
		bwfm_log("%s: event %u status %u reason %u flags 0x%x "
		    "(state %d)\\n", DEVNAME(sc), ntohl(e->msg.event_type),
		    ntohl(e->msg.status), ntohl(e->msg.reason),
		    ntohs(e->msg.flags), ic->ic_state);
		break;
	default:
		break;
	}

	switch (ntohl(e->msg.event_type)) {
	case BWFM_E_ESCAN_RESULT: {
		struct bwfm_escan_results *res;
""")

# per scan: the BSSs by band, and those on a channel net80211 lacks
e.rep("""		if (!sc->sc_scanning) {
			sc->sc_scanning = 1;
			bwfm_scan(sc);
		}""", """		if (!sc->sc_scanning) {
			sc->sc_scanning = 1;
			sc->sc_scan_n2 = sc->sc_scan_n5 = sc->sc_scan_nochan = 0;
			bwfm_scan(sc);
		}""")
e.rep("""		if (ntohl(e->msg.status) == BWFM_E_STATUS_SUCCESS) {
			sc->sc_scanning = 0;
			ieee80211_end_scan(ic);
			break;
		}""", """		if (ntohl(e->msg.status) == BWFM_E_STATUS_SUCCESS) {
			sc->sc_scanning = 0;
			bwfm_log("%s: scan: %u BSS at 2.4 GHz, %u at 5 GHz, "
			    "%u on channels not in the band list\\n",
			    DEVNAME(sc), sc->sc_scan_n2, sc->sc_scan_n5,
			    sc->sc_scan_nochan);
			ieee80211_end_scan(ic);
			break;
		}""")
e.rep("""	chan = chanidx & IEEE80211_CHAN_MAX;
	if (ic->ic_sup_channels[chan].ich_flags == 0) {
		freemsg(mp);
		return;
	}""", """	chan = chanidx & IEEE80211_CHAN_MAX;
	if (chan > 14)
		sc->sc_scan_n5++;
	else
		sc->sc_scan_n2++;
	if (ic->ic_sup_channels[chan].ich_flags == 0) {
		sc->sc_scan_nochan++;
		freemsg(mp);
		return;
	}""")

e.s += r'''
/*
 * illumos: the firmware's country, bands and valid channels, as Linux's
 * brcmf_construct_chaninfo asks for them; no 5 GHz channel here means
 * no 5 GHz network in any scan.
 */
static void
bwfm_print_regulatory(struct bwfm_softc *sc)
{
	struct {
		char		abbrev[4];
		uint32_t	rev;
		char		ccode[4];
	} cc;
	uint32_t bl[3], *ch, i, n, c, n2 = 0, n5 = 0, lo5 = 0, hi5 = 0;
	char bands[16];
	const size_t chsz = sizeof (uint32_t) * 65;

	memset(&cc, 0, sizeof(cc));
	(void) bwfm_fwvar_var_get_data(sc, "country", &cc, sizeof(cc));
	cc.abbrev[3] = cc.ccode[3] = '\0';
	bands[0] = '\0';
	memset(bl, 0, sizeof(bl));
	if (bwfm_fwvar_cmd_get_data(sc, BWFM_C_GET_BANDLIST, bl,
	    sizeof(bl)) == 0) {
		for (i = 1; i <= letoh32(bl[0]) && i < nitems(bl); i++)
			(void) strlcat(bands,
			    letoh32(bl[i]) == BWFM_BAND_2G ? " 2G" :
			    letoh32(bl[i]) == BWFM_BAND_5G ? " 5G" : " ?",
			    sizeof(bands));
	}
	ch = malloc(chsz, M_TEMP, M_WAITOK | M_ZERO);
	ch[0] = htole32(64);
	if (bwfm_fwvar_cmd_get_data(sc, BWFM_C_GET_VALID_CHANNELS, ch,
	    chsz) == 0) {
		n = MIN(letoh32(ch[0]), 64);
		for (i = 1; i <= n; i++) {
			c = letoh32(ch[i]);
			if (c <= 14) {
				n2++;
			} else {
				n5++;
				if (lo5 == 0)
					lo5 = c;
				hi5 = c;
			}
		}
	}
	free(ch, M_TEMP, chsz);
	bwfm_log("%s: country %s/%d (ccode %s), bands%s, valid channels: "
	    "%u at 2.4 GHz, %u at 5 GHz (%u-%u)\n", DEVNAME(sc), cc.abbrev,
	    (int)letoh32(cc.rev), cc.ccode, bands[0] ? bands : " none",
	    n2, n5, lo5, hi5);
}
'''

# --- the country from bwfm.conf ("country", ISO 3166 alpha-2, and
# "country-rev"), set at init as Linux's brcmf_cfg80211_reg_notifier with
# no country table: abbreviation and ccode the alpha-2 code, revision 0
# unless configured.  Unset: the firmware's own (NVRAM/CLM) country.
e.rep("""	bwfm_print_regulatory(sc);
""", """	bwfm_set_country(sc);
	bwfm_print_regulatory(sc);
""")
e.rep("""static void	 bwfm_print_regulatory(struct bwfm_softc *);
""", """static void	 bwfm_print_regulatory(struct bwfm_softc *);
static void	 bwfm_set_country(struct bwfm_softc *);
""")

# the BSSs the firmware reports, one line each: bwfm_scan_log 1 every
# scan, 2 (default) the first two scans after attach, 0 none
e.rep("""/* log the firmware's TX/RX rate at each link speed query */
int bwfm_rate_log = 0;
""", """/* log the firmware's TX/RX rate at each link speed query */
int bwfm_rate_log = 0;
/* log each BSS of a scan: 1 always, 2 the first two scans, 0 never */
int bwfm_scan_log = 2;
""")
e.rep("""			sc->sc_scan_n2 = sc->sc_scan_n5 = sc->sc_scan_nochan = 0;
""", """			sc->sc_scan_n2 = sc->sc_scan_n5 = sc->sc_scan_nochan = 0;
			sc->sc_scans++;
""")
e.rep("""	chan = chanidx & IEEE80211_CHAN_MAX;
	if (chan > 14)
""", """	chan = chanidx & IEEE80211_CHAN_MAX;
	if (bwfm_scan_log == 1 || (bwfm_scan_log == 2 && sc->sc_scans <= 2)) {
		char ss[BWFM_MAX_SSID_LEN + 1];
		size_t i, sl = MIN(bss->ssid_len, BWFM_MAX_SSID_LEN);

		for (i = 0; i < sl; i++)
			ss[i] = (bss->ssid[i] >= 0x20 && bss->ssid[i] < 0x7f) ?
			    bss->ssid[i] : '?';
		ss[sl] = '\\0';
		bwfm_log("%s: bss %s \\"%s\\" chanspec 0x%04x channel %u "
		    "(ctl %u), RSSI %d dBm, %u bytes of IEs\\n", DEVNAME(sc),
		    ether_sprintf(bss->bssid), ss, letoh16(bss->chanspec),
		    chan, bss->ctl_ch, (int16_t)letoh16(bss->rssi),
		    letoh32(bss->ie_length));
	}
	if (chan > 14)
""")

e.s += r'''
static void
bwfm_set_country(struct bwfm_softc *sc)
{
	dev_info_t *dip = sc->sc_dev.dv_dip;
	struct {
		char		abbrev[4];
		uint32_t	rev;
		char		ccode[4];
	} cc;
	char *s;
	int rev;

	if (ddi_prop_lookup_string(DDI_DEV_T_ANY, dip, DDI_PROP_DONTPASS,
	    "country", &s) != DDI_PROP_SUCCESS)
		return;
	if (strlen(s) != 2 || s[0] < 'A' || s[0] > 'Z' || s[1] < 'A' ||
	    s[1] > 'Z') {
		printf("%s: bwfm.conf country \"%s\" is not an ISO 3166 "
		    "alpha-2 code\n", DEVNAME(sc), s);
		ddi_prop_free(s);
		return;
	}
	rev = ddi_prop_get_int(DDI_DEV_T_ANY, dip, DDI_PROP_DONTPASS,
	    "country-rev", 0);
	memset(&cc, 0, sizeof(cc));
	memcpy(cc.abbrev, s, 2);
	memcpy(cc.ccode, s, 2);
	cc.rev = htole32(rev);
	if (bwfm_fwvar_var_set_data(sc, "country", &cc, sizeof(cc)) != 0)
		printf("%s: the firmware refused country %s/%d\n",
		    DEVNAME(sc), s, rev);
	ddi_prop_free(s);
}
'''

# --- a scan while joined.  net80211 does not scan in RUN (wifi_cmd_scan),
# so dladm scan-wifi and NWAM saw only the table of the last scan before
# the join, a scan directed at the joined network.  The firmware scans
# off-channel while associated (Linux's cfg80211 scans do), so
# bwfm_bgscan (from bwfm_m_ioctl's WL_SCAN) runs an escan in RUN and adds
# its results to the scan table without leaving RUN.
e.rep("""		if (ic->ic_state != IEEE80211_S_SCAN) {
			DPRINTF(("%s: scan result (%u) while not in SCAN\\n",
			    DEVNAME(sc), ntohl(e->msg.status)));
			break;
		}
		if (ntohl(e->msg.status) != BWFM_E_STATUS_SUCCESS &&
		    ntohl(e->msg.status) != BWFM_E_STATUS_PARTIAL) {
			DPRINTF(("%s: unexpected scan result (%u)\\n",
			    DEVNAME(sc), ntohl(e->msg.status)));
			break;
		}""", """		if (ic->ic_state != IEEE80211_S_SCAN && !sc->sc_bgscan) {
			DPRINTF(("%s: scan result (%u) while not in SCAN\\n",
			    DEVNAME(sc), ntohl(e->msg.status)));
			break;
		}
		if (ntohl(e->msg.status) != BWFM_E_STATUS_SUCCESS &&
		    ntohl(e->msg.status) != BWFM_E_STATUS_PARTIAL) {
			DPRINTF(("%s: unexpected scan result (%u)\\n",
			    DEVNAME(sc), ntohl(e->msg.status)));
			if (sc->sc_bgscan) {
				sc->sc_bgscan = 0;
				sc->sc_scanning = 0;
			}
			break;
		}""")
e.rep("""			    sc->sc_scan_nochan);
			ieee80211_end_scan(ic);
			break;""", """			    sc->sc_scan_nochan);
			if (sc->sc_bgscan) {
				/* joined: no selection, no join */
				sc->sc_bgscan = 0;
				break;
			}
			ieee80211_end_scan(ic);
			break;""")
e.rep("""	/* net80211 takes the frame as received on the current channel */
	ic->ic_curchan = &ic->ic_sup_channels[chan];
	(void) ieee80211_input(ic, mp, ic->ic_bss, rssi, 0);""", """	if (sc->sc_bgscan) {
		/*
		 * Joined: net80211 adds a beacon to the scan table only
		 * with F_SCAN, and takes it as received on ic_curchan;
		 * both go back to the joined state after the frame.
		 */
		struct ieee80211_channel *cur = ic->ic_curchan;

		mutex_enter(&ic->ic_genlock);
		ic->ic_flags |= IEEE80211_F_SCAN;
		ic->ic_curchan = &ic->ic_sup_channels[chan];
		mutex_exit(&ic->ic_genlock);
		(void) ieee80211_input(ic, mp, ic->ic_bss, rssi, 0);
		mutex_enter(&ic->ic_genlock);
		ic->ic_curchan = cur;
		ic->ic_flags &= ~IEEE80211_F_SCAN;
		mutex_exit(&ic->ic_genlock);
		return;
	}
	/* net80211 takes the frame as received on the current channel */
	ic->ic_curchan = &ic->ic_sup_channels[chan];
	(void) ieee80211_input(ic, mp, ic->ic_bss, rssi, 0);""")

# the country taken from bwfm.conf, in the log
e.rep("""	if (bwfm_fwvar_var_set_data(sc, "country", &cc, sizeof(cc)) != 0)
		printf("%s: the firmware refused country %s/%d\\n",
		    DEVNAME(sc), s, rev);
""", """	if (bwfm_fwvar_var_set_data(sc, "country", &cc, sizeof(cc)) != 0)
		printf("%s: the firmware refused country %s/%d\\n",
		    DEVNAME(sc), s, rev);
	else
		bwfm_log("%s: country %s/%d from bwfm.conf\\n", DEVNAME(sc),
		    s, rev);
""")

e.s += r'''
/*
 * illumos: an escan while joined, for dladm scan-wifi and NWAM; waits
 * up to 8 s for the firmware to finish, so the caller reads the new
 * scan table.
 */
void
bwfm_bgscan(struct bwfm_softc *sc)
{
	struct ieee80211com *ic = &sc->sc_ic;
	int i;

	if (ic->ic_state != IEEE80211_S_RUN || sc->sc_scanning)
		return;
	sc->sc_bgscan = 1;
	sc->sc_scanning = 1;
	sc->sc_scan_n2 = sc->sc_scan_n5 = sc->sc_scan_nochan = 0;
	sc->sc_scans++;
	bwfm_scan(sc);
	for (i = 0; i < 80 && sc->sc_bgscan; i++)
		delay(drv_usectohz(100000));
	if (sc->sc_bgscan) {
		bwfm_scan_abort(sc);
		sc->sc_bgscan = 0;
		sc->sc_scanning = 0;
	}
}
'''

# --- a scan while joined ends when net80211 leaves RUN: the real scan
# (SCAN) or the disconnect (INIT) takes over; otherwise the real scan's
# results would take the joined path and net80211 would never end it.
e.rep("""	case IEEE80211_S_INIT:
		if (sc->sc_scanning) {
			bwfm_scan_abort(sc);
			sc->sc_scanning = 0;
		}
""", """	case IEEE80211_S_INIT:
		if (sc->sc_scanning) {
			bwfm_scan_abort(sc);
			sc->sc_scanning = 0;
		}
		sc->sc_bgscan = 0;
""")
e.rep("""		/* If we tried to connect, abort. */
		if (ostate > IEEE80211_S_SCAN) {
			bwfm_fwvar_cmd_set_data(sc, BWFM_C_DISASSOC, NULL, 0);
			mac_link_update(ic->ic_mach, LINK_STATE_DOWN);
		}
""", """		/* If we tried to connect, abort. */
		if (ostate > IEEE80211_S_SCAN) {
			bwfm_fwvar_cmd_set_data(sc, BWFM_C_DISASSOC, NULL, 0);
			mac_link_update(ic->ic_mach, LINK_STATE_DOWN);
		}
		if (sc->sc_bgscan) {
			bwfm_scan_abort(sc);
			sc->sc_bgscan = 0;
			sc->sc_scanning = 0;
		}
""")

# a country the firmware takes but has no channels for (not in its CLM)
# must not leave the interface without any: back to the firmware's own
e.rep("""	memset(&cc, 0, sizeof(cc));
	memcpy(cc.abbrev, s, 2);
	memcpy(cc.ccode, s, 2);
	cc.rev = htole32(rev);
	if (bwfm_fwvar_var_set_data(sc, "country", &cc, sizeof(cc)) != 0)
		printf("%s: the firmware refused country %s/%d\\n",
		    DEVNAME(sc), s, rev);
	else
		bwfm_log("%s: country %s/%d from bwfm.conf\\n", DEVNAME(sc),
		    s, rev);
	ddi_prop_free(s);""", """	memset(&old, 0, sizeof(old));
	(void) bwfm_fwvar_var_get_data(sc, "country", &old, sizeof(old));
	old.abbrev[3] = old.ccode[3] = '\\0';
	memset(&cc, 0, sizeof(cc));
	memcpy(cc.abbrev, s, 2);
	memcpy(cc.ccode, s, 2);
	cc.rev = htole32(rev);
	if (bwfm_fwvar_var_set_data(sc, "country", &cc, sizeof(cc)) != 0) {
		printf("%s: the firmware refused country %s/%d, keeps %s/%d\\n",
		    DEVNAME(sc), s, rev, old.ccode, (int)letoh32(old.rev));
	} else if (bwfm_count_channels(sc, &n2, &n5) != 0 || n2 + n5 == 0) {
		printf("%s: no valid channels with country %s/%d, back to "
		    "%s/%d\\n", DEVNAME(sc), s, rev, old.ccode,
		    (int)letoh32(old.rev));
		(void) bwfm_fwvar_var_set_data(sc, "country", &old,
		    sizeof(old));
	} else {
		bwfm_log("%s: country %s/%d from bwfm.conf\\n", DEVNAME(sc),
		    s, rev);
	}
	ddi_prop_free(s);""")
e.rep("""	} cc;
	char *s;
	int rev;

	if (ddi_prop_lookup_string(DDI_DEV_T_ANY, dip, DDI_PROP_DONTPASS,""", """	} cc, old;
	char *s;
	int rev;
	uint32_t n2 = 0, n5 = 0;

	if (ddi_prop_lookup_string(DDI_DEV_T_ANY, dip, DDI_PROP_DONTPASS,""")
e.rep("""static void	 bwfm_set_country(struct bwfm_softc *);
""", """static void	 bwfm_set_country(struct bwfm_softc *);
static int	 bwfm_count_channels(struct bwfm_softc *, uint32_t *,
		     uint32_t *);
""")
e.s += r'''
/* the firmware's valid channels at 2.4 and 5 GHz; 0, or -1 if unknown */
static int
bwfm_count_channels(struct bwfm_softc *sc, uint32_t *n2, uint32_t *n5)
{
	const size_t chsz = sizeof (uint32_t) * 65;
	uint32_t *ch, i, n;
	int err;

	*n2 = *n5 = 0;
	ch = malloc(chsz, M_TEMP, M_WAITOK | M_ZERO);
	ch[0] = htole32(64);
	err = bwfm_fwvar_cmd_get_data(sc, BWFM_C_GET_VALID_CHANNELS, ch, chsz);
	if (err == 0) {
		n = MIN(letoh32(ch[0]), 64);
		for (i = 1; i <= n; i++) {
			if (letoh32(ch[i]) <= 14)
				(*n2)++;
			else
				(*n5)++;
		}
	}
	free(ch, M_TEMP, chsz);
	return (err == 0 ? 0 : -1);
}
'''

e.save()
