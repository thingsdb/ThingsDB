#include <ti/fn/fn.h>

static int do__f_new_module(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    ti_raw_t *name, *source;
    ti_module_t *module;
    ti_task_t *task;
    cleri_node_t *child;

    if (fn_not_thingsdb_scope("new_module", query, e) ||
        fn_nargs("new_module", DOC_NEW_MODULE, 2, nargs, e) ||
        ti_do_statement(query, (child = nd->children), e) ||
        fn_arg_str_slow("new_module", DOC_NEW_MODULE, 1, query->rval, e))
        return e->nr;

    name = (ti_raw_t *)query->rval;
    query->rval = NULL;

    if (!ti_name_is_valid_strn((const char *)name->data, name->n))
    {
        ex_set(e, EX_VALUE_ERROR,
                "module name must follow the naming rules"DOC_NAMES);
        goto fail0;
    }

    if (ti_do_statement(query, (child = child->next->next), e) ||
        fn_arg_str_slow("new_module", DOC_NEW_MODULE, 2, query->rval, e))
        goto fail0;

    source = (ti_raw_t *)query->rval;
    query->rval = NULL;

    module = ti_module_create(
            (const char *)name->data,
            name->n,
            (const char *)source->data,
            source->n,
            util_now_usec(),
            NULL,
            NULL,
            e);
    if (!module)
        goto fail1;

    task = ti_task_get_task(query->change, ti.thing0);
    if (!task || ti_task_add_new_module(task, module, source))
    {
        ti_module_drop(smap_pop(ti.modules, module->name->str));
        ex_set_mem(e);
    }
    else
        ti_module_load(module);

    query->rval = (ti_val_t *)ti_nil_get();

fail1:
    ti_val_unsafe_drop((ti_val_t *)source);
fail0:
    ti_val_unsafe_drop((ti_val_t *)name);
    return e->nr;
}
