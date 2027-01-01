#include <ti/fn/fn.h>

static int do__f_func_doc(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    ti_procedure_t *func;

    if (fn_not_collection_scope("func_doc", query, e) ||
        fn_nargs("func_doc", DOC_FUNC_DOC, 1, nargs, e) ||
        ti_do_statement(query, nd->children, e) ||
        fn_arg_str("func_doc", DOC_FUNC_DOC, 1, query->rval, e))
        return e->nr;

    smap_t *funcs = query->collection->funcs;
    func = ti_procedures_by_name(funcs, (ti_raw_t *)query->rval);
    if (!func)
        return ti_raw_err_not_found((ti_raw_t *)query->rval, "function", e);

    ti_val_unsafe_drop(query->rval);

    query->rval = (ti_val_t *)ti_closure_doc(func->closure);

    return e->nr;
}
