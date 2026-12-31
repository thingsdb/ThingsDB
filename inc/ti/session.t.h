/*
 * ti/session.t.h
 */
#ifndef TI_SESSION_T_H_
#define TI_SESSION_T_H_

#include <time.h>
#include <inttypes.h>
#include <ti/raw.t.h>
#include <ti/uuid.t.h>

typedef struct ti_session_s ti_session_t;

enum
{
    TI_SESSION_FLAG_DIRTY           = 1<<0,
    TI_SESSION_FLAG_ON_STREAM       = 1<<1,
};

struct ti_session_s
{
    uint32_t ref;
    int flags;
    uint64_t scope_id;
    uuid_t scope_uuid;
    ti_raw_t *scope_name;           /* NULL for */

    time_t expiration;
    uint32_t refresh_threshold;
    uint32_t refresh_extend_by;     /* when 0, no auto-refresh */
    ti_raw_t *data;                 /* mpdata<any> */

    unsigned char *rooms;           /* mpdata<list<int>> or NULL */
    size_t rooms_n;                 /* length of mpdata, not number of rooms */

    unsigned char *dec;             /* cached payload */
    size_t dec_n;                   /* length of enc */
};

#endif /* TI_SESSION_T_H_ */
