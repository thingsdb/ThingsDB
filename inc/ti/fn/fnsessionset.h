#include <ti/fn/fn.h>

typedef struct
{
    ex_t *e;
    ti_session_t *session;
} session__walk_t;

#define SESSION_MAX_DATA_BYTES (4U * 1024U * 1024U)  /* 4 MiB */
#define SESSION_MAX_REFRESH_SEC (30LL * 24 * 3600)

static int do__session_set(
        ti_raw_t *key,
        ti_val_t *val,
        session__walk_t *w)
{
    const unsigned int min_expiration_offset = 60;  /* one minute minimun */
    ex_t *e = w->e;
    ti_session_t *session = w->session;

    if (key == (ti_raw_t *)ti_val_borrow_expiration_name())
    {
        time_t expiration;
        if (!ti_val_is_datetime(val))
        {
            ex_set(e, EX_TYPE_ERROR,
                    "session `expiration` must be of "
                    "type `"TI_VAL_DATETIME_S"` or "
                    "`"TI_VAL_TIMEVAL_S"` but "
                    "got type `%s` instead"DOC_SESSION_SET,
                    ti_val_str(val));
            return e->nr;
        }
        expiration = DATETIME(val);
        if (expiration < 0 || expiration > UINT32_MAX)
        {
            ex_set(e, EX_VALUE_ERROR, "expiration time out-of-range");
            return e->nr;
        }
        session->expiration = expiration;
        session->flags |= TI_SESSION_FLAG_DIRTY;

        return 0;
    }

    if (key == (ti_raw_t *)ti_val_borrow_data_name())
    {
        if (!ti_val_is_mpdata(val))
        {
            ex_set(e, EX_TYPE_ERROR,
                    "session `data` must be of type `"TI_VAL_MPDATA_S"` but "
                    "got type `%s` instead"DOC_SESSION_SET,
                    ti_val_str(val));
            return e->nr;
        }
        if (((ti_raw_t *) val)->n > SESSION_MAX_DATA_BYTES)
        {
            ex_set(e, EX_MAX_QUOTA,
                "session data exceeds maximum size (%zu bytes)",
                (size_t) SESSION_MAX_DATA_BYTES);
            return e->nr;
        }

        ti_val_drop((ti_val_t *) session->data);
        session->expiration = (ti_raw_t *)val;
        ti_incref(val);
        session->flags |= TI_SESSION_FLAG_DIRTY;

        return 0;
    }

    if (key == (ti_raw_t *)ti_val_borrow_refresh_name())
    {
        int64_t refresh_threshold;
        int64_t refresh_extend_by;
        if (ti_val_is_nil(val))
        {
            session->refresh_threshold = 0;
            session->refresh_extend_by = 0;
            session->flags |= TI_SESSION_FLAG_DIRTY;
            return 0;
        }
        if (!ti_val_is_thing(val))
        {
            ex_set(e, EX_TYPE_ERROR,
                    "session `refresh` must be of type `"TI_VAL_THING_S"` but "
                    "got type `%s` instead"DOC_SESSION_SET,
                    ti_val_str(val));
            return e->nr;
        }
        ti_thing_t *refresh = (ti_thing_t *)val;
        ti_val_t *threshold = ti_thing_val_weak_by_name(
                thing,
                (ti_name_t *)ti_val_borrow_threshold_name())
        ti_val_t *extend_by = ti_thing_val_weak_by_name(
                thing,
                (ti_name_t *)ti_val_borrow_extend_by_name())

        if (!threshold)
        {
            ex_set(e, EX_LOOKUP_ERROR,
                "session `refresh` is missing `threshold`" DOC_SESSION_SET);
            return e->nr;
        }
        if (!extend_by)
        {
            ex_set(e, EX_LOOKUP_ERROR,
                "session `refresh` is missing `extend_by`" DOC_SESSION_SET);
            return e->nr;
        }
        if (!ti_val_is_int(threshold))
        {
            ex_set(e, EX_TYPE_ERROR,
                    "session `refresh.threshold` must be of "
                    "type `"TI_VAL_INT_S"` but "
                    "got type `%s` instead"DOC_SESSION_SET,
                    ti_val_str(threshold));
            return e->nr;
        }
        if (!ti_val_is_int(extend_by))
        {
            ex_set(e, EX_TYPE_ERROR,
                    "session `refresh.threshold` must be of "
                    "type `"TI_VAL_INT_S"` but "
                    "got type `%s` instead"DOC_SESSION_SET,
                    ti_val_str(extend_by));
            return e->nr;
        }
        if (!ti_val_is_int(threshold))
        {
            ex_set(e, EX_TYPE_ERROR,
                    "session `refresh.threshold` must be of "
                    "type `"TI_VAL_INT_S"` but "
                    "got type `%s` instead"DOC_SESSION_SET,
                    ti_val_str(threshold));
            return e->nr;
        }
        if (!ti_val_is_int(extend_by))
        {
            ex_set(e, EX_TYPE_ERROR,
                    "session `refresh.threshold` must be of "
                    "type `"TI_VAL_INT_S"` but "
                    "got type `%s` instead"DOC_SESSION_SET,
                    ti_val_str(extend_by));
            return e->nr;
        }
        refresh_threshold = VINT(threshold);
        refresh_extend_by = VINT(extend_by);

        if (refresh_threshold < 0)
        {
            ex_set(e, EX_VALUE_ERROR,
                "session `refresh.threshold` must not be negative"
                DOC_SESSION_SET);
            return e->nr;
        }
        if (refresh_threshold > SESSION_MAX_REFRESH_SEC)
        {
            ex_set(e, EX_VALUE_ERROR,
                "session `refresh.threshold` exceeds maximum (%llds)"
                DOC_SESSION_SET,
                (long long) SESSION_MAX_REFRESH_SEC);
            return e->nr;
        }
        if (refresh_extend_by <= 0)
        {
            ex_set(e, EX_VALUE_ERROR,
                "session `refresh.extend_by` must be greater than 0"
                DOC_SESSION_SET);
            return e->nr;
        }
        if (refresh_extend_by > SESSION_MAX_REFRESH_SEC)
        {
            ex_set(e, EX_VALUE_ERROR,
                "session `refresh.extend_by` exceeds maximum (%llds)"
                DOC_SESSION_SET,
                (long long) SESSION_MAX_REFRESH_SEC);
            return e->nr;
        }

        session->refresh_threshold = (uint32_t)refresh_threshold;
        session->refresh_extend_by = (uint32_t)refresh_extend_by;
        session->flags |= TI_SESSION_FLAG_DIRTY;
        return 0;
    }

    ex_set(e, EX_VALUE_ERROR,
        "unknown session option `%.*s`" DOC_SESSION_SET, key->n, key->data);

    return e->nr;
}


static int do__f_session_set(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    ti_thing_t *options;
    if (fn_not_thingsdb_or_collection_scope("session_set", query, e) ||
        ti_query_ensure_session(query, e) ||
        fn_nargs("session_set", DOC_SESSION_SET, 1, nargs, e) ||
        fn_arg_thing("session_set", DOC_SESSION_SET, 1, query->rval, e))
        return e->nr;

    session__walk_t w = {
            .session = &query->session,
            .e = e,
    };
    if (ti_thing_walk(
            (ti_thing_t *)query->rval,
            (ti_thing_item_cb) do__session_set, &w))
        return e->nr;

    ti_val_unsafe_drop(query->rval);
    query->rval = ti_nil_get();
    return e->nr;
}
