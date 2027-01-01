#include <ti/fn/fn.h>

static int do__f_del_func(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    ti_procedure_t *func;
    ti_task_t *task;

    if (fn_not_collection_scope("del_func", query, e) ||
        fn_commit("del_func", query, e) ||
        fn_nargs("del_func", DOC_DEL_FUNC, 1, nargs, e) ||
        ti_do_statement(query, nd->children, e) ||
        fn_arg_str("del_func", DOC_DEL_FUNC, 1, query->rval, e))
        return e->nr;

    smap_t *funcs = query->collection->funcs;
    func = ti_procedures_by_name(funcs, (ti_raw_t *)query->rval);
    if (!func)
        return ti_raw_err_not_found((ti_raw_t *)query->rval, "function", e);

    (void) ti_procedures_pop(funcs, func);

    ti_procedure_destroy(func);

    task = ti_task_get_task(query->change, query->collection->root);
    if (!task || ti_task_add_del_func(task, (ti_raw_t *)query->rval))
        ex_set_mem(e);  /* task cleanup is not required */

    ti_val_unsafe_drop(query->rval);
    query->rval = (ti_val_t *)ti_nil_get();

    return e->nr;
}
