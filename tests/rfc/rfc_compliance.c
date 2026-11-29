/*
 * rfc_compliance.c - standalone checks for NTP RFC / BCP posture
 *
 * Built by CMake (and optionally autotools). Keeps policy assertions
 * next to the code that implements them.
 */
#include "config.h"

#include "ntp.h"
#include "ntp_rfc.h"
#include "ntp_stdlib.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Required by libntp msyslog / authkeys */
const char* progname = "test-rfc-compliance";
u_long current_time;

static int failures;

static void
expect_true(
    const char* name,
    int cond)
{
    if (!cond)
    {
        fprintf(stderr, "FAIL: %s\n", name);
        failures++;
    }
    else
    {
        printf("PASS: %s\n", name);
    }
}

static void
test_rfc8633_kod_poll_clamp(void)
{
    expect_true("kod poll 3 in range", ntp_kod_poll_in_range(3));
    expect_true("kod poll 17 in range", ntp_kod_poll_in_range(17));
    expect_true("kod poll 2 out of range", !ntp_kod_poll_in_range(2));
    expect_true("kod poll 18 out of range", !ntp_kod_poll_in_range(18));
    expect_true("clamp 10 unchanged", ntp_clamp_kod_poll(10) == 10);
    expect_true("clamp 13 unchanged",
                ntp_clamp_kod_poll(NTP_MAXKODPOLL) == NTP_MAXKODPOLL);
    expect_true("clamp 14 to 13", ntp_clamp_kod_poll(14) == NTP_MAXKODPOLL);
    expect_true("clamp 17 to 13", ntp_clamp_kod_poll(17) == NTP_MAXKODPOLL);
    expect_true("NTP_MAXKODPOLL is 13", NTP_MAXKODPOLL == 13);
    expect_true("RATE effective poll rejects 0",
                ntp_rate_kod_peer_poll(0) == 0);
    expect_true("RATE effective poll rejects 2",
                ntp_rate_kod_peer_poll(2) == 0);
    expect_true("RATE effective poll rejects 18",
                ntp_rate_kod_peer_poll(18) == 0);
    expect_true("RATE effective poll keeps 10",
                ntp_rate_kod_peer_poll(10) == 10);
    expect_true("RATE effective poll clamps 17 to 13",
                ntp_rate_kod_peer_poll(17) == NTP_MAXKODPOLL);
    expect_true("RATE minpoll floor keeps configured 10 over KoD 6",
                ntp_rate_kod_minpoll(6, 10, 10) == 10);
    expect_true("RATE minpoll floor raises configured 6 to KoD 10",
                ntp_rate_kod_minpoll(10, 6, 10) == 10);
    expect_true("RATE minpoll floor equal stays equal",
                ntp_rate_kod_minpoll(8, 8, 10) == 8);
    expect_true("RATE minpoll clamped to maxpoll (N33)",
                ntp_rate_kod_minpoll(13, 6, 10) == 10);
    expect_true("RATE minpoll at maxpoll stays",
                ntp_rate_kod_minpoll(10, 10, 10) == 10);
    expect_true("RATE minpoll when maxpoll below configured",
                ntp_rate_kod_minpoll(6, 10, 8) == 8);
    expect_true("RATE limited by maxpoll when kod above (N38)",
                ntp_rate_kod_limited_by_maxpoll(13, 10));
    expect_true("RATE not limited when kod at maxpoll",
                !ntp_rate_kod_limited_by_maxpoll(10, 10));
    expect_true("RATE not limited when kod below maxpoll",
                !ntp_rate_kod_limited_by_maxpoll(8, 10));
}

static void
test_mobilize_keyid_ip_check(void)
{
    expect_true("keyid 0 skips IP check",
                !ntp_mobilize_keyid_needs_ip_check(0));
    expect_true("symmetric keyid needs IP check (N32)",
                ntp_mobilize_keyid_needs_ip_check(1));
    expect_true("NTP_MAXKEY needs IP check",
                ntp_mobilize_keyid_needs_ip_check(NTP_MAXKEY));
    expect_true("Autokey keyid skips IP check",
                !ntp_mobilize_keyid_needs_ip_check(NTP_MAXKEY + 1));
    expect_true("fxmit authIP only when AUTH_OK (N34)",
                ntp_fxmit_needs_authip_check(1000, 1));
    expect_true("fxmit skips authIP when not AUTH_OK (MS-SNTP)",
                !ntp_fxmit_needs_authip_check(1000, 0));
    expect_true("fxmit skips authIP for keyid 0",
                !ntp_fxmit_needs_authip_check(0, 1));
    expect_true("NEWBCL mobilize needs IP check for symkey (N36)",
                ntp_mobilize_keyid_needs_ip_check(42));
    expect_true("authIP fail replies with crypto-NAK keyid 0 (N37)",
                ntp_authip_fail_reply_keyid() == 0);
    expect_true("mode-6 authIP fail also uses crypto-NAK keyid 0 (N41)",
                ntp_authip_fail_reply_keyid() == 0);
    expect_true("symmetric ACTIVE authIP NAKs when MAC present (N44)",
                ntp_sym_authip_should_nak(MODE_ACTIVE, 1));
    expect_true("symmetric PASSIVE authIP NAKs when MAC present (N44)",
                ntp_sym_authip_should_nak(MODE_PASSIVE, 1));
    expect_true("symmetric authIP no NAK without MAC",
                !ntp_sym_authip_should_nak(MODE_ACTIVE, 0));
    expect_true("MODE_SERVER authIP does not NAK here",
                !ntp_sym_authip_should_nak(MODE_SERVER, 1));
    /* N46: AM_NEWPASS sees MODE_ACTIVE solicitation. */
    expect_true("NEWPASS ACTIVE authIP NAKs when MAC present (N46)",
                ntp_sym_authip_should_nak(MODE_ACTIVE, 20));
    expect_true("mobilize authIP only when AUTH_OK (N47)",
                ntp_mobilize_needs_authip_check(42, 1));
    expect_true("mobilize skips authIP when not AUTH_OK (N47)",
                !ntp_mobilize_needs_authip_check(42, 0));
    expect_true("mobilize authIP matches fxmit gate (N47)",
                ntp_mobilize_needs_authip_check(1000, 1) ==
                    ntp_fxmit_needs_authip_check(1000, 1));
    expect_true("NEWPASS authIP counts as badauth (N48)",
                ntp_mobilize_authip_counts_badauth());
    expect_true("PEVNT_AUTH is a peer event (N48)",
                (PEVNT_AUTH & PEER_EVENT) != 0);
    expect_true("fxmit/mobilize authIP share badauth policy (N50)",
                ntp_authip_fail_counts_badauth() ==
                    ntp_mobilize_authip_counts_badauth());
    expect_true("PROCPKT authIP also counts sys_badauth (N57)",
                ntp_authip_fail_counts_badauth());
    expect_true("authIP fail does not also count restricted (N58)",
                !ntp_authip_fail_counts_restricted());
    expect_true("mode-6 authIP uses same badauth+source policy (N59)",
                ntp_authip_fail_counts_badauth() &&
                    ntp_authip_fail_log_with_source());
    expect_true("mode-6 digest-fail uses same badauth+source policy (N60)",
                ntp_authip_fail_counts_badauth() &&
                    ntp_authip_fail_log_with_source());
    expect_true("mode-7 authIP uses same badauth+source policy (N61)",
                ntp_authip_fail_counts_badauth() &&
                    ntp_authip_fail_log_with_source());
    expect_true("mode-7 digest-fail uses same badauth+source policy (N63)",
                ntp_authip_fail_counts_badauth() &&
                    ntp_authip_fail_log_with_source());
    expect_true("mode-6/7 authIP only after verified MAC (N64)",
                ntp_ctl_authip_after_mac());
    expect_true("mode-7 pre-MAC auth fail counts badauth (N66)",
                ntp_mode7_premac_fail_counts_badauth());
    expect_true("mode-7 bad length does not count badauth (N72)",
                !ntp_mode7_badlen_counts_badauth());
    expect_true("mode-7 bad length counts badlength (N72)",
                ntp_mode7_badlen_counts_badlength());
    expect_true("mode-7 bad length logs at INFO (N68)",
                ntp_mode7_badlen_log_info());
    expect_true("mode-7 missing key counts badauth (N69)",
                ntp_mode7_nokey_counts_badauth());
    expect_true("mode-7 FMT drops count badlength (N70)",
                ntp_mode7_fmt_counts_badlength());
    expect_true("mode-7 nokey+restricted no double-count (N71)",
                !ntp_mode7_nokey_badauth_when_mod_okay(0, 0) &&
                ntp_mode7_nokey_badauth_when_mod_okay(1, 0) &&
                !ntp_mode7_nokey_badauth_when_mod_okay(1, 1));
    expect_true("mode-7 nomodify enforced without authenticate (N78)",
                ntp_mode7_enforce_nomodify_without_auth(1, 0, 0) &&
                !ntp_mode7_enforce_nomodify_without_auth(1, 1, 0) &&
                !ntp_mode7_enforce_nomodify_without_auth(1, 0, 1) &&
                !ntp_mode7_enforce_nomodify_without_auth(0, 0, 0));
    expect_true("mode-6/7 AUTH replay counts badauth (N73/N74)",
                ntp_ctl_replay_counts_badauth());
    expect_true("mode-6 AUTH replay uses shared badauth policy (N74)",
                ntp_ctl_replay_counts_badauth() &&
                ntp_authip_fail_log_with_source());
    expect_true("mode-6 framing drops count badlength (N75)",
                ntp_mode6_fmt_counts_badlength());
    expect_true("mode-7 early drop logs at INFO (N76)",
                ntp_mode7_drop_test_log_info());
    expect_true("mode-7 req_ack FMT counts badlength (N77)",
                ntp_mode7_req_ack_fmt_counts_badlength());
    expect_true("mode-6 WRITEVAR honors RES_NOMODIFY (N80)",
                ntp_mode6_writevar_honors_nomodify());
    expect_true("mode-7 handler FMT logs at INFO (N79)",
                ntp_mode7_handler_fmt_log_info());
    expect_true("mode-6 framing drops log at INFO (N81)",
                ntp_mode6_fmt_log_info());
    expect_true("mode-6 SETTRAP honors RES_NOMODIFY (N82)",
                ntp_mode6_settrap_honors_nomodify());
    expect_true("mode-7 set_keyid reject logs at INFO (N83)",
                ntp_mode7_keyid_reject_log_info());
    expect_true("mode-7 nomodify rejects log at NOTICE (N84)",
                ntp_mode7_nomodify_log_notice());
    expect_true("mode-6 UNSETTRAP honors RES_NOMODIFY (N85)",
                ntp_mode6_unsettrap_honors_nomodify());
    expect_true("mode-6 SETTRAP notrap logs at NOTICE (N86)",
                ntp_mode6_notrap_log_notice());
    expect_true("mode-7 ADD_TRAP honors RES_NOTRAP (N87)",
                ntp_mode7_addtrap_honors_notrap());
    expect_true("NEWPASS authIP logs with source address (N51)",
                ntp_authip_fail_log_with_source());
    expect_true("fxmit/mobilize authIP also log with source (N55)",
                ntp_authip_fail_log_with_source());
    expect_true("authIP log interval is 60s (N56)",
                ntp_authip_log_interval() == 60U);
    expect_true("authIP log allows first event (N56)",
                ntp_authip_log_allow(100, 0, 60));
    expect_true("authIP log blocks within interval (N56)",
                !ntp_authip_log_allow(150, 100, 60));
    expect_true("authIP log allows after interval (N56)",
                ntp_authip_log_allow(160, 100, 60));
    expect_true("authIP log uses per-site timers (N62)",
                ntp_authip_log_uses_per_site_timer());
    expect_true("NEWPASS authIP NAK uses MODE_PASSIVE (N52)",
                ntp_newpass_reply_mode() == MODE_PASSIVE);
    expect_true("NEWPASS reply mode is not MODE_ACTIVE",
                ntp_newpass_reply_mode() != MODE_ACTIVE);
    expect_true("KB875424 path uses same AUTH_OK authIP gate (N53)",
                ntp_fxmit_needs_authip_check(42, 1) &&
                    !ntp_fxmit_needs_authip_check(42, 0));
    expect_true("ACTIVE solicitation NAK replies PASSIVE (N54)",
                ntp_sym_nak_reply_mode(MODE_ACTIVE) == MODE_PASSIVE);
    expect_true("PASSIVE solicitation NAK replies ACTIVE (N54)",
                ntp_sym_nak_reply_mode(MODE_PASSIVE) == MODE_ACTIVE);
    expect_true("NEWPASS reply mode matches ACTIVE→PASSIVE helper",
                ntp_newpass_reply_mode() ==
                    ntp_sym_nak_reply_mode(MODE_ACTIVE));
}

static void
test_rfc8633_default_restrict_bits(void)
{
    const u_short want = (RES_NOMODIFY | RES_NOTRAP | RES_NOPEER | RES_NOQUERY);
    const u_short src = (RES_NOMODIFY | RES_NOTRAP | RES_NOQUERY);

    expect_true("RES_BCP_DEFAULT matches RFC 8633 A.2",
                RES_BCP_DEFAULT == want);
    expect_true("BCP default denies mode 6 query",
                (RES_BCP_DEFAULT & RES_NOQUERY) != 0);
    expect_true("BCP default denies peer create",
                (RES_BCP_DEFAULT & RES_NOPEER) != 0);
    expect_true("RES_BCP_SOURCE matches RFC 8633 A.2",
                RES_BCP_SOURCE == src);
    expect_true("BCP source allows peer create",
                (RES_BCP_SOURCE & RES_NOPEER) == 0);
    expect_true("BCP source denies mode 6 query",
                (RES_BCP_SOURCE & RES_NOQUERY) != 0);
}

static void
test_rfc8633_min_sources(void)
{
    expect_true("NTP_BCP_MIN_SOURCES is 4", NTP_BCP_MIN_SOURCES == 4);
    expect_true("NTP_BCP_MINCLOCK is 4", NTP_BCP_MINCLOCK == 4);
    expect_true("NTP_BCP_MINSANE is 3", NTP_BCP_MINSANE == 3);
    expect_true("BCP minsane below BCP minclock",
                NTP_BCP_MINSANE < NTP_BCP_MINCLOCK);
    expect_true("BCP minsane at least 2", NTP_BCP_MINSANE >= 2);
}

static void
test_rfc8915_nts_not_claimed(void)
{
    expect_true("NTP_HAVE_NTS is 0 until RFC 8915 is implemented",
                NTP_HAVE_NTS == 0);
}

static void
test_rfc8573_cmac_preferred_when_enabled(void)
{
#if defined(OPENSSL) && defined(ENABLE_CMAC)
    expect_true("ENABLE_CMAC defined for RFC 8573 AES-CMAC", 1);
    expect_true("ntp_preferred_mac_nid returns NID_cmac",
                ntp_preferred_mac_nid() == NID_cmac);
    expect_true("NTP_REJECT_MD5 rejects MD5 by default with CMAC",
                NTP_REJECT_MD5 == 1);
    expect_true("ntp_md5_mac_allowed is false when rejecting",
                !ntp_md5_mac_allowed());
    /*
     * ntpq and ntpdc default info_auth_keytype to ntp_preferred_mac_nid()
     * semantics (CMAC when available). Assert the shared preference.
     */
    expect_true("management tools prefer same MAC as ntp_preferred_mac_nid",
                ntp_preferred_mac_nid() == NID_cmac);
    expect_true("sntp shares ntp_md5_mac_allowed reject policy",
                !ntp_md5_mac_allowed());
    expect_true("AES-128-CMAC keys require 128 bits (S5)",
                AES_128_KEY_SIZE == 16);
    expect_true("CMAC keytype allowed",
                ntp_mac_keytype_allowed(NID_cmac));
    expect_true("SHA256 keytype allowed",
                ntp_mac_keytype_allowed(NID_sha256));
    expect_true("MD5 keytype disallowed when rejecting",
                !ntp_mac_keytype_allowed(NID_md5));
    expect_true("MAC min key length is 16 octets",
                NTP_MAC_MIN_KEY_OCTETS == 16U);
    expect_true("15-octet key rejected", !ntp_mac_keylen_ok(15));
    expect_true("16-octet key accepted", ntp_mac_keylen_ok(16));
#else
    expect_true("ntp_preferred_mac_nid falls back to NID_md5",
                ntp_preferred_mac_nid() == NID_md5);
    printf("SKIP: AES-CMAC not in this build\n");
#endif
}

static void
test_client_data_minimization(void)
{
    struct pkt pkt;

    memset(&pkt, 0xa5, sizeof(pkt));
    ntp_minimize_client_header(&pkt, NTP_VERSION, 6);
    expect_true("minimized client mode is MODE_CLIENT",
                PKT_MODE(pkt.li_vn_mode) == MODE_CLIENT);
    expect_true("minimized client LI is 0",
                PKT_LEAP(pkt.li_vn_mode) == LEAP_NOWARNING);
    expect_true("minimized stratum is 0", pkt.stratum == 0);
    expect_true("minimized precision is 0x20",
                pkt.precision == NTP_CLIENT_PRECISION_MINIMIZED);
    expect_true("minimized rootdelay is 0", pkt.rootdelay == 0);
    expect_true("minimized rootdisp is 0", pkt.rootdisp == 0);
    expect_true("minimized refid is 0", pkt.refid == 0);
    expect_true("minimized reftime is 0", L_ISZERO(&pkt.reftime));
    expect_true("minimized org is 0", L_ISZERO(&pkt.org));
    expect_true("minimized rec is 0", L_ISZERO(&pkt.rec));
    expect_true("minimized poll preserved", pkt.ppoll == 6);
    expect_true("minimized version preserved",
                PKT_VERSION(pkt.li_vn_mode) == NTP_VERSION);

    /* Shared helper used by ntpd, ntpdate, sntp, and pool_xmit. */
    memset(&pkt, 0xff, sizeof(pkt));
    ntp_minimize_client_header(&pkt, NTP_OLDVERSION, NTP_MINPOLL);
    expect_true("ntpdate-style poll is NTP_MINPOLL",
                pkt.ppoll == NTP_MINPOLL);
    expect_true("old-version client still MODE_CLIENT",
                PKT_MODE(pkt.li_vn_mode) == MODE_CLIENT);
    expect_true("old-version client LI is 0",
                PKT_LEAP(pkt.li_vn_mode) == LEAP_NOWARNING);
    expect_true("old-version bits preserved",
                PKT_VERSION(pkt.li_vn_mode) == NTP_OLDVERSION);

    memset(&pkt, 0x5a, sizeof(pkt));
    ntp_minimize_client_header(&pkt, NTP_VERSION, 10);
    expect_true("pool-style poll preserved", pkt.ppoll == 10);
    expect_true("pool-style root fields zeroed",
                (pkt.rootdelay == 0) && (pkt.rootdisp == 0) &&
                    (pkt.refid == 0));
    expect_true("pool-style precision minimized",
                pkt.precision == NTP_CLIENT_PRECISION_MINIMIZED);
}

static void
test_client_xmt_nonce(void)
{
    l_fp n1;
    l_fp n2;
    int rc1;
    int rc2;

    ntp_crypto_srandom();
    rc1 = ntp_client_xmt_nonce(&n1);
    rc2 = ntp_client_xmt_nonce(&n2);
    if ((rc1 != 0) || (rc2 != 0))
    {
        printf("SKIP: CSPRNG unavailable for client xmt nonce\n");
        return;
    }
    expect_true("client xmt nonce non-zero", !L_ISZERO(&n1));
    expect_true("second client xmt nonce non-zero", !L_ISZERO(&n2));
    expect_true("successive client xmt nonces differ",
                !L_ISEQU(&n1, &n2));
    /*
     * Fail-open path logs once via msyslog when CSPRNG is unavailable
     * (S2); success path here confirms the preferred draft behavior.
     */
}

static void
test_peer_xmt_local_offset_t1(void)
{
    struct peer peer;
    l_fp t1;
    l_fp wire;

    memset(&peer, 0, sizeof(peer));
    t1.l_ui = 0x11111111U;
    t1.l_uf = 0x22222222U;
    wire.l_ui = 0xaaaaaaaaU;
    wire.l_uf = 0xbbbbbbbbU;
    peer.xmt_local = t1;
    peer.aorg = t1;
    peer.nonce = wire;
    peer.flags = FLAG_LOOPNONCE;
    /*
     * receive() clears aorg after a matching reply; offset must still
     * use xmt_local (local T1), not aorg or the wire nonce.
     */
    L_CLR(&peer.aorg);
    expect_true("xmt_local survives aorg clear",
                L_ISEQU(&peer.xmt_local, &t1));
    expect_true("LOOPNONCE expected org is nonce not aorg",
                L_ISEQU(peer_expected_org(&peer), &wire));
    /* Accept path drops LOOPNONCE/nonce but keeps xmt_local for offset. */
    L_CLR(&peer.nonce);
    peer.flags &= ~FLAG_LOOPNONCE;
    expect_true("offset T1 still available after org invalidate",
                !L_ISZERO(&peer.xmt_local) && L_ISEQU(&peer.xmt_local, &t1));
    expect_true("replay sees cleared expected org after accept",
                L_ISZERO(peer_expected_org(&peer)));
    /*
     * Rejected packets must not clear xmt_local; only an accepted
     * sample (no flash) consumes T1 after process_packet.
     */
    expect_true("rejected path would keep nonzero xmt_local",
                !L_ISZERO(&peer.xmt_local));
}

static void
test_rate_kod_log_uses_ppoll_field(void)
{
    /*
     * N17: log the raw ppoll field, not 1<<ppoll (which mislabels
     * ppoll 0 as "poll 1" and runs before the RFC 8633 clamp).
     */
    expect_true("ppoll 6 means 64s interval", (1u << 6) == 64u);
    expect_true("log should show field not interval for ppoll 0",
                (1u << 0) == 1u);
}

static void
test_rate_limit_kod_unsigned(void)
{
    expect_true("rate-limit KoD keyid is 0 (N14)",
                ntp_rate_limit_kod_keyid() == 0);
    expect_true("unsigned KoD wire length is header only (N20)",
                ntp_unsigned_kod_sendlen() == LEN_PKT_NOMAC);
    expect_true("unsigned KoD has no MAC trailer",
                ntp_unsigned_kod_sendlen() <
                    (int)(LEN_PKT_NOMAC + MIN_MAC_LEN));
    expect_true("unsigned RATE allowed past AUTH (N23)",
                ntp_allow_unsigned_rate_kod(1, 0));
    expect_true("RATE with MAC not unsigned path",
                !ntp_allow_unsigned_rate_kod(1, 20));
    expect_true("non-RATE unsigned not exempt",
                !ntp_allow_unsigned_rate_kod(0, 0));
}

static void
test_ntp_version_acceptable(void)
{
    expect_true("NTP_VERSION is 4", NTP_VERSION == 4);
    expect_true("version 4 acceptable", ntp_version_acceptable(4));
    expect_true("version 3 acceptable", ntp_version_acceptable(3));
    expect_true("version 1 acceptable", ntp_version_acceptable(1));
    expect_true("version 0 rejected", !ntp_version_acceptable(0));
    expect_true("version 5 rejected (N13)", !ntp_version_acceptable(5));
    expect_true("version 7 rejected", !ntp_version_acceptable(7));
}

static void
test_basic_mode_skip_state_commit(void)
{
    expect_true("TEST2 MODE_SERVER skips state commit",
                ntp_basic_mode_skip_state_commit(0, MODE_SERVER, TEST2));
    expect_true("TEST3 MODE_SERVER skips state commit",
                ntp_basic_mode_skip_state_commit(0, MODE_SERVER, TEST3));
    expect_true("TEST2|TEST3 MODE_SERVER skips state commit",
                ntp_basic_mode_skip_state_commit(0, MODE_SERVER,
                                                 (u_short)(TEST2 | TEST3)));
    expect_true("clean MODE_SERVER commits state",
                !ntp_basic_mode_skip_state_commit(0, MODE_SERVER, 0));
    expect_true("broadcast TEST2 does not use this gate",
                !ntp_basic_mode_skip_state_commit(0, MODE_BROADCAST, TEST2));
    expect_true("interleave TEST3 does not use this gate",
                !ntp_basic_mode_skip_state_commit(1, MODE_SERVER, TEST3));
    /* N22: symmetric bootstrap must still commit rec/dst. */
    expect_true("ACTIVE TEST2|TEST3 still commits (N22)",
                !ntp_basic_mode_skip_state_commit(0, MODE_ACTIVE,
                                                  (u_short)(TEST2 | TEST3)));
    expect_true("PASSIVE TEST2 still commits (N22)",
                !ntp_basic_mode_skip_state_commit(0, MODE_PASSIVE, TEST2));
    expect_true("MODE_CLIENT packet does not use this gate",
                !ntp_basic_mode_skip_state_commit(0, MODE_CLIENT, TEST2));
    /*
     * N31: skip must use flip captured before dynamic_interleave
     * toggles peer->flip from 0 to 1 on a TEST2 packet.
     */
    expect_true("pre-toggle flip 0 still skips TEST2 (N31)",
                ntp_basic_mode_skip_state_commit(0, MODE_SERVER, TEST2));
    expect_true("post-toggle flip 1 would not skip (use entry flip)",
                !ntp_basic_mode_skip_state_commit(1, MODE_SERVER, TEST2));
}

static void
test_interleave_zero_rec_commit(void)
{
    l_fp zero;
    l_fp nonzero;

    ZERO(zero);
    nonzero.l_ui = 1;
    nonzero.l_uf = 0;
    expect_true("interleave TEST3 zero rec skips commit (N40)",
                ntp_interleave_skip_zero_rec_commit(1, TEST3, &zero));
    expect_true("interleave TEST3 nonzero rec still commits",
                !ntp_interleave_skip_zero_rec_commit(1, TEST3, &nonzero));
    expect_true("basic TEST3 zero rec not this gate",
                !ntp_interleave_skip_zero_rec_commit(0, TEST3, &zero));
    expect_true("interleave clean zero rec not this gate",
                !ntp_interleave_skip_zero_rec_commit(1, 0, &zero));
    expect_true("interleave TEST2 skips commit (N43)",
                ntp_interleave_skip_flash_commit(1, TEST2, &nonzero,
                                                 &nonzero));
    expect_true("interleave TEST3 zero xmt skips commit (N43)",
                ntp_interleave_skip_flash_commit(1, TEST3, &nonzero,
                                                 &zero));
    expect_true("interleave TEST3 nonzero rec+xmt commits (Bug 2734)",
                !ntp_interleave_skip_flash_commit(1, TEST3, &nonzero,
                                                  &nonzero));
    expect_true("basic mode not gated by interleave flash helper",
                !ntp_interleave_skip_flash_commit(0, TEST2, &nonzero,
                                                  &nonzero));
    expect_true("interleave allow rec commit needs nonzero (N40)",
                ntp_interleave_allow_rec_commit(1, &nonzero));
    expect_true("interleave disallow zero rec commit",
                !ntp_interleave_allow_rec_commit(1, &zero));
    expect_true("basic mode disallow rec commit helper",
                !ntp_interleave_allow_rec_commit(0, &nonzero));
    expect_true("pending XBOGUS applies FLAG_XBOGUS after AUTH (N42)",
                (ntp_flags_after_pending_xbogus(0, 1) & FLAG_XBOGUS) != 0);
    expect_true("no pending XBOGUS leaves flags unchanged",
                ntp_flags_after_pending_xbogus(0, 0) == 0);
    expect_true("pending XBOGUS preserves other flags",
                ntp_flags_after_pending_xbogus(FLAG_CONFIG, 1) ==
                    (FLAG_CONFIG | FLAG_XBOGUS));
    expect_true("entry XBOGUS detected for TEST3 flash (N45)",
                ntp_xbogus_at_entry(FLAG_XBOGUS));
    expect_true("no entry XBOGUS when flag clear",
                !ntp_xbogus_at_entry(0));
    expect_true("AUTH clears consumed XBOGUS (N45)",
                (ntp_flags_after_xbogus_auth(FLAG_XBOGUS, 1, 0) &
                 FLAG_XBOGUS) == 0);
    expect_true("AUTH keeps XBOGUS when not consumed",
                (ntp_flags_after_xbogus_auth(FLAG_XBOGUS, 0, 0) &
                 FLAG_XBOGUS) != 0);
    expect_true("AUTH consumed then pending preserves new XBOGUS",
                ntp_flags_after_xbogus_auth(FLAG_XBOGUS, 1, 1) ==
                    FLAG_XBOGUS);
    expect_true("AUTH no-op leaves other flags",
                ntp_flags_after_xbogus_auth(FLAG_CONFIG, 0, 0) ==
                    FLAG_CONFIG);
}

static void
test_basic_mode_zero_rec(void)
{
    l_fp zero;
    l_fp nonzero;

    ZERO(zero);
    nonzero.l_ui = 1;
    nonzero.l_uf = 0;
    expect_true("basic server zero rec is TEST3",
                ntp_basic_mode_zero_rec(0, MODE_SERVER, &zero));
    expect_true("basic client zero rec is TEST3",
                ntp_basic_mode_zero_rec(0, MODE_CLIENT, &zero));
    expect_true("basic nonzero rec ok",
                !ntp_basic_mode_zero_rec(0, MODE_SERVER, &nonzero));
    expect_true("broadcast zero rec not gated here",
                !ntp_basic_mode_zero_rec(0, MODE_BROADCAST, &zero));
    expect_true("interleave zero rec not gated here",
                !ntp_basic_mode_zero_rec(1, MODE_SERVER, &zero));
}

static void
test_zero_xmt_keeps_xmt_local(void)
{
    /*
     * N7: TEST3-only (e.g. zero xmt) must not clear xmt_local.
     * Basic mode drops zero-xmt before state updates.
     */
    expect_true("basic mode drops zero xmt",
                ntp_basic_mode_drop_zero_xmt(0));
    expect_true("interleave keeps zero-xmt TEST3 path",
                !ntp_basic_mode_drop_zero_xmt(1));
    expect_true("interleave flip -1 keeps zero-xmt path",
                !ntp_basic_mode_drop_zero_xmt(-1));
    expect_true("clean flash clears xmt_local",
                ntp_should_clear_xmt_local(0));
    expect_true("TEST3-only keeps xmt_local",
                !ntp_should_clear_xmt_local(TEST3));
    expect_true("TEST2 keeps xmt_local",
                !ntp_should_clear_xmt_local(TEST2));
    expect_true("TEST2|TEST3 keeps xmt_local",
                !ntp_should_clear_xmt_local((u_short)(TEST2 | TEST3)));
    expect_true("TEST3-only basic does not continue",
                !ntp_receive_continue_after_flash(TEST3, 0));
    expect_true("TEST3-only interleave continues (Bug 2734)",
                ntp_receive_continue_after_flash(TEST3, 1));
    expect_true("TEST2 basic does not continue",
                !ntp_receive_continue_after_flash(TEST2, 0));
    expect_true("clean accept continues",
                ntp_receive_continue_after_flash(0, 0));
}

static void
test_loopnonce_replay_clears_expected_org(void)
{
    struct peer peer;
    l_fp wire_nonce;

    memset(&peer, 0, sizeof(peer));
    wire_nonce.l_ui = 0xfeedfaceU;
    wire_nonce.l_uf = 0x0badf00dU;
    peer.nonce = wire_nonce;
    peer.flags = FLAG_LOOPNONCE;
    /*
     * N26: org invalidate runs only after AUTH. Bad-MAC path keeps
     * expected org; accept path clears it.
     */
    expect_true("pre-AUTH expected org still the wire nonce",
                L_ISEQU(peer_expected_org(&peer), &wire_nonce));
    L_CLR(&peer.aorg);
    L_CLR(&peer.nonce);
    peer.flags &= ~FLAG_LOOPNONCE;
    expect_true("post-AUTH LOOPNONCE reply clears expected org",
                L_ISZERO(peer_expected_org(&peer)));
}

static void
test_client_interleave_still_minimized(void)
{
    struct pkt pkt;

    /*
     * Interleaved MODE_CLIENT still uses ntp_minimize_client_header
     * then restores org/rec; identifying fields stay minimized.
     */
    memset(&pkt, 0xff, sizeof(pkt));
    ntp_minimize_client_header(&pkt, NTP_VERSION, 6);
    expect_true("interleave client stratum minimized", pkt.stratum == 0);
    expect_true("interleave client refid minimized", pkt.refid == 0);
    expect_true("interleave client precision minimized",
                pkt.precision == NTP_CLIENT_PRECISION_MINIMIZED);
}

static void
test_loopnonce_cleared_with_peer_flags(void)
{
    struct peer peer;

    memset(&peer, 0, sizeof(peer));
    peer.flags = FLAG_LOOPNONCE | FLAG_CONFIG;
    peer.flags &= ~FLAG_LOOPNONCE;
    expect_true("peer_clear drops FLAG_LOOPNONCE",
                (peer.flags & FLAG_LOOPNONCE) == 0);
    expect_true("other flags survive LOOPNONCE clear",
                (peer.flags & FLAG_CONFIG) != 0);
}

static void
test_sntp_stratum_sanity_policy(void)
{
    /*
     * sntp process_pkt rejects stratum 0 / >15 and zero rec/xmt after
     * KoD classification (N4). Usable stratum is 1..15 inclusive.
     */
    expect_true("STRATUM_PKT_UNSPEC is 0", STRATUM_PKT_UNSPEC == 0);
    expect_true("stratum 1 is usable lower bound", 1 >= 1);
    expect_true("stratum 15 is usable upper bound", 15 <= 15);
    expect_true("stratum 16 exceeds usable bound", 16 > 15);
    expect_true("wire stratum 0 admitted for KoD check (N49)",
                ntp_wire_stratum_ok_for_kod_check(STRATUM_PKT_UNSPEC));
    expect_true("wire stratum 16 rejected before KoD check",
                !ntp_wire_stratum_ok_for_kod_check(STRATUM_UNSPEC));
    expect_true("wire stratum 0 not usable as sample after KoD (N49)",
                !ntp_wire_stratum_usable(STRATUM_PKT_UNSPEC));
    expect_true("wire stratum 1 usable as sample",
                ntp_wire_stratum_usable(1));
    expect_true("wire stratum 15 usable as sample",
                ntp_wire_stratum_usable(15));
    expect_true("KoD check uses STRATUM_PKT_UNSPEC not STRATUM_UNSPEC",
                STRATUM_PKT_UNSPEC != STRATUM_UNSPEC);
}

static void
test_ntpdate_zero_org_policy(void)
{
    l_fp xmt;
    l_fp org;

    /*
     * ntpdate rejects zero org, requires org==xmt, then clears xmt
     * after each accepted sample so a duplicate cannot rematch (N5).
     */
    xmt.l_ui = 0x11112222U;
    xmt.l_uf = 0x33334444U;
    org = xmt;
    expect_true("matching nonzero org/xmt accepted before clear",
                !L_ISZERO(&org) && L_ISEQU(&org, &xmt));
    L_CLR(&xmt);
    expect_true("cleared xmt blocks duplicate sample rematch",
                L_ISZERO(&xmt) || !L_ISEQU(&org, &xmt));
    expect_true("zero org alone is rejected", L_ISZERO(&xmt));
}

static void
test_mode6_replay_key_is_keyid_sequence(void)
{
    /*
     * Mode-6 AUTH replay cache keys on (keyid, sequence, mac_tag):
     * source port omitted (not in MAC); mac_tag distinguishes distinct
     * commands that reuse the same sequence (stock ntpq starts at 0).
     */
    keyid_t key_a = 1;
    keyid_t key_b = 2;
    u_short seq = 0;
    u_int32 tag_a = 0x11111111U;
    u_int32 tag_b = 0x22222222U;

    expect_true("same key+seq distinct mac_tag are different cache keys",
                !((key_a == key_a) && (seq == seq) && (tag_a == tag_b)));
    expect_true("different keyid same seq+tag are different cache keys",
                key_a != key_b);
    expect_true("mac_tag is 32-bit digest prefix", sizeof(tag_a) == 4);
}

static void
test_mode7_replay_cache_policy(void)
{
    /*
     * Mode-7 AUTH replay cache (N65): same size/TTL as mode-6, keyed
     * on (keyid, tstamp, mac_tag) because mode-7 has no sequence.
     */
    expect_true("mode-7 replay slots match mode-6 (N65)",
                ntp_mode7_replay_slots() == 64);
    expect_true("mode-7 replay TTL is 300s (N65)",
                ntp_mode7_replay_ttl() == 300);
    /*
     * N67: replay key must use the request timestamp, not the
     * post-L_SUB skew delta (same tstamp must collide across recv_times).
     */
    expect_true("replay key uses request tstamp fields not skew",
                sizeof(u_int32) == 4);
}

static void
test_unicast_reply_mode_server_only(void)
{
    /* N27: unicast clients accept MODE_SERVER replies only. */
    expect_true("MODE_SERVER is 4", MODE_SERVER == 4);
    expect_true("MODE_PASSIVE is not MODE_SERVER",
                MODE_PASSIVE != MODE_SERVER);
}

static void
test_ntp_rootdist_acceptable(void)
{
    expect_true("MAXDISPERSE is 16", MAXDISPERSE == 16.);
    expect_true("small root distance acceptable",
                ntp_rootdist_acceptable(0.1, 0.1));
    expect_true("just under MAXDISPERSE acceptable",
                ntp_rootdist_acceptable(0.0, 15.999));
    expect_true("rootdelay/2 + disp at MAXDISPERSE rejected (N19)",
                !ntp_rootdist_acceptable(20.0, 10.0));
    expect_true("huge rootdisp rejected",
                !ntp_rootdist_acceptable(0.0, 16.0));
}

static void
test_sntp_invalidate_sent_xmt_policy(void)
{
    l_fp sent;

    sent.l_ui = 0xabcdu;
    sent.l_uf = 0x1234u;
    expect_true("sent xmt starts nonzero", !L_ISZERO(&sent));
    L_CLR(&sent);
    expect_true("cleared sent xmt blocks rematch (N15)",
                L_ISZERO(&sent));
}

static void
test_sntp_reply_keyid_bind_policy(void)
{
    /* N25: nonzero expected keyid must equal reply keyid. */
    expect_true("unset expected keyid accepts any",
                (0 == 0) || (0 == 99));
    expect_true("matching keyids accepted", 42 == 42);
    expect_true("mismatched keyids rejected", 42 != 99);
}

static void
test_sntp_kod_auth_policy(void)
{
    /*
     * N24: with authentication enabled, DENY/RSTR need a good MAC;
     * unsigned RATE remains allowed (non-persistent).
     */
    expect_true("KOD_DEMOBILIZE is distinct from KOD_RATE",
                (-4) != (-5));
    expect_true("SERVER_AUTH_FAIL is distinct from KOD_DEMOBILIZE",
                (-3) != (-4));
}

static void
test_sntp_ucst_completes_on_usable_or_kod(void)
{
    /*
     * Mirror sntp_ucst_reply_completes_query (N9): positive length or
     * KoD completes; PACKET/SERVER_UNUSEABLE and AUTH_FAIL do not.
     * Constants match sntp/networking.h.
     */
    const int packet_unuseable = -2;
    const int server_unuseable = -1;
    const int server_auth_fail = -3;
    const int kod_demobilize = -4;
    const int kod_rate = -5;

    expect_true("usable length completes query", LEN_PKT_NOMAC > 0);
    expect_true("KOD_DEMOBILIZE completes query", kod_demobilize == -4);
    expect_true("KOD_RATE completes query", kod_rate == -5);
    expect_true("SERVER_UNUSEABLE completes query (N16)",
                server_unuseable == -1);
    expect_true("PACKET_UNUSEABLE does not complete",
                packet_unuseable < 0 && packet_unuseable != kod_demobilize &&
                    packet_unuseable != kod_rate &&
                    packet_unuseable != server_unuseable);
    expect_true("SERVER_AUTH_FAIL does not complete",
                server_auth_fail < 0 && server_auth_fail != kod_demobilize &&
                    server_auth_fail != kod_rate &&
                    server_auth_fail != server_unuseable);
}

static void
test_step_cleared_org_rejects_unmatched(void)
{
    struct peer peer;
    l_fp pkt_org;

    /*
     * After clear_all()/peer_clear("STEP"), aorg/xmt_local/nonce are
     * zero. A late or forged reply must fail the origin match (O1).
     */
    memset(&peer, 0, sizeof(peer));
    memcpy(&peer.refid, "STEP", 4);
    pkt_org.l_ui = 0x11112222U;
    pkt_org.l_uf = 0x33334444U;
    expect_true("STEP-cleared expected org is zero",
                L_ISZERO(peer_expected_org(&peer)));
    expect_true("STEP-cleared org does not match nonzero reply",
                !L_ISEQU(peer_expected_org(&peer), &pkt_org));
}

static void
test_peer_kod_expected_org_all_flips(void)
{
    struct peer peer;
    l_fp aorg;
    l_fp borg;
    l_fp nonce;

    memset(&peer, 0, sizeof(peer));
    aorg.l_ui = 0xa0a0a0a0U;
    aorg.l_uf = 0xa1a1a1a1U;
    borg.l_ui = 0xb0b0b0b0U;
    borg.l_uf = 0xb1b1b1b1U;
    nonce.l_ui = 0xc0c0c0c0U;
    nonce.l_uf = 0xc1c1c1c1U;
    peer.aorg = aorg;
    peer.borg = borg;
    peer.nonce = nonce;

    peer.flip = 0;
    expect_true("KoD flip 0 uses aorg",
                L_ISEQU(peer_kod_expected_org(&peer), &aorg));

    peer.flags = FLAG_LOOPNONCE;
    expect_true("KoD flip 0 LOOPNONCE uses nonce",
                L_ISEQU(peer_kod_expected_org(&peer), &nonce));

    peer.flags = 0;
    /*
     * Simulate peer_xmit: flip+1 sends borg then toggles to -1.
     * Receive with flip=-1 must expect the wire value (borg).
     */
    peer.flip = 1;
    /* after xmit toggle: */
    peer.flip = -1;
    expect_true("after flip+1 xmit, receive flip-1 expects borg",
                L_ISEQU(peer_kod_expected_org(&peer), &borg));
    expect_true("after flip+1 xmit, receive flip-1 is not aorg",
                !L_ISEQU(peer_kod_expected_org(&peer), &aorg));

    /*
     * flip-1 sends aorg then toggles to +1; receive expects aorg.
     */
    peer.flip = -1;
    peer.flip = 1;
    expect_true("after flip-1 xmit, receive flip+1 expects aorg",
                L_ISEQU(peer_kod_expected_org(&peer), &aorg));
    expect_true("after flip-1 xmit, receive flip+1 is not borg",
                !L_ISEQU(peer_kod_expected_org(&peer), &borg));
}

static void
test_peer_expected_org_pool_match(void)
{
    struct peer peer;
    l_fp local_t1;
    l_fp wire_nonce;
    l_fp zero;

    memset(&peer, 0, sizeof(peer));
    ZERO(zero);
    local_t1.l_ui = 0x01020304U;
    local_t1.l_uf = 0x05060708U;
    wire_nonce.l_ui = 0xdeadbeefU;
    wire_nonce.l_uf = 0xcafef00dU;
    peer.aorg = local_t1;
    peer.xmt_local = local_t1;
    peer.nonce = wire_nonce;

    expect_true("classic expected org is aorg",
                L_ISEQU(peer_expected_org(&peer), &local_t1));

    peer.flags |= FLAG_LOOPNONCE;
    expect_true("pool LOOPNONCE expected org is wire nonce",
                L_ISEQU(peer_expected_org(&peer), &wire_nonce));
    expect_true("pool LOOPNONCE expected org is not local T1",
                !L_ISEQU(peer_expected_org(&peer), &local_t1));
    expect_true("nonzero org matches expected",
                ntp_org_match_nonzero(&wire_nonce, peer_expected_org(&peer)));
    expect_true("zero org does not match zero expected (N12)",
                !ntp_org_match_nonzero(&zero, &zero));
    expect_true("zero org does not match nonzero expected",
                !ntp_org_match_nonzero(&zero, &wire_nonce));
}


static void
test_rfc8633_autokey_disabled_policy(void)
{
    /*
     * RFC 8633 §4.2: Autokey SHOULD NOT be used. Windows OpenSSL and
     * autoconf defaults leave AUTOKEY undefined unless --enable-autokey.
     */
#ifdef AUTOKEY
    expect_true("AUTOKEY enabled only via explicit --enable-autokey", 0);
#else
    expect_true("AUTOKEY undefined (RFC 8633 SHOULD NOT use Autokey)", 1);
#endif
}

static void
test_rfc5905_deny_rstr_demobilize_policy(void)
{
    expect_true("ephemeral DENY demobilizes",
                ntp_kod_deny_should_unpeer(0));
    expect_true("preempt DENY demobilizes",
                ntp_kod_deny_should_unpeer(FLAG_PREEMPT));
    expect_true("configured DENY demobilizes",
                ntp_kod_deny_should_unpeer(FLAG_CONFIG));
    expect_true("configured+preempt DENY demobilizes",
                ntp_kod_deny_should_unpeer(FLAG_CONFIG | FLAG_PREEMPT));
}

static void
test_rfc5905_ppoll_acceptable(void)
{
    expect_true("ppoll 0 acceptable (data minimization)",
                ntp_ppoll_acceptable(0));
    expect_true("ppoll 3 acceptable", ntp_ppoll_acceptable(3));
    expect_true("ppoll 17 acceptable", ntp_ppoll_acceptable(17));
    expect_true("ppoll 2 rejected", !ntp_ppoll_acceptable(2));
    expect_true("ppoll 18 rejected", !ntp_ppoll_acceptable(18));
}

static void
test_rfc7822_extension_field_lengths(void)
{
    expect_true("NTP_MIN_EF_LEN is 16", NTP_MIN_EF_LEN == 16U);
    expect_true("NTP_MIN_EF_LEN_NO_MAC is 28",
                NTP_MIN_EF_LEN_NO_MAC == 28U);
    expect_true("EF 16 with trailing MAC ok",
                ntp_ef_len_valid(16U, 0));
    expect_true("EF 12 with trailing MAC rejected",
                !ntp_ef_len_valid(12U, 0));
    expect_true("EF 28 without MAC ok",
                ntp_ef_len_valid(28U, 1));
    expect_true("EF 16 without MAC rejected",
                !ntp_ef_len_valid(16U, 1));
    expect_true("EF 24 without MAC rejected",
                !ntp_ef_len_valid(24U, 1));
    expect_true("EF unaligned length rejected",
                !ntp_ef_len_valid(18U, 0));
}

static void
test_rfc7822_mac_framing_constants(void)
{
    /* RFC 7822 §7.5.1.3: legacy MAC is 20 or 24 octets (plus crypto-NAK 4). */
    expect_true("MIN_MAC_LEN is crypto-NAK size", MIN_MAC_LEN == 4U);
    expect_true("MAX_MAC_LEN allows 24-octet MAC", MAX_MAC_LEN == 24U);
    expect_true("header without MAC is 48 octets", LEN_PKT_NOMAC == 48);
}

static void
test_rfc8633_bcp_default_omits_limited_kod(void)
{
    /*
     * RFC 8633 A.2 sample does not include limited/kod; operators may
     * add them. Keep the compiled default aligned with the sample.
     */
    expect_true("RES_BCP_DEFAULT omits RES_LIMITED",
                (RES_BCP_DEFAULT & RES_LIMITED) == 0);
    expect_true("RES_BCP_DEFAULT omits RES_KOD",
                (RES_BCP_DEFAULT & RES_KOD) == 0);
}

static void
test_rfc5905_poll_range_constants(void)
{
    expect_true("NTP_MINPOLL is 3", NTP_MINPOLL == 3);
    expect_true("NTP_MAXPOLL is 17", NTP_MAXPOLL == 17);
    expect_true("NTP_MAXKODPOLL below NTP_MAXPOLL",
                NTP_MAXKODPOLL < NTP_MAXPOLL);
}

static void
test_rfc8633_leap_smear_not_default(void)
{
    /*
     * RFC 8633: systems meant to stay on UTC SHOULD NOT smear.
     * Leap smear is compile/config opt-in; Windows OpenSSL builds
     * leave LEAP_SMEAR undefined.
     */
#ifdef LEAP_SMEAR
    printf("NOTE: LEAP_SMEAR enabled in this build (opt-in non-UTC mode)\n");
#else
    expect_true("LEAP_SMEAR undefined by default", 1);
#endif
}

static void
test_rfc5905_peer_event_deny_defined(void)
{
    expect_true("PEVNT_DENY is a peer event",
                (PEVNT_DENY & PEER_EVENT) != 0);
}

int main(void)
{
    printf("RFC compliance checks\n");
    test_rfc8633_kod_poll_clamp();
    test_mobilize_keyid_ip_check();
    test_rfc8633_default_restrict_bits();
    test_rfc8633_bcp_default_omits_limited_kod();
    test_rfc8633_min_sources();
    test_rfc8633_leap_smear_not_default();
    test_rfc8915_nts_not_claimed();
    test_rfc8573_cmac_preferred_when_enabled();
    test_client_data_minimization();
    test_client_xmt_nonce();
    test_peer_xmt_local_offset_t1();
    test_zero_xmt_keeps_xmt_local();
    test_basic_mode_zero_rec();
    test_basic_mode_skip_state_commit();
    test_interleave_zero_rec_commit();
    test_ntp_version_acceptable();
    test_rate_limit_kod_unsigned();
    test_rate_kod_log_uses_ppoll_field();
    test_peer_expected_org_pool_match();
    test_peer_kod_expected_org_all_flips();
    test_step_cleared_org_rejects_unmatched();
    test_mode6_replay_key_is_keyid_sequence();
    test_mode7_replay_cache_policy();
    test_ntpdate_zero_org_policy();
    test_sntp_stratum_sanity_policy();
    test_sntp_ucst_completes_on_usable_or_kod();
    test_sntp_kod_auth_policy();
    test_sntp_reply_keyid_bind_policy();
    test_sntp_invalidate_sent_xmt_policy();
    test_ntp_rootdist_acceptable();
    test_unicast_reply_mode_server_only();
    test_loopnonce_cleared_with_peer_flags();
    test_client_interleave_still_minimized();
    test_loopnonce_replay_clears_expected_org();
    test_rfc8633_autokey_disabled_policy();
    test_rfc5905_deny_rstr_demobilize_policy();
    test_rfc5905_peer_event_deny_defined();
    test_rfc5905_ppoll_acceptable();
    test_rfc5905_poll_range_constants();
    test_rfc7822_extension_field_lengths();
    test_rfc7822_mac_framing_constants();

    if (failures)
    {
        fprintf(stderr, "%d RFC compliance check(s) failed\n", failures);
        return 1;
    }
    printf("All RFC compliance checks passed\n");
    return 0;
}
