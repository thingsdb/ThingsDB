#include <ti/fn/fn.h>

static int do__f_funcs_info(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    _Bool with_definition;

    if (fn_not_collection_scope("funcs_info", query, e) ||
        fn_nargs("funcs_info", DOC_FUNCS_INFO, 0, nargs, e))
        return e->nr;

    with_definition = ti_access_check(
            ti_query_access(query),
            query->user,
            TI_AUTH_CHANGE);

    smap_t *funcs = query->collection->funcs;
    query->rval = (ti_val_t *)ti_procedures_info(funcs, with_definition);

    if (!query->rval)
        ex_set_mem(e);

    return e->nr;
}
