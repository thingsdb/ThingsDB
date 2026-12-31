/*
 * stream.c
 */
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <ti.h>
#include <ti/pipe.h>
#include <ti/req.h>
#include <ti/stream.h>
#include <ti/tcp.h>
#include <ti/watch.h>
#include <ti/write.h>
#include <ti/ws.h>
#include <util/logger.h>

static void stream__write_pkg_cb(ti_write_t *req, ex_enum status);
static void stream__write_mpkg_cb(ti_write_t *req, ex_enum status);
static void stream__write_rpkg_cb(ti_write_t *req, ex_enum status);
static void stream__close(ti_stream_t *stream);
static void stream__close_cb(uv_handle_t *uvstream);

#define STREAM__UNRESOLVED "unresolved";

static size_t stream__client_connections;

static int stream__init_uvstream(ti_stream_t *stream)
{
    stream->with.uvstream = malloc(sizeof(uv_stream_t));
    if (!stream->with.uvstream)
        return -1;
    stream->with.uvstream->data = stream;
    return 0;
}

ti_stream_t *ti_stream_create(ti_stream_enum tp, ti_stream_pkg_cb cb)
{
    ti_stream_t *stream = calloc(1, sizeof(ti_stream_t));
    if (!stream)
        return NULL;

    stream->ref = 1;
    stream->tp = tp;
    stream->pkg_cb = cb;

    switch (tp)
    {
    case TI_STREAM_TCP_OUT_NODE:
    case TI_STREAM_TCP_IN_NODE:
        stream->reqmap = omap_create();
        if (!stream->reqmap)
            break;
        if (stream__init_uvstream(stream) ||
            uv_tcp_init(ti.loop, (uv_tcp_t *)stream->with.uvstream))
            break;
        return stream;

    case TI_STREAM_TCP_IN_CLIENT:
        ++stream__client_connections;
        if (stream__init_uvstream(stream) ||
            uv_tcp_init(ti.loop, (uv_tcp_t *)stream->with.uvstream))
            break;
        return stream;

    case TI_STREAM_PIPE_IN_CLIENT:
        ++stream__client_connections;
        if (stream__init_uvstream(stream) ||
            uv_pipe_init(ti.loop, (uv_pipe_t *)stream->with.uvstream, 0))
            break;
        return stream;
    case TI_STREAM_WS_IN_CLIENT:
        ++stream__client_connections;
        return stream;  /* WebSocket stream is set outside */
    }

    omap_destroy(stream->reqmap, NULL);
    free(stream->with.uvstream);  /* works, but not reached for WebSockets */
    free(stream);
    return NULL;
}

void ti_stream_drop(ti_stream_t *stream)
{
    if (stream && !--stream->ref)
    {
        assert(stream->flags & TI_STREAM_FLAG_CLOSED);
        log_info("closing stream `%s`", ti_stream_name(stream));
        if (stream->tp == TI_STREAM_WS_IN_CLIENT)
        {
            stream__close(stream);
        }
        else
        {
            uv_close((uv_handle_t *)stream->with.uvstream, stream__close_cb);
        }
    }
}

void ti_stream_close(ti_stream_t *stream)
{
    if (!stream || (stream->flags & TI_STREAM_FLAG_CLOSED))
        return;
    stream->flags |= TI_STREAM_FLAG_CLOSED;
    stream->n = 0; /* prevents quick looping allocation function */
    omap_destroy(stream->reqmap, (omap_destroy_cb) &ti_req_cancel);
    stream->reqmap = NULL;
    ti_stream_drop_sessions(stream);
    ti_stream_drop(stream);
}

void ti_stream_stop_listeners(ti_stream_t *stream)
{
    if (!stream || !stream->listeners)
        return;
    vec_destroy(stream->listeners, (vec_destroy_cb) ti_watch_drop);
    stream->listeners = NULL;
}

void ti_stream_set_node(ti_stream_t *stream, ti_node_t *node)
{
    assert(stream->tp == TI_STREAM_TCP_OUT_NODE ||
            stream->tp == TI_STREAM_TCP_IN_NODE);
    assert(node->stream == NULL);
    assert(stream->via.node == NULL);

    /* clear the stream name */
    free(stream->name_);
    stream->name_ = NULL;

    stream->via.node = node;
    node->stream = stream;

    ti_incref(node);
}

void ti_stream_set_user(ti_stream_t *stream, ti_user_t *user)
{
    assert(stream->tp == TI_STREAM_TCP_IN_CLIENT ||
           stream->tp == TI_STREAM_PIPE_IN_CLIENT ||
           stream->tp == TI_STREAM_WS_IN_CLIENT);

    if (stream->via.user)
        ti_user_drop(stream->via.user);

    /* clear the stream name */
    free(stream->name_);
    stream->name_ = NULL;

    stream->via.user = ti_grab(user);
}

void ti_stream_alloc_buf(uv_handle_t *handle, size_t sugsz, uv_buf_t *buf)
{
    ti_stream_t *stream = handle->data;

    if (!stream->n && stream->sz != sugsz)
    {
        free(stream->buf);
        stream->buf = malloc(sugsz);
        if (stream->buf == NULL)
        {
            log_error(EX_MEMORY_S);
            buf->base = NULL;
            buf->len = 0;
            return;
        }
        stream->sz = sugsz;
        stream->n = 0;
    }

    buf->base = stream->buf + stream->n;
    buf->len = stream->sz - stream->n;
}

void ti_stream_on_data(uv_stream_t *uvstream, ssize_t n, const uv_buf_t *UNUSED(buf))
{
    ti_stream_t *stream = uvstream->data;
    ti_pkg_t *pkg;
    size_t offset = 0;
    size_t total_sz;

    if (stream->flags & TI_STREAM_FLAG_CLOSED)
    {
        log_error(
                "received %zd bytes from `%s` but the stream is closed",
                n, ti_stream_name(stream));
        return;
    }

    if (n < 0)
    {
        if (n != UV_EOF)
            log_error("%s", uv_strerror(n));
        ti_stream_close(stream);
        return;
    }

    if (n == 0)
        return;

    stream->n += (size_t) n;

    while (stream->n - offset >= sizeof(ti_pkg_t))
    {
        pkg = (ti_pkg_t *)(stream->buf + offset);
        if (!ti_pkg_check(pkg))
        {
            log_error(
                    "invalid package (type=%u invert=%u size=%u) from `%s`, "
                    "closing connection",
                    pkg->tp, pkg->ntp, pkg->n, ti_stream_name(stream));
            ti_stream_close(stream);
            return;
        }

        total_sz = sizeof(ti_pkg_t) + pkg->n;
        if (stream->n - offset < total_sz)
        {
            size_t needed = offset + total_sz;
            if (stream->sz < needed)
            {
                char *tmp = realloc(stream->buf, needed);
                if (!tmp)
                {
                    log_error(EX_MEMORY_S);
                    ti_stream_close(stream);
                    return;
                }
                stream->buf = tmp;
                stream->sz = needed;
            }
            break;
        }

        stream->pkg_cb(stream, pkg);
        offset += total_sz;

        /* pkg_cb may have closed the stream (e.g. auth failure or disconnect) */
        if (stream->flags & TI_STREAM_FLAG_CLOSED)
            return;
    }

    stream->n -= offset;
    if (offset > 0 && stream->n > 0)
        memmove(stream->buf, stream->buf + offset, stream->n);
}

const char *ti_stream_name(ti_stream_t *stream)
{
    char prefix[30];
    if (!stream)
        return "disconnected";

    if (stream->name_)
        return stream->name_;

    switch (stream->tp)
    {
    case TI_STREAM_TCP_OUT_NODE:
        if (stream->via.node)
            sprintf(prefix, "<node-out:%u> ", stream->via.node->id);
        else
            sprintf(prefix, "<node-out:not authorized> ");
        stream->name_ = ti_tcp_name(prefix, (uv_tcp_t *)stream->with.uvstream);
        return stream->name_ ? stream->name_ : "<node-out> "STREAM__UNRESOLVED;
    case TI_STREAM_TCP_IN_NODE:
        if (stream->via.node)
            sprintf(prefix, "<node-in:%u> ", stream->via.node->id);
        else
            sprintf(prefix, "<node-in:not authorized> ");
        stream->name_ = ti_tcp_name(prefix, (uv_tcp_t *)stream->with.uvstream);
        return stream->name_ ? stream->name_ : "<node-in> "STREAM__UNRESOLVED;
    case TI_STREAM_TCP_IN_CLIENT:
        if (stream->via.user)
            sprintf(prefix, "<client:%"PRIu64"> ", stream->via.user->id);
        else
            sprintf(prefix, "<client:not authorized> ");
        stream->name_ = ti_tcp_name(prefix, (uv_tcp_t *)stream->with.uvstream);
        return stream->name_ ? stream->name_ : "<client> "STREAM__UNRESOLVED;
    case TI_STREAM_PIPE_IN_CLIENT:
        if (stream->via.user)
            sprintf(prefix, "<client:%"PRIu64"> ", stream->via.user->id);
        else
            sprintf(prefix, "<client:not authorized> ");
        stream->name_ = ti_pipe_name(prefix, (uv_pipe_t *)stream->with.uvstream);
        return stream->name_ ? stream->name_ : "<client> "STREAM__UNRESOLVED;
    case TI_STREAM_WS_IN_CLIENT:
        if (stream->via.user)
            sprintf(prefix, "<ws:%"PRIu64"> ", stream->via.user->id);
        else
            sprintf(prefix, "<ws:not authorized> ");
        stream->name_ = ti_ws_name(prefix, (ti_ws_t *)stream->with.ws);
        return stream->name_ ? stream->name_ : "<ws> "STREAM__UNRESOLVED;
    }

    assert(0);
    return STREAM__UNRESOLVED;
}

void ti_stream_on_response(ti_stream_t *stream, ti_pkg_t *pkg)
{
    ti_req_t *req = omap_rm(stream->reqmap, pkg->id);
    if (!req)
    {
        log_warning(
                "received a response from `%s` on package id %u "
                "but no corresponding request is found "
                "(most likely the request has timed out)",
                ti_stream_name(stream), pkg->id);
        return;
    }
    req->pkg_res = pkg;
    ti_req_result(req);
}

int ti_stream_write_pkg(ti_stream_t *stream, ti_pkg_t *pkg)
{
    return ti_write(stream, pkg, NULL, stream__write_pkg_cb);
}

int ti_stream_write_mpkg(ti_stream_t *stream, ti_mpkg_t *mpkg)
{
    return ti_write(stream, ti_mpkg_pkg(mpkg), mpkg, stream__write_mpkg_cb);
}

/* increases with a new reference as long as required */
int ti_stream_write_rpkg(ti_stream_t *stream, ti_rpkg_t *rpkg)
{
    ti_incref(rpkg);

    if (ti_write(stream, rpkg->pkg, rpkg, stream__write_rpkg_cb) == 0)
        return 0;

    ti_decref(rpkg);  /* roll-back the reference count */
    return -1;
}

size_t ti_stream_client_connections(void)
{
    return stream__client_connections;
}

int ti_stream_write_session(ti_stream_t *stream, ti_session_t *session)
{
    unsigned char *enc;
    size_t enc_n;
    msgpack_packer pk;
    msgpack_sbuffer buffer;
    ti_pkg_t *pkg;
    uuid_t *user_uuid = &stream->via.user->uuid;
    ti_raw_t *scope = session->scope_name;

    if (ti_session_enc(session, &enc, &enc_n, user_uuid))
        return -1;

    if (mp_sbuffer_alloc_init(&buffer, enc_n+scope->n+16, sizeof(ti_pkg_t)))
    {
        free(enc);
        return -1;
    }

    msgpack_packer_init(&pk, &buffer, msgpack_sbuffer_write);

    (void) msgpack_pack_array(&pk, 2);
    (void) mp_pack_strn(&pk, scope->data, scope->n);
    (void) mp_pack_bin(&pk, enc, enc_n);
    free(enc);

    pkg = (ti_pkg_t *)buffer.data;
    pkg_init(pkg, TI_PROTO_EV_ID, TI_PROTO_CLIENT_SESSION, buffer.size);

    if (ti_stream_write_pkg(stream, pkg))
    {
        free(pkg);
        return -1;
    }
    session->flags &= ~TI_SESSION_FLAG_DIRTY;
    return 0;
}

void ti_stream_auto_refresh_sessions(ti_stream_t *stream)
{
    if (!stream->sessions)
        return;
    time_t now = util_now_tsec();
    for (vec_each(stream->sessions, ti_session_t, session))
    {
        if (session->refresh_extend_by &&
            session->expiration > now &&
            session->expiration - session->refresh_threshold < now)
        {
            session->expiration = now + session->refresh_extend_by;
            if (ti_stream_write_session(stream, session))
                log_error(
                    "failed to write session to stream (%s)",
                    ti_stream_name(stream));
        }
    }
}

int ti_stream_check_room(
        ti_stream_t *stream,
        uint64_t scope_id,
        uint64_t room_id)
{
    if (!stream->sessions)
        return -1;
    for (vec_each(stream->sessions, ti_session_t, session))
    {
        if (session->scope_id == scope_id &&
            session->rooms &&
            session->rooms_n)
        {
            mp_unp_t up;
            mp_obj_t obj, mp_id;
            mp_unp_init(&up, session->rooms, session->rooms_n);
            if (mp_next(&up, &obj) == MP_ARR)
            {
                for (size_t i = obj.via.sz; i; i--)
                {
                    if (mp_next(&up, &mp_id) != MP_U64)
                        break;
                    if (mp_id.via.u64 == room_id)
                        return 0;
                }
            }
        }
    }
    return -1;
}

ti_session_t *ti_stream_get_session(ti_stream_t *stream, uint64_t scope_id)
{
    if (!stream->sessions)
        return NULL;

    for (vec_each(stream->sessions, ti_session_t, session))
    {
        if (session->scope_id == scope_id)
        {
            ti_incref(session);
            return session;
        }
    }
    return NULL;
}

void ti_stream_del_session(ti_stream_t *stream, uint64_t scope_id)
{
    if (!stream->sessions)
        return;
    size_t idx = 0;
    for (vec_each(stream->sessions, ti_session_t, session), idx++)
    {
        if (session->scope_id == scope_id)
        {
            ti_session_drop(vec_swap_remove(stream->sessions, idx));
            return;
        }
    }
}

/* steals a reference if set */
int ti_stream_set_session(ti_stream_t *stream, ti_session_t *session)
{
    if (!stream->sessions)
    {
        if (vec_push_create(&stream->sessions, session))
            return -1;
        goto done;
    }

    for (vec_each_addr(stream->sessions, ti_session_t, session_addr))
    {
        if ((*session_addr)->scope_id == session->scope_id)
        {
            ti_session_drop(*session_addr);
            *session_addr = session;
            goto done;
        }
    }

    if (vec_push(&stream->sessions, session))
        return -1;
done:
    session->flags |= TI_SESSION_FLAG_ON_STREAM;
    return 0;
}

static void stream__write_pkg_cb(ti_write_t *req, ex_enum status)
{
    (void)(status);     /* errors are logged by ti__write_cb() */
    free(req->pkg);
    ti_write_destroy(req);
}

static void stream__write_mpkg_cb(ti_write_t *req, ex_enum status)
{
    (void)(status);     /* errors are logged by ti__write_cb() */
    free(req->data);
    ti_write_destroy(req);
}

static void stream__write_rpkg_cb(ti_write_t *req, ex_enum status)
{
    (void)(status);     /* errors are logged by ti__write_cb() */
    ti_rpkg_drop(req->data);
    ti_write_destroy(req);
}

static void stream__close(ti_stream_t *stream)
{
    assert(stream);
    assert(stream->flags & TI_STREAM_FLAG_CLOSED);
    assert(stream->reqmap == NULL);

    stream->with.uvstream = NULL;  /* doesn't matter which we set to NULL,
                                    * WebSockets or UV stream */
    switch ((ti_stream_enum) stream->tp)
    {
    case TI_STREAM_TCP_OUT_NODE:
    case TI_STREAM_TCP_IN_NODE:
        if (!stream->via.node)
            break;

        assert(stream->via.node->stream == stream);

        stream->via.node->status = TI_NODE_STAT_OFFLINE;
        stream->via.node->stream = NULL;

        ti_node_drop(stream->via.node);

        break;
    case TI_STREAM_TCP_IN_CLIENT:
    case TI_STREAM_PIPE_IN_CLIENT:
    case TI_STREAM_WS_IN_CLIENT:
        --stream__client_connections;
        ti_user_drop(stream->via.user);
        break;
    }
    ti_stream_stop_listeners(stream);
    free(stream->buf);
    free(stream->name_);
    free(stream);
}

static void stream__close_cb(uv_handle_t *uvstream)
{
    stream__close((ti_stream_t *)uvstream->data);
    free(uvstream);
}
