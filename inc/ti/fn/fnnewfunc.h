#include <ti/fn/fn.h>

static int do__f_new_func(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    int rc;
    ti_raw_t *raw;
    ti_task_t *task;
    ti_procedure_t *func;
    ti_closure_t *closure;

    if (fn_not_collection_scope("new_func", query, e) ||
        fn_commit("new_func", query, e) ||
        fn_nargs("new_func", DOC_NEW_FUNC, 2, nargs, e) ||
        ti_do_statement(query, nd->children, e) ||
        fn_arg_str("new_func", DOC_NEW_FUNC, 1, query->rval, e))
        return e->nr;

    smap_t *funcs = query->collection->funcs;

    raw = (ti_raw_t *)query->rval;
    query->rval = NULL;

    if (!ti_name_is_valid_strn((const char *)raw->data, raw->n))
    {
        ex_set(e, EX_VALUE_ERROR,
                "function name must follow the naming rules"DOC_NAMES);
        goto fail0;
    }

    if (ti_do_statement(query, nd->children->next->next, e) ||
        fn_arg_closure("new_func", DOC_NEW_FUNC, 2, query->rval, e))
        goto fail0;

    closure = (ti_closure_t *)query->rval;
    query->rval = NULL;

    if (ti_closure_unbound(closure, e))
        goto fail1;

    func = ti_procedure_create(
            (const char *)raw->data,
            raw->n,
            closure,
            util_now_usec());
    if (!func)
        goto alloc_error;

    rc = ti_procedures_add(funcs, func);
    if (rc < 0)
        goto alloc_error;
    if (rc > 0)
    {
        ex_set(e, EX_LOOKUP_ERROR,
                "function `%s` already exists",
                func->name->str);
        goto fail2;
    }

    task = ti_task_get_task(query->change, query->collection->root);
    if (!task || ti_task_add_new_func(task, func))
        goto undo;

    query->rval = (ti_val_t *)raw;
    ti_incref(query->rval);

    goto done;

undo:
    (void) ti_procedures_pop(funcs, func);

alloc_error:
    if (!e->nr)
        ex_set_mem(e);

fail2:
    ti_procedure_destroy(func);

done:
fail1:
    ti_val_unsafe_drop((ti_val_t *)closure);

fail0:
    ti_val_unsafe_drop((ti_val_t *)raw);
    return e->nr;
}
