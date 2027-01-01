#include <ti/fn/fn.h>

static int do__f_rename_func(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    ti_task_t *task;
    ti_procedure_t *func;
    ti_raw_t *nname;

    if (fn_not_collection_scope("rename_func", query, e) ||
        fn_commit("rename_func", query, e) ||
        fn_nargs("rename_func", DOC_RENAME_FUNC, 2, nargs, e) ||
        ti_do_statement(query, nd->children, e) ||
        fn_arg_str("rename_func", DOC_RENAME_FUNC, 1, query->rval, e))
        return e->nr;

    smap_t *funcs = query->collection->funcs;
    func = ti_procedures_by_name(funcs, (ti_raw_t *)query->rval);
    if (!func)
        return ti_raw_err_not_found((ti_raw_t *)query->rval, "function", e);

    ti_val_unsafe_drop(query->rval);
    query->rval = NULL;

    if (ti_do_statement(query, nd->children->next->next, e) ||
        fn_arg_str(
                "rename_func",
                DOC_RENAME_FUNC,
                2,
                query->rval,
                e))
        return e->nr;

    nname = (ti_raw_t *)query->rval;
    query->rval = (ti_val_t *)ti_nil_get();

    if (!ti_name_is_valid_strn((const char *)nname->data, nname->n))
    {
        ex_set(e, EX_VALUE_ERROR,
                "function name must follow the naming rules"DOC_NAMES);
        goto fail0;
    }

    if (ti_procedures_by_name(funcs, nname))
    {
        ex_set(e, EX_LOOKUP_ERROR,
                "function `%.*s` already exists",
                nname->n, (const char *)nname->data);
        goto fail0;
    }

    task = ti_task_get_task(query->change, query->collection->root);
    if (!task ||
        ti_task_add_rename_func(task, func, nname) ||
        ti_procedures_rename(
                        funcs,
                        func,
                        (const char *)nname->data,
                        nname->n))
        ex_set_mem(e);  /* task cleanup is not required */

fail0:
    ti_val_unsafe_drop((ti_val_t *)nname);
    return e->nr;
}
