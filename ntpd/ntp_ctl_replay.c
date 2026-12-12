/*
 * ntp_ctl_replay.c - mode-6/7 AUTH replay cache (N65)
 *
 * Mode-6 keys on (keyid, sequence, mac_tag).
 * Mode-7 keys on (keyid, wire tstamp, mac_tag) — no sequence field.
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "ntp_ctl_replay.h"
#include "ntp_rfc.h"
#include "ntpd.h"

#include <string.h>

typedef struct
{
    u_char mode;     /* MODE_CONTROL or MODE_PRIVATE */
    keyid_t keyid;
    u_short sequence; /* mode 6; 0 for mode 7 */
    u_int32 tstamp_ui;
    u_int32 tstamp_uf;
    u_int32 mac_tag;
    u_long expire;
} ctl_replay_slot_t;

static ctl_replay_slot_t ctl_replay_tab[PRIV_AUTH_REPLAY_SLOTS];

static u_int32
ctl_replay_mac_tag(
    const void* digest,
    size_t digest_len)
{
    u_int32 tag = 0;

    if (digest != NULL && digest_len >= sizeof(tag))
    {
        memcpy(&tag, digest, sizeof(tag));
    }
    return tag;
}

static unsigned
ctl_replay_slots(void)
{
    return (unsigned)ntp_mode7_replay_slots();
}

int ctl_replay_seen_mode6(
    keyid_t keyid,
    u_short sequence,
    const void* digest,
    size_t digest_len)
{
    u_int32 tag;
    unsigned i;
    unsigned nslots;
    ctl_replay_slot_t* s;

    tag = ctl_replay_mac_tag(digest, digest_len);
    nslots = ctl_replay_slots();
    if (0 == nslots)
    {
        return 0;
    }
    i = (unsigned)((keyid ^ sequence ^ tag) % nslots);
    s = &ctl_replay_tab[i];

    if (s->mode == MODE_CONTROL && s->keyid == keyid &&
        s->sequence == sequence && s->mac_tag == tag &&
        current_time < s->expire)
    {
        return 1;
    }

    s->mode = MODE_CONTROL;
    s->keyid = keyid;
    s->sequence = sequence;
    s->tstamp_ui = 0;
    s->tstamp_uf = 0;
    s->mac_tag = tag;
    s->expire = current_time + (u_long)ntp_mode7_replay_ttl();
    return 0;
}

int ctl_replay_seen_mode7(
    keyid_t keyid,
    u_int32 tstamp_ui,
    u_int32 tstamp_uf,
    const void* digest,
    size_t digest_len)
{
    u_int32 tag;
    unsigned i;
    unsigned nslots;
    ctl_replay_slot_t* s;

    tag = ctl_replay_mac_tag(digest, digest_len);
    nslots = ctl_replay_slots();
    if (0 == nslots)
    {
        return 0;
    }
    i = (unsigned)((keyid ^ tstamp_ui ^ tstamp_uf ^ tag) % nslots);
    s = &ctl_replay_tab[i];

    if (s->mode == MODE_PRIVATE && s->keyid == keyid &&
        s->tstamp_ui == tstamp_ui && s->tstamp_uf == tstamp_uf &&
        s->mac_tag == tag && current_time < s->expire)
    {
        return 1;
    }

    s->mode = MODE_PRIVATE;
    s->keyid = keyid;
    s->sequence = 0;
    s->tstamp_ui = tstamp_ui;
    s->tstamp_uf = tstamp_uf;
    s->mac_tag = tag;
    s->expire = current_time + (u_long)ntp_mode7_replay_ttl();
    return 0;
}
