#include <ti/fn/fn.h>

static int do__f_get_on_session(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);

    if (fn_not_thingsdb_or_collection_scope("get_on_session", query, e) ||
        fn_nargs("get_on_session", DOC_GET_ON_SESSION, 0, nargs, e))
        return e->nr;

    if (query->collection)
    {
        if (query->collection->on_session_cb)
        {
            query->rval = (ti_val_t *)query->collection->on_session_cb;
            ti_incref(query->rval);
        }
        else
            query->rval = (ti_val_t *)ti_nil_get();
    }
    else
    {
        if (ti.on_session_cb)
        {
            query->rval = (ti_val_t *)ti.on_session_cb;
            ti_incref(query->rval);
        }
        else
            query->rval = (ti_val_t *)ti_nil_get();
    }
    return e->nr;
}
