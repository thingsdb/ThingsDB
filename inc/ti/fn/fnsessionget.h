#include <ti/fn/fn.h>


static ti_varr_t *session__unpack_rooms(
        ti_session_t *session,
        imap_t *roomsmap,
        ex_t *e)
{
    ti_varr_t *rooms;
    if (session->rooms)
    {
        mp_unp_t up;
        mp_obj_t mp_obj, mp_id;
        mp_unp_init(&up, session->rooms, session->rooms_n);
        if (mp_next(&up, &mp_obj) != MP_ARR)
        {
            ex_set(e, EX_BAD_DATA, "session data corrupt");
            return NULL;
        }

        rooms = ti_varr_create(mp_obj.via.sz);
        if (!rooms)
        {
            ex_set_mem(e);
            return NULL;
        }
        rooms->flags |= TI_VFLAG_MHR;

        for (size_t i = mp_obj.via.sz; i; i--)
        {
            if (mp_next(&up, &mp_id) == MP_U64)
            {
                ti_val_t *room = imap_get(roomsmap, mp_id.via.u64);
                if (room)
                {
                    ti_incref(room);
                    VEC_push(rooms->vec, room);
                }
            }
        }
    }
    else
    {
        rooms = ti_varr_create(0);
        if (!rooms)
            ex_set_mem(e);
    }
    return rooms;
}

static int do__f_session_get(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    ti_tz_t *tz = fn_default_tz(query);
    ti_session_t *session;
    ti_thing_t *sess;
    ti_datetime_t *expiration;
    ti_thing_t *refresh = NULL;
    ti_varr_t *rooms = NULL;

    if (fn_not_thingsdb_or_collection_scope("session_get", query, e) ||
        ti_query_check_session(query, e) ||
        fn_nargs("session_get", DOC_SESSION_GET, 0, nargs, e))
        return e->nr;

    session = query->session;
    if (query->collection)
    {
        rooms = session__unpack_rooms(session, query->collection->rooms, e);
        if (!rooms)
            return e->nr;
    }

    if (session->refresh_extend_by)
    {
        ti_vint_t *threshold;
        ti_vint_t *extend_by;

        refresh = ti_thing_o_create(0, 2, query->collection);
        if (!refresh)
            goto fail0;

        threshold = ti_vint_create((int64_t) session->refresh_threshold);
        extend_by = ti_vint_create((int64_t) session->refresh_extend_by);
        if (!threshold || !extend_by)
        {
            ti_val_drop((ti_val_t *) threshold);
            ti_val_drop((ti_val_t *) extend_by);
            goto fail1;
        }

        (void)ti_thing_p_prop_add(
                refresh,
                (ti_name_t *)ti_val_threshold_name(),
                (ti_val_t *)threshold);
        (void)ti_thing_p_prop_add(
                refresh,
                (ti_name_t *)ti_val_extend_by_name(),
                (ti_val_t *)extend_by);
    }


    sess = ti_thing_o_create(0, 3 + !!rooms, query->collection);
    if (!sess)
        goto fail1;

    expiration = ti_datetime_from_i64(session->expiration, 0, tz);
    if (!expiration)
        goto fail2;

    ti_incref(session->data);

    (void)ti_thing_p_prop_add(
        sess,
        (ti_name_t *)ti_val_expiration_name(),
        (ti_val_t *)expiration);
    (void)ti_thing_p_prop_add(
        sess,
        (ti_name_t *)ti_val_data_name(),
        (ti_val_t *)session->data);
    (void)ti_thing_p_prop_add(
        sess,
        (ti_name_t *)ti_val_refresh_name(),
        (refresh ? (ti_val_t *)refresh : (ti_val_t *)ti_nil_get()));

    if (rooms)
        (void)ti_thing_p_prop_add(
            sess,
            (ti_name_t *)ti_val_rooms_name(),
            (ti_val_t *)rooms);

    query->rval = (ti_val_t *)sess;
    return e->nr;

fail2:
    ti_val_unsafe_drop((ti_val_t *)sess);
    ex_set_mem(e);
fail1:
    ti_val_drop((ti_val_t *)refresh);
    ex_set_mem(e);
fail0:
    ti_val_drop((ti_val_t *)rooms);  /* the only one with possible other e */
    return e->nr;
}
