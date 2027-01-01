#include <ti/fn/fn.h>

static int do__f_has_func(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    _Bool has_func;

    if (fn_not_collection_scope("has_func", query, e) ||
        fn_nargs("has_func", DOC_HAS_FUNC, 1, nargs, e) ||
        ti_do_statement(query, nd->children, e) ||
        fn_arg_str("has_func", DOC_HAS_FUNC, 1, query->rval, e))
        return e->nr;

    smap_t *funcs = query->collection->funcs;
    has_func = !!ti_procedures_by_name(funcs, (ti_raw_t *)query->rval);

    ti_val_unsafe_drop(query->rval);
    query->rval = (ti_val_t *)ti_vbool_get(has_func);

    return e->nr;
}
