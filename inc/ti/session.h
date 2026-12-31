/*
 * ti/session.h
 */
#ifndef TI_SESSION_H_
#define TI_SESSION_H_

#include <ex.h>
#include <time.h>
#include <inttypes.h>
#include <ti/session.t.h>
#include <ti/uuid.t.h>

ti_session_t *ti_session_create(
        uint64_t scope_id,
        ti_raw_t *scope_name,
        uuid_t *scope_uuid);
void ti_session_reset(ti_session_t *session);
void ti_session_destroy(ti_session_t *session);
ti_session_t *ti_session_from_dec(
        uint64_t scope_id,
        ti_raw_t *scope_name,
        uuid_t *scope_uuid,
        const void *dec,
        size_t dec_n,
        ex_t *e);
ti_session_t *ti_session_from_enc(
        uint64_t scope_id,
        ti_raw_t *scope_name,
        uuid_t *scope_uuid,
        uuid_t *user_uuid,
        const void *enc,
        size_t enc_n,
        ex_t *e);
int ti_session_pack(ti_session_t *session);
int ti_session_enc(
        ti_session_t *session,
        unsigned char **out,
        size_t *out_n,
        uuid_t *user_uuid);

static inline void ti_session_drop(ti_session_t *session)
{
    if (session && !--session->ref)
        ti_session_destroy(session);
}

static inline _Bool ti_session_is_dirty(ti_session_t *session)
{
    return session && (session->flags & TI_SESSION_FLAG_DIRTY);
}

static inline _Bool ti_session_on_stream(ti_session_t *session)
{
    return session->flags & TI_SESSION_FLAG_ON_STREAM;
}

#endif /* TI_SESSION_H_ */
