/*
 * ti/session.t.h
 */
#ifndef TI_SESSION_T_H_
#define TI_SESSION_T_H_

#include <time.h>
#include <inttypes.h>
#include <ti/raw.t.h>

typedef struct ti_session_s ti_session_t;

enum
{
    TI_SESSION_FLAG_DIRTY       = 1<<0,
    TI_SESSION_FLAG_UNPACKED         = 1<<1,
}

struct ti_session_s
{
    int flags;
    time_t expiration;
    uint32_t refresh_threshold;
    uint32_t refresh_extend_by;
    ti_raw_t *data;     /* mpdata<any> */
    const char *rooms;  /* mpdata<list<int>> or NULL */
    size_t rooms_n;

    const char *enc;    /* encrypted session data or NULL */
    size_t *enc_n;      /* length of enc */
}

static inline ti_session_is_dirty(ti_session_t *session)
{
    return session->flags & TI_SESSION_FLAG_DIRTY;
}

static inline ti_session_is_unpacked(ti_session_t *session)
{
    return session->flags & TI_SESSION_FLAG_UNPACKED;
}

#endif /* TI_SESSION_T_H_ */
