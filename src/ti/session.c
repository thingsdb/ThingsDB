/*
 * ti/scope.c
 */
#include <assert.h>
#include <ti/session.h>
#include <ti/val.h>
#include <ti/val.inline.h>
#include <util/cryptx.h>


#define TI_SESSION_REFRESH_THRESHOLD 900
#define TI_SESSION_REFRESH_EXTEND_BY 3600

static inline void session__set_defaults(ti_session_t *session)
{
    session->data = (ti_raw_t *)ti_val_mpdata_nil();
    session->expiration = util_now_tsec() + TI_SESSION_REFRESH_EXTEND_BY;
    session->refresh_threshold = TI_SESSION_REFRESH_THRESHOLD;
    session->refresh_extend_by = TI_SESSION_REFRESH_EXTEND_BY;
    session->rooms = NULL;
    session->rooms_n = 0;
}

ti_session_t *ti_session_create(
        uint64_t scope_id,
        ti_raw_t *scope_name,
        uuid_t *scope_uuid)
{
    ti_session_t *session = malloc(sizeof(ti_session_t));
    if (!session)
        return NULL;
    session->ref = 1;
    session->flags = TI_SESSION_FLAG_DIRTY;
    session->scope_id = scope_id;
    session->dec = NULL;
    session->dec_n = 0;
    session->scope_name = scope_name;
    memcpy(session->scope_uuid, *scope_uuid, sizeof(uuid_t));
    session__set_defaults(session);
    ti_incref(scope_name);
    return session;
}

void ti_session_reset(ti_session_t *session)
{
    ti_val_drop((ti_val_t *) session->data);
    free(session->dec);
    free(session->rooms);

    session__set_defaults(session);
    session->flags |= TI_SESSION_FLAG_DIRTY;
    session->dec = 0;
    session->dec_n = 0;
}

void ti_session_destroy(ti_session_t *session)
{
    ti_val_unsafe_drop((ti_val_t *) session->data);
    ti_val_unsafe_drop((ti_val_t *) session->scope_name);
    free(session->rooms);
    free(session->dec);
    free(session);
}

ti_session_t *ti_session_from_dec(
        uint64_t scope_id,
        ti_raw_t *scope_name,
        uuid_t *scope_uuid,
        const void *dec,
        size_t dec_n,
        ex_t *e)
{
    mp_unp_t up;
    mp_obj_t mp_obj, mp_expire, mp_threshold, mp_extend_by, mp_rooms;
    mp_unp_init(&up, dec, dec_n);
    if (mp_next(&up, &mp_obj) != MP_ARR || mp_obj.via.sz != 5 ||
        mp_next(&up, &mp_expire) != MP_U64)
    {
        ex_set(e, EX_BAD_DATA, "invalid session data");
        return NULL;
    }

    time_t now = util_now_tsec();
    if (mp_expire.via.i64 < now)
    {
        ex_set(e, EX_BAD_DATA, "session is expired");
        return NULL;
    }

    mp_obj_t mp_data;
    if (mp_next(&up, &mp_threshold) != MP_U64 ||
        mp_next(&up, &mp_extend_by) != MP_U64 ||
        mp_next(&up, &mp_data) != MP_BIN ||
        mp_next(&up, &mp_rooms) != MP_BIN)
    {
        ex_set(e, EX_BAD_DATA, "invalid session data");
        return NULL;
    }
    ti_raw_t *data = ti_mp_create(mp_data.via.bin.data, mp_data.via.bin.n);
    if (!data)
    {
        ex_set_mem(e);
        return NULL;
    }

    unsigned char *rooms = NULL;
    if (mp_rooms.via.bin.n)
    {
        rooms = malloc(mp_rooms.via.bin.n);
        if (!rooms)
        {
            ex_set_mem(e);
            goto fail0;
        }
        memcpy(rooms, mp_rooms.via.bin.data, mp_rooms.via.bin.n);
    }

    ti_session_t *session = malloc(sizeof(ti_session_t));
    if (!session)
    {
        ex_set_mem(e);
        goto fail0;
    }

    session->ref = 1;
    session->flags = 0;
    session->scope_id = scope_id;
    session->data = data;
    session->expiration = mp_expire.via.i64;
    session->refresh_threshold = mp_threshold.via.u64;
    session->refresh_extend_by = mp_extend_by.via.u64;
    session->rooms = rooms;
    session->rooms_n = mp_rooms.via.bin.n;
    session->scope_name = scope_name;
    memcpy(session->scope_uuid, *scope_uuid, sizeof(uuid_t));
    ti_incref(scope_name);
    /* this function should not take ownership of dec; dec might be from
     * package data and not allocated; */
    session->dec = NULL;
    session->dec_n = 0;

    return session;

fail0:
    ti_val_unassign_drop((ti_val_t *) data);
    return NULL;
}

ti_session_t *ti_session_from_enc(
        uint64_t scope_id,
        ti_raw_t *scope_name,
        uuid_t *scope_uuid,
        uuid_t *user_uuid,
        const void *enc,
        size_t enc_n,
        ex_t *e)
{
    unsigned char *dec;
    size_t dec_n;
    uuid_t key[2];
    memcpy(key[0], *scope_uuid, sizeof(uuid_t));
    memcpy(key[1], *user_uuid, sizeof(uuid_t));
    ti_session_t *session;

    int rc = cryptx_decrypt(
            enc, enc_n,
            (const unsigned char *)key, sizeof(key),
            &dec, &dec_n);
    if (rc != 0)
    {
        if (rc == CRYPTX_ERROR_MEM)
        {
            ex_set_mem(e);
            return NULL;
        }
        ex_set(e, EX_BAD_DATA, "decryption failed: invalid data or key");
        return NULL;
    }

    session = \
        ti_session_from_dec(scope_id, scope_name, scope_uuid, dec, dec_n, e);
    if (!session)
    {
        free(dec);
        return NULL;  /* error is set */
    }

    session->dec = dec;
    session->dec_n = dec_n;
    return session;
}

int ti_session_pack(ti_session_t *session)
{
    msgpack_sbuffer buffer;
    msgpack_packer pk;
    size_t n = session->data->n + 200 + session->rooms_n;

    if (mp_sbuffer_alloc_init(&buffer, n, 0))
        return -1;

    msgpack_packer_init(&pk, &buffer, msgpack_sbuffer_write);
    msgpack_pack_array(&pk, 5);
    msgpack_pack_uint64(&pk, session->expiration);
    msgpack_pack_uint32(&pk, session->refresh_threshold);
    msgpack_pack_uint32(&pk, session->refresh_extend_by);
    mp_pack_bin(&pk, session->data->data, session->data->n);
    if (session->rooms_n)
        mp_pack_bin(&pk, session->rooms, session->rooms_n);
    else
        mp_pack_bin(&pk, "", session->rooms_n);

    free(session->dec);
    session->dec = (unsigned char *)buffer.data;
    session->dec_n = buffer.size;
    return 0;
}

int ti_session_enc(
        ti_session_t *session,
        unsigned char **out,
        size_t *out_n,
        uuid_t *user_uuid)
{
    uuid_t key[2];
    memcpy(key[0], session->scope_uuid, sizeof(uuid_t));
    memcpy(key[1], *user_uuid, sizeof(uuid_t));

    return -(
        ti_session_pack(session) ||
        cryptx_encrypt(
            session->dec, session->dec_n,
            (const unsigned char *)key, sizeof(key),
            out, out_n)
    );
}
