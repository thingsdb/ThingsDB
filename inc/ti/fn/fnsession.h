#include <ti/fn/fn.h>

static int do__f_session(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    mp_unp_t up;
    ti_val_t *val;
    ti_raw_t *mpdata;
    ti_vup_t vup = {
            .isclient = true,
            .collection = query->collection,
            .up = &up,
    };

    if (fn_not_thingsdb_or_collection_scope("session", query, e) ||
        ti_query_check_session(query, e) ||
        fn_nargs("session", DOC_SESSION, 0, nargs, e))
        return e->nr;

    mpdata = query->session->data;

    mp_unp_init(&up, mpdata->data, mpdata->n);

    val = ti_val_from_vup_e(&vup, e);
    ti_val_unsafe_drop(query->rval);
    query->rval = val;
    return e->nr;
}
