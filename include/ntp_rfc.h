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

#endif /* NTP_RFC_H */
