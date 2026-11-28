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

/* Required by libntp msyslog */
const char* progname = "test-rfc-compliance";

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
}

static void
test_rfc8633_default_restrict_bits(void)
{
    const u_short want = (RES_NOMODIFY | RES_NOTRAP | RES_NOPEER | RES_NOQUERY);

    expect_true("RES_BCP_DEFAULT matches RFC 8633 A.1",
                RES_BCP_DEFAULT == want);
    expect_true("BCP default denies mode 6 query",
                (RES_BCP_DEFAULT & RES_NOQUERY) != 0);
    expect_true("BCP default denies peer create",
                (RES_BCP_DEFAULT & RES_NOPEER) != 0);
}

static void
test_rfc8633_min_sources(void)
{
    expect_true("NTP_BCP_MIN_SOURCES is 4", NTP_BCP_MIN_SOURCES == 4);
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
#else
    expect_true("ntp_preferred_mac_nid falls back to NID_md5",
                ntp_preferred_mac_nid() == NID_md5);
    printf("SKIP: AES-CMAC not in this build\n");
#endif
}

static void
test_rfc8633_autokey_disabled_policy(void)
{
#ifdef AUTOKEY
    /*
     * Autokey may still exist on some Unix configure builds; Windows
     * OpenSSL builds should leave AUTOKEY undefined (RFC 8633 §4.2).
     */
    printf("NOTE: AUTOKEY is defined in this build (RFC 8633 advises against use)\n");
#else
    expect_true("AUTOKEY undefined (RFC 8633 SHOULD NOT use Autokey)", 1);
#endif
}

int main(void)
{
    printf("RFC compliance checks\n");
    test_rfc8633_kod_poll_clamp();
    test_rfc8633_default_restrict_bits();
    test_rfc8633_min_sources();
    test_rfc8915_nts_not_claimed();
    test_rfc8573_cmac_preferred_when_enabled();
    test_rfc8633_autokey_disabled_policy();

    if (failures)
    {
        fprintf(stderr, "%d RFC compliance check(s) failed\n", failures);
        return 1;
    }
    printf("All RFC compliance checks passed\n");
    return 0;
}
