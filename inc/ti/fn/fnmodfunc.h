#include <ti/fn/fn.h>

static int do__f_mod_func(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    ti_task_t *task;
    ti_procedure_t *func;
    ti_closure_t *closure;

    if (fn_not_collection_scope("mod_func", query, e) ||
        fn_commit("mod_func", query, e) ||
        fn_nargs("mod_func", DOC_MOD_FUNC, 2, nargs, e) ||
        ti_do_statement(query, nd->children, e) ||
        fn_arg_str("mod_func", DOC_MOD_FUNC, 1, query->rval, e))
        return e->nr;

    smap_t *funcs = query->collection->funcs;
    func = ti_procedures_by_name(funcs, (ti_raw_t *)query->rval);
    if (!func)
        return ti_raw_err_not_found((ti_raw_t *)query->rval, "function", e);

    if (ti_val_try_lock((ti_val_t *)func->closure, e))
        return e->nr;

    ti_val_unsafe_drop(query->rval);
    query->rval = NULL;

    if (ti_do_statement(query, nd->children->next->next, e) ||
        fn_arg_closure("mod_func", DOC_MOD_FUNC, 2, query->rval, e))
        goto fail0;

    closure = (ti_closure_t *)query->rval;
    if (ti_closure_unbound(closure, e))
        goto fail0;

    ti_procedure_mod(func, closure, util_now_usec());

    query->rval = (ti_val_t *)ti_nil_get();

    task = ti_task_get_task(query->change, query->collection->root);
    if (!task || ti_task_add_mod_func(task, func))
    {
        ti_panic("failed to create mod_func task");
        ex_set_mem(e);
    }
fail0:
    ti_val_unlock((ti_val_t *)func->closure, true);
    return e->nr;
}
