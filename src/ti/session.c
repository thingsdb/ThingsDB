/*
 * ti/scope.c
 */
#include <assert.h>
#include <ti/session.h>
#include <util/cryptx.h>

void ti_session_init(ti_session_t *session)
{
    ti_val_drop((ti_val_t *) session->data);
    session->data = ti_val_mpdata_nil();
    session->expiration = util_now_usec() + 3600;
    session->refresh_threshold = 900;
    session->refresh_extend_by = 3600;
    free(session->rooms);
    session->rooms = NULL;
    session->rooms_n = 0;
    session->flags = TI_SESSION_FLAG_DIRTY | TI_SESSION_FLAG_UNPACKED;
}

int ti_session_pack(
        ti_session_t *session,
        uuid_t *scope_uuid,
        uuid_t *user_uuid,
        ex_t *e)
{
    int rc;
    unsigned char *enc;
    size_t enc_n;
    msgpack_sbuffer buffer;
    msgpack_packer pk;
    uuid_t key[2];
    memcpy(key[0], *scope_uuid, sizeof(uuid_t));
    memcpy(key[1], *user_uuid, sizeof(uuid_t));
    size_t n = session->data->n + 200 + session->rooms_n;

    if (mp_sbuffer_alloc_init(&buffer, n, 0))
    {
        ex_set_mem(e);
        return e->nr;
    }
    msgpack_packer_init(&pk, &buffer, msgpack_sbuffer_write);
    msgpack_pack_array(&pk, 5);
    msgpack_pack_int64(&pk, session->expiration);
    msgpack_pack_uint32(&pk, session->refresh_threshold);
    msgpack_pack_uint32(&pk, session->refresh_extend_by);
    msgpack_pack_bin(&pk, session->data->data, session->data->n);
    if (session->rooms_n)
        msgpack_pack_bin(&pk, session->rooms, session->rooms_n);
    else
        msgpack_pack_bin(&pk, "", session->rooms_n);

    rc = cryptx_encrypt(
            buffer.data, buffer.size,
            key, sizeof(key),
            &enc, &enc_n);

    msgpack_sbuffer_destroy(&buffer);
    if (rc)
    {
        ex_set_mem(e);
        return e->nr;
    }
    free(session->enc);
    session->enc = enc;
    session->enc_n = enc;
    session->flags &= ~TI_SESSION_FLAG_DIRTY;
    return 0;
}
