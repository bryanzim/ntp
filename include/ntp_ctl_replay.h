/*
 * ntp_ctl_replay.h - mode-6/7 authenticated request replay cache (N65)
 */
#ifndef NTP_CTL_REPLAY_H
#define NTP_CTL_REPLAY_H

#include "ntp.h"

/*
 * Returns 1 if this request is a replay of a prior authenticated
 * request still within TTL; otherwise records it and returns 0.
 */
int ctl_replay_seen_mode6(keyid_t keyid, u_short sequence,
                          const void* digest, size_t digest_len);
int ctl_replay_seen_mode7(keyid_t keyid, u_int32 tstamp_ui,
                          u_int32 tstamp_uf, const void* digest,
                          size_t digest_len);

#endif /* NTP_CTL_REPLAY_H */
