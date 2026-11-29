/*
 * ntp_rfc.h - helpers aligned with NTP RFCs / BCP 8633
 *
 * RFC 5905  NTPv4 protocol
 * RFC 7822  Extension fields / MAC framing
 * RFC 8573  Deprecate MD5 MAC; prefer AES-CMAC
 * RFC 8633  NTP Best Current Practices
 * RFC 8915  Network Time Security (not implemented in this tree)
 */
#ifndef NTP_RFC_H
#define NTP_RFC_H

#include "ntp.h"

/*
 * RFC 8915 Network Time Security is not implemented here.
 */
#ifndef NTP_HAVE_NTS
#define NTP_HAVE_NTS 0
#endif

/* draft-ietf-ntp-data-minimization: CSPRNG client Transmit Timestamp */
int ntp_client_xmt_nonce(l_fp* nonce);

/*
 * True if ppoll is within the RFC 5905 poll range (before KoD clamp).
 */
static inline int
ntp_kod_poll_in_range(
    u_char ppoll)
{
    return ((ppoll >= NTP_MINPOLL) && (ppoll <= NTP_MAXPOLL));
}

/*
 * Clamp an accepted RATE KoD poll to RFC 8633 §5.4.
 * Caller must first reject values outside [NTP_MINPOLL, NTP_MAXPOLL].
 */
static inline u_char
ntp_clamp_kod_poll(
    u_char ppoll)
{
    if (ppoll > NTP_MAXKODPOLL)
    {
        return (u_char)NTP_MAXKODPOLL;
    }
    return ppoll;
}

/*
 * RFC 8633 §5.4: effective peer poll for an accepted RATE KoD.
 * Returns 0 if pkt_ppoll is outside the RFC 5905 range (caller drops).
 * Do not apply pkt->ppoll to the peer before calling this.
 */
static inline u_char
ntp_rate_kod_peer_poll(
    u_char pkt_ppoll)
{
    if (!ntp_kod_poll_in_range(pkt_ppoll))
    {
        return 0;
    }
    return ntp_clamp_kod_poll(pkt_ppoll);
}

/*
 * RFC 8633 §5.4: a RATE KoD must increase (never decrease) the client's
 * polling interval. Floor against the association's configured minpoll,
 * and never exceed maxpoll (N33).
 */
static inline u_char
ntp_rate_kod_minpoll(
    u_char kod_poll,
    u_char minpoll,
    u_char maxpoll)
{
    u_char p;

    p = (kod_poll > minpoll) ? kod_poll : minpoll;
    if (p > maxpoll)
    {
        p = maxpoll;
    }
    return p;
}

/*
 * True when the RATE KoD asks for a longer poll than maxpoll allows
 * (N38). The client keeps maxpoll; operators should raise it.
 */
static inline int
ntp_rate_kod_limited_by_maxpoll(
    u_char kod_poll,
    u_char maxpoll)
{
    return (kod_poll > maxpoll);
}

/*
 * Symmetric-key request: refuse to mobilize or answer with a key the
 * source IP is not trusted for (N32). keyid 0 / Autokey skip.
 */
static inline int
ntp_mobilize_keyid_needs_ip_check(
    keyid_t keyid)
{
    return ((keyid != 0) && (keyid <= NTP_MAXKEY));
}

/*
 * Apply authIP only for a verified symmetric MAC (N34/N47). MS-SNTP
 * (AUTH_NONE with RES_MSSNTP) and crypto-NAK paths must not be gated.
 * auth_ok: nonzero when is_authentic == AUTH_OK.
 * Used for fxmit replies and mobilize (NEWPASS/MANYCAST/NEWBCL).
 */
static inline int
ntp_fxmit_needs_authip_check(
    keyid_t keyid,
    int auth_ok)
{
    return (auth_ok && ntp_mobilize_keyid_needs_ip_check(keyid));
}

/* Alias: mobilize paths share the AUTH_OK gate (N47). */
static inline int
ntp_mobilize_needs_authip_check(
    keyid_t keyid,
    int auth_ok)
{
    return ntp_fxmit_needs_authip_check(keyid, auth_ok);
}

/*
 * On authIP failure for a verified MAC, reply with a crypto-NAK
 * (keyid 0) for parity with AUTH_ERROR (N37/N44).
 */
static inline keyid_t
ntp_authip_fail_reply_keyid(void)
{
    return 0;
}

/*
 * Symmetric ACTIVE/PASSIVE authIP failure should crypto-NAK when a
 * MAC was present, matching the digest-fail path (N44).
 */
static inline int
ntp_sym_authip_should_nak(
    u_char hismode,
    int has_mac)
{
    return (has_mac &&
            ((hismode == MODE_ACTIVE) || (hismode == MODE_PASSIVE)));
}

/*
 * NEWPASS authIP fail (no peer yet) should count as badauth and emit
 * PEVNT_AUTH for parity with the PROCPKT path (N48). Shared by
 * mobilize/fxmit authIP failures (N50).
 */
static inline int
ntp_mobilize_authip_counts_badauth(void)
{
    return 1;
}

static inline int
ntp_authip_fail_counts_badauth(void)
{
    return ntp_mobilize_authip_counts_badauth();
}

/*
 * Symmetric crypto-NAK reply mode (N52/N54). RFC 5905 Fig. 1:
 * ACTIVE solicitation → PASSIVE; PASSIVE → ACTIVE.
 */
static inline u_char
ntp_sym_nak_reply_mode(
    u_char hismode)
{
    if (hismode == MODE_ACTIVE)
    {
        return MODE_PASSIVE;
    }
    if (hismode == MODE_PASSIVE)
    {
        return MODE_ACTIVE;
    }
    return MODE_ACTIVE;
}

/*
 * NEWPASS reply mode for crypto-NAK / error replies (N52).
 * RFC 5905 Fig. 1: ACTIVE solicitation → PASSIVE reply.
 */
static inline u_char
ntp_newpass_reply_mode(void)
{
    return ntp_sym_nak_reply_mode(MODE_ACTIVE);
}

/*
 * Prefer a source-address msyslog over NULL-peer report_event for
 * pre-association authIP fails (N51).
 */
static inline int
ntp_authip_fail_log_with_source(void)
{
    return 1;
}

/*
 * Minimum seconds between authIP source logs (N56). Holders of a
 * valid key on an untrusted IP must not flood LOG_INFO.
 */
#ifndef NTP_AUTHIP_LOG_INTERVAL
#define NTP_AUTHIP_LOG_INTERVAL 60U
#endif

static inline u_long
ntp_authip_log_interval(void)
{
    return NTP_AUTHIP_LOG_INTERVAL;
}

/*
 * True when enough time has elapsed since last_log (0 = never).
 */
static inline int
ntp_authip_log_allow(
    u_long now,
    u_long last_log,
    u_long interval)
{
    if (last_log == 0)
    {
        return 1;
    }
    return ((now - last_log) >= interval);
}

/*
 * AuthIP fail counts as badauth, not also restricted (N58).
 */
static inline int
ntp_authip_fail_counts_restricted(void)
{
    return 0;
}

/*
 * Per-site timers so one authIP path cannot suppress another (N62).
 */
static inline int
ntp_authip_log_uses_per_site_timer(void)
{
    return 1;
}

/*
 * Control-plane (mode-6/7) authIP only after a verified MAC (N64),
 * matching receive() AUTH_OK gating (N34/N47).
 */
static inline int
ntp_ctl_authip_after_mac(void)
{
    return 1;
}

/*
 * Mode-7 authenticated request replay cache (N65), sized like mode-6.
 * Keyed on (keyid, tstamp, mac_tag) — mode-7 has no sequence field.
 */
#ifndef PRIV_AUTH_REPLAY_SLOTS
#define PRIV_AUTH_REPLAY_SLOTS 64
#endif
#ifndef PRIV_AUTH_REPLAY_TTL
#define PRIV_AUTH_REPLAY_TTL 300 /* seconds */
#endif

static inline int
ntp_mode7_replay_ttl(void)
{
    return PRIV_AUTH_REPLAY_TTL;
}

static inline int
ntp_mode7_replay_slots(void)
{
    return PRIV_AUTH_REPLAY_SLOTS;
}

/*
 * Count/log mode-7 pre-MAC auth failures (key mismatch, skew) (N66).
 */
static inline int
ntp_mode7_premac_fail_counts_badauth(void)
{
    return 1;
}

/*
 * Mode-7 over-long packets: rate-limit the source log (N68). Prefer
 * INFO over ERR to reduce noise. Count as badlength (N72), not badauth.
 */
static inline int
ntp_mode7_badlen_counts_badauth(void)
{
    return 0;
}

static inline int
ntp_mode7_badlen_counts_badlength(void)
{
    return 1;
}

static inline int
ntp_mode7_badlen_log_info(void)
{
    return 1;
}

/*
 * Mode-7 missing key (authhavekey fail): count as badauth (N69).
 */
static inline int
ntp_mode7_nokey_counts_badauth(void)
{
    return 1;
}

/*
 * Mode-7 format / length drops bump sys_badlength (N70).
 */
static inline int
ntp_mode7_fmt_counts_badlength(void)
{
    return 1;
}

/*
 * When both !mod_okay and missing key, count restricted only (N71).
 * Missing-key badauth applies only when the request is otherwise allowed.
 */
static inline int
ntp_mode7_nokey_badauth_when_mod_okay(
    int mod_okay,
    int have_key)
{
    return (mod_okay && !have_key && ntp_mode7_nokey_counts_badauth());
}

/*
 * RES_NOMODIFY applies to needs_auth mode-7 ops even when authenticate
 * is off (N78).
 */
static inline int
ntp_mode7_enforce_nomodify_without_auth(
    int needs_auth,
    int authenticate,
    int mod_okay)
{
    return (needs_auth && !authenticate && !mod_okay);
}

/*
 * Authenticated control-plane replay rejects count as badauth (N73/N74).
 */
static inline int
ntp_ctl_replay_counts_badauth(void)
{
    return 1;
}

/*
 * Mode-6 framing / short / version drops bump sys_badlength (N75).
 */
static inline int
ntp_mode6_fmt_counts_badlength(void)
{
    return 1;
}

/*
 * Mode-7 early header sanity drop logs at INFO (N76), matching N68.
 */
static inline int
ntp_mode7_drop_test_log_info(void)
{
    return 1;
}

/*
 * Mode-7 INFO_ERR_FMT replies (including handlers) bump badlength (N77).
 * Framing sites that call req_ack rely on this instead of local bumps.
 */
static inline int
ntp_mode7_req_ack_fmt_counts_badlength(void)
{
    return 1;
}

/*
 * Mode-6 WRITEVAR honors RES_NOMODIFY like configure/saveconfig (N80).
 */
static inline int
ntp_mode6_writevar_honors_nomodify(void)
{
    return 1;
}

/*
 * Mode-7 handler INFO_ERR_FMT rejects log at INFO, rate-limited (N79).
 */
static inline int
ntp_mode7_handler_fmt_log_info(void)
{
    return 1;
}

/*
 * Mode-6 framing drops log at INFO, rate-limited (N81).
 */
static inline int
ntp_mode6_fmt_log_info(void)
{
    return 1;
}

/*
 * Mode-6 SETTRAP honors RES_NOMODIFY like WRITEVAR (N82).
 */
static inline int
ntp_mode6_settrap_honors_nomodify(void)
{
    return 1;
}

/*
 * Mode-7 set_keyid invalid-key rejects log at INFO, rate-limited (N83).
 */
static inline int
ntp_mode7_keyid_reject_log_info(void)
{
    return 1;
}

/*
 * Mode-7 RES_NOMODIFY rejects log at NOTICE like mode-6 (N84).
 */
static inline int
ntp_mode7_nomodify_log_notice(void)
{
    return 1;
}

/*
 * Mode-6 UNSETTRAP honors RES_NOMODIFY like SETTRAP (N85).
 */
static inline int
ntp_mode6_unsettrap_honors_nomodify(void)
{
    return 1;
}

/*
 * Mode-6 SETTRAP RES_NOTRAP rejects log at NOTICE and count restricted (N86).
 */
static inline int
ntp_mode6_notrap_log_notice(void)
{
    return 1;
}

/*
 * Mode-7 ADD_TRAP honors RES_NOTRAP like mode-6 SETTRAP (N87).
 * CLR_TRAP remains allowed under RES_NOTRAP alone (UNSETTRAP parity).
 */
static inline int
ntp_mode7_addtrap_honors_notrap(void)
{
    return 1;
}

/*
 * Wire stratum after KoD classification: usable samples are 1..15 (N49).
 * Stratum 0 is STRATUM_PKT_UNSPEC (KoD / unspecified), not STRATUM_UNSPEC.
 */
static inline int
ntp_wire_stratum_usable(
    u_char pkt_stratum)
{
    return ((pkt_stratum != STRATUM_PKT_UNSPEC) &&
            (pkt_stratum < STRATUM_UNSPEC));
}

/*
 * Early unicast filter may admit stratum 0 so KoD can be classified;
 * reject only stratum >= 16 (N49).
 */
static inline int
ntp_wire_stratum_ok_for_kod_check(
    u_char pkt_stratum)
{
    return (pkt_stratum < STRATUM_UNSPEC);
}

/*
 * draft-ietf-ntp-data-minimization: Precision SHOULD be 0x20.
 */
#ifndef NTP_CLIENT_PRECISION_MINIMIZED
#define NTP_CLIENT_PRECISION_MINIMIZED ((s_char)0x20)
#endif

/*
 * Zero client-identifying NTP header fields for a mode-3 request.
 * Transmit timestamp is left for the caller (CSPRNG nonce). Aligns
 * with draft-ietf-ntp-data-minimization / modern privacy guidance.
 */
static inline void
ntp_minimize_client_header(
    struct pkt* pkt,
    u_char version,
    u_char ppoll)
{
    pkt->li_vn_mode = PKT_LI_VN_MODE(LEAP_NOWARNING, version, MODE_CLIENT);
    pkt->stratum = STRATUM_PKT_UNSPEC;
    pkt->ppoll = ppoll;
    pkt->precision = NTP_CLIENT_PRECISION_MINIMIZED;
    pkt->rootdelay = 0;
    pkt->rootdisp = 0;
    pkt->refid = 0;
    L_CLR(&pkt->reftime);
    L_CLR(&pkt->org);
    L_CLR(&pkt->rec);
}

/*
 * RFC 5905 §7.4: DENY/RSTR require demobilization of the association
 * and cessation of further client packets. Always unpeer, including
 * FLAG_CONFIG peers (operator remobilizes via config/restart).
 */
static inline int
ntp_kod_deny_should_unpeer(
    u_short peer_flags)
{
    (void)peer_flags;
    return 1;
}

/*
 * RFC 8573: MD5 MACs MUST be deprecated. When NTP_REJECT_MD5 is 1,
 * MD5 symmetric keys are refused at load and omitted from ntp-keygen.
 * Default: reject when AES-CMAC is available; allow otherwise for
 * interop. Override with -DNTP_REJECT_MD5=0 or --enable-md5-mac.
 */
#ifndef NTP_REJECT_MD5
# if defined(OPENSSL) && defined(ENABLE_CMAC)
#  define NTP_REJECT_MD5 1
# else
#  define NTP_REJECT_MD5 0
# endif
#endif

static inline int
ntp_md5_mac_allowed(void)
{
    return (NTP_REJECT_MD5 == 0);
}

/*
 * Minimum symmetric-key material length (octets). AES-128-CMAC requires
 * 16; apply the same floor to other MAC types for key strength.
 */
#ifndef NTP_MAC_MIN_KEY_OCTETS
#define NTP_MAC_MIN_KEY_OCTETS 16U
#endif

static inline int
ntp_mac_keylen_ok(
    size_t key_octets)
{
    return (key_octets >= NTP_MAC_MIN_KEY_OCTETS);
}

/*
 * Allow-list for symmetric MAC key types (RFC 8573). Implemented in
 * libntp/authreadkeys.c so OpenSSL NID tables stay in one place.
 */
int ntp_mac_keytype_allowed(int keytype);

/* RFC 7822 §7.5: every extension field is at least 16 octets. */
#ifndef NTP_MIN_EF_LEN
#define NTP_MIN_EF_LEN 16U
#endif

/*
 * RFC 7822 §7.5.1.4: last (or only) EF with no following MAC is at
 * least 28 octets so it cannot be confused with a MAC.
 */
#ifndef NTP_MIN_EF_LEN_NO_MAC
#define NTP_MIN_EF_LEN_NO_MAC 28U
#endif

/*
 * Validate an NTP extension-field length.
 * is_last_without_mac: remaining post-header bytes after this EF == 0.
 */
static inline int
ntp_ef_len_valid(
    u_int len,
    int is_last_without_mac)
{
    if ((len % 4U) != 0U)
    {
        return 0;
    }
    if (is_last_without_mac)
    {
        return (len >= NTP_MIN_EF_LEN_NO_MAC);
    }
    return (len >= NTP_MIN_EF_LEN);
}

/*
 * Non-zero ppoll must be in the RFC 5905 poll range. Zero is allowed
 * for data-minimized client packets.
 */
static inline int
ntp_ppoll_acceptable(
    u_char ppoll)
{
    return ((ppoll == 0) || ntp_kod_poll_in_range(ppoll));
}

/*
 * Basic-mode (flip==0) packets with a zero transmit timestamp are
 * unusable: return before peer state updates so a spoofed zero-xmt
 * packet cannot adopt ppoll or consume xmt_local (N7).
 */
static inline int
ntp_basic_mode_drop_zero_xmt(
    int flip)
{
    return (flip == 0);
}

/*
 * After process_packet: clear xmt_local only for an accepted sample
 * (no PKT_TEST_MASK bits). TEST3-only must not wipe T1 (N7); the
 * prior (~TEST3) mask treated TEST3-only as success.
 */
static inline int
ntp_should_clear_xmt_local(
    u_short flash)
{
    return ((flash & PKT_TEST_MASK) == 0);
}

/*
 * Continue post-process_packet updates (poll / interleave phase)?
 * Other flash bits always stop. TEST3-only continues only in
 * interleaved mode (Bug 2734). Basic mode stops so T1 is kept.
 */
static inline int
ntp_receive_continue_after_flash(
    u_short flash,
    int flip)
{
    if ((~TEST3 & flash) & PKT_TEST_MASK)
    {
        return 0;
    }
    if (!(flash & PKT_TEST_MASK))
    {
        return 1;
    }
    return (flip != 0);
}

/*
 * RFC 5905 §8 TEST3: basic-mode non-broadcast replies need a nonzero
 * receive timestamp (N8). Interleaved mode already checks p_rec.
 */
static inline int
ntp_basic_mode_zero_rec(
    int flip,
    u_char hismode,
    const l_fp* p_rec)
{
    return ((flip == 0) && (hismode != MODE_BROADCAST) &&
            L_ISZERO(p_rec));
}

/*
 * Flash-failed client/server replies must not commit peer state
 * (rec/dst/xmt/ppoll/timelastrec). Spoofed TEST2/TEST3 can otherwise
 * pin ppoll to minpoll (N11).
 *
 * Only MODE_SERVER: symmetric ACTIVE/PASSIVE must still commit
 * rec/dst on zero-org bootstrap packets (N22).
 */
static inline int
ntp_basic_mode_skip_state_commit(
    int flip,
    u_char hismode,
    u_short flash)
{
    return ((flip == 0) && (hismode == MODE_SERVER) &&
            ((flash & (TEST2 | TEST3)) != 0));
}

/*
 * Interleaved flash that must not commit xmt/ppoll/rec/dst:
 * - TEST2 (org != dst) (N43)
 * - TEST3 with zero p_rec (N40)
 * - TEST3 with zero p_xmt (would overwrite peer->xmt with 0) (N43)
 * Bug 2734 nonzero-rec TEST3 with nonzero xmt still commits.
 */
static inline int
ntp_interleave_skip_flash_commit(
    int flip,
    u_short flash,
    const l_fp* p_rec,
    const l_fp* p_xmt)
{
    if (flip == 0)
    {
        return 0;
    }
    if (flash & TEST2)
    {
        return 1;
    }
    if ((flash & TEST3) == 0)
    {
        return 0;
    }
    return (L_ISZERO(p_rec) || L_ISZERO(p_xmt));
}

/*
 * Compatibility wrapper for N40 zero-rec-only checks in tests.
 */
static inline int
ntp_interleave_skip_zero_rec_commit(
    int flip,
    u_short flash,
    const l_fp* p_rec)
{
    l_fp nonzero_xmt;

    nonzero_xmt.l_ui = 1;
    nonzero_xmt.l_uf = 0;
    return ntp_interleave_skip_flash_commit(flip, flash, p_rec,
                                            &nonzero_xmt);
}

/*
 * Final interleaved rec/dst update needs a nonzero packet receive
 * timestamp (N40).
 */
static inline int
ntp_interleave_allow_rec_commit(
    int flip,
    const l_fp* p_rec)
{
    return ((flip != 0) && !L_ISZERO(p_rec));
}

/*
 * Apply pending interleaved XBOGUS only after AUTH succeeds (N42),
 * mirroring basic_org_accepted deferral.
 */
static inline u_int
ntp_flags_after_pending_xbogus(
    u_int flags,
    int pending)
{
    if (pending)
    {
        return (flags | FLAG_XBOGUS);
    }
    return flags;
}

/*
 * After AUTH: clear XBOGUS consumed at entry (already flashed TEST3),
 * then apply any new pending XBOGUS for the next packet (N42/N45).
 * Clearing before apply preserves a same-packet pending set.
 */
static inline u_int
ntp_flags_after_xbogus_auth(
    u_int flags,
    int consumed,
    int pending)
{
    if (consumed)
    {
        flags &= ~FLAG_XBOGUS;
    }
    return ntp_flags_after_pending_xbogus(flags, pending);
}

/*
 * Entry FLAG_XBOGUS should flash TEST3 without clearing the flag
 * until AUTH succeeds (N45).
 */
static inline int
ntp_xbogus_at_entry(
    u_int flags)
{
    return ((flags & FLAG_XBOGUS) != 0);
}

/*
 * Unsigned RATE KoD may pass auth gates for keyed peers after the
 * origin has already matched (N23). DENY/RSTR still require a MAC.
 */
static inline int
ntp_allow_unsigned_rate_kod(
    int kiss_is_rate,
    int has_mac)
{
    return (kiss_is_rate && (has_mac == 0));
}

/*
 * Pool/manycast solicitation match requires nonzero org on both sides
 * so a pre-xmit aorg==0 association cannot mobilize on org=0 (N12).
 */
static inline int
ntp_org_match_nonzero(
    const l_fp* p_org,
    const l_fp* expected)
{
    return (!L_ISZERO(p_org) && !L_ISZERO(expected) &&
            L_ISEQU(p_org, expected));
}

/*
 * Accept NTPv4 and prior credible versions only (N13).
 */
static inline int
ntp_version_acceptable(
    u_char version)
{
    return ((version >= NTP_OLDVERSION) && (version <= NTP_VERSION));
}

/*
 * Rate-limit KoD is emitted before the request MAC is verified.
 * Always use keyid 0 (unsigned) to avoid a pre-auth MAC oracle (N14).
 */
static inline keyid_t
ntp_rate_limit_kod_keyid(void)
{
    return 0;
}

/*
 * Wire length for an unsigned rate-limit KoD: never append a
 * crypto-NAK trailer when keyid is 0 (N20).
 */
static inline int
ntp_unsigned_kod_sendlen(void)
{
    return LEN_PKT_NOMAC;
}

/*
 * RFC 5905 §8 TEST7-ish: root distance (rootdelay/2 + rootdisp)
 * must be below MAXDISPERSE (N19).
 */
static inline int
ntp_rootdist_acceptable(
    double rootdelay,
    double rootdisp)
{
    return ((rootdelay / 2.0 + rootdisp) < MAXDISPERSE);
}

#endif /* NTP_RFC_H */
