#include <ti/fn/fn.h>

static int do__f_session_pack(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    if (fn_not_thingsdb_or_collection_scope("session_pack", query, e) ||
        ti_query_ensure_session(query, e) ||
        fn_nargs("session_pack", DOC_SESSION_PACK, 1, nargs, e) ||
        fn_pack(query, nd, e))
        return e->nr;

    ti_session_t *session = query->session;
    ti_raw_t *raw = (ti_raw_t *)query->rval;
    if (raw->n > SESSION_MAX_DATA_BYTES)
    {
        ex_set(e, EX_MAX_QUOTA,
            "session data exceeds maximum size (%zu bytes)",
            (size_t) SESSION_MAX_DATA_BYTES);
        return e->nr;
    }

    if (raw->n)
    {
        ti_incref(raw);
        ti_val_unsafe_drop((ti_val_t *) session->data);
        session->data = raw;
    }
    else
    {
        ti_val_unsafe_drop((ti_val_t *) session->data);
        session->data = (ti_raw_t *)ti_val_mpdata_nil();
    }
    session->flags |= TI_SESSION_FLAG_DIRTY;

    ti_val_unsafe_drop(query->rval);
    query->rval = (ti_val_t *)ti_nil_get();
    return e->nr;
}
