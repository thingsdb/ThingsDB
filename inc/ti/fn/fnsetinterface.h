#include <ti/fn/fn.h>
#include <stddef.h>
#include <string.h>
#include <stdbool.h>

static int set_interface__func(
        ti_query_t *query,
        ti_procedure_t *func,
        ex_t *e)
{
    ti_task_t *task = ti_task_get_task(query->change, query->collection->root);
    ti_raw_t *sig = (ti_raw_t *)query->rval;
    if (!task)
    {
        ex_set_mem(e);
        return e->nr;
    }
    if (ti_val_try_lock((ti_val_t *)func->closure, e))
        return e->nr;
    if (ti_closure_set_sig(
            &func->closure,
            (const char *)sig->data,
            sig->n,
            e))
        goto fail;
    ti_procedure_clear_def(func);
    if (ti_task_add_iface_func(task, func, sig))
        ex_set_mem(e);
fail:
    ti_val_unlock((ti_val_t *)func->closure, true);
    return e->nr;
}

static int set_interface__procedure(
        ti_query_t *query,
        ti_procedure_t *procedure,
        ex_t *e)
{
    ti_task_t *task = ti_task_get_task(
            query->change,
            query->collection ? query->collection->root : ti.thing0);
    ti_raw_t *sig = (ti_raw_t *)query->rval;
    if (!task)
    {
        ex_set_mem(e);
        return e->nr;
    }
    if (ti_val_try_lock((ti_val_t *)procedure->closure, e))
        return e->nr;
    if (ti_closure_set_sig(
            &procedure->closure,
            (const char *)sig->data,
            sig->n,
            e))
        goto fail;
    ti_procedure_clear_def(procedure);
    if (ti_task_add_iface_procedure(task, procedure, sig))
        ex_set_mem(e);
fail:
    ti_val_unlock((ti_val_t *)procedure->closure, true);
    return e->nr;
}

static int set_interface__type_method(
        ti_query_t *query,
        ti_type_t *type,
        ti_method_t *method,
        ti_name_t *name,
        ex_t *e)
{
    ti_task_t *task = ti_task_get_task(query->change, query->collection->root);
    ti_raw_t *sig = (ti_raw_t *)query->rval;
    if (!task)
    {
        ex_set_mem(e);
        return e->nr;
    }
    if (ti_type_try_lock(type, e))
        return e->nr;
    if (ti_closure_set_sig(
            &method->closure,
            (const char *)sig->data,
            sig->n,
            e))
        goto fail;
    ti_method_clear_def(method);
    if (ti_task_add_iface_type(task, type, name, sig))
        ex_set_mem(e);
fail:
    ti_type_unlock(type, true /* lock is set for sure */);
    return e->nr;
}

static int set_interface__enum_method(
        ti_query_t *query,
        ti_enum_t *enu,
        ti_method_t *method,
        ti_name_t *name,
        ex_t *e)
{
    ti_task_t *task = ti_task_get_task(query->change, query->collection->root);
    ti_raw_t *sig = (ti_raw_t *)query->rval;
    if (!task)
    {
        ex_set_mem(e);
        return e->nr;
    }
    if (ti_enum_try_lock(enu, e))
        return e->nr;
    if (ti_closure_set_sig(
            &method->closure,
            (const char *)sig->data,
            sig->n,
            e))
        goto fail;
    ti_method_clear_def(method);
    if (ti_task_add_iface_enum(task, enu, name, sig))
        ex_set_mem(e);
fail:
    ti_enum_unlock(enu, true /* lock is set for sure */);
    return e->nr;
}

static int do__f_set_interface(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    ti_collection_t *collection = query->collection;  /* may be NULL */
    ti_raw_t *raw;
    interface_target_t target;

    if (fn_not_thingsdb_or_collection_scope("set_interface", query, e) ||
        fn_commit("set_interface", query, e) ||
        fn_nargs("set_interface", DOC_SET_INTERFACE, 2, nargs, e) ||
        ti_do_statement(query, nd->children, e) ||
        fn_arg_str("set_interface", DOC_SET_INTERFACE, 1, query->rval, e))
        return e->nr;

    raw = (ti_raw_t *)query->rval;
    if (interface__split_target((const char *)raw->data, raw->n, &target))
    {
        ex_set(e, EX_VALUE_ERROR,
           "invalid interface target; expected `name` or `base.member`");
        return e->nr;
    }
    if (!ti_name_is_valid_strn(target.base, target.base_n))
    {
        ex_set(e, EX_VALUE_ERROR,
            "interface must follow the naming rules"DOC_NAMES);
        return e->nr;
    }
    if (target.member &&
        !ti_name_is_valid_strn(target.member, target.member_n))
    {
        ex_set(e, EX_VALUE_ERROR,
            "member must follow the naming rules"DOC_NAMES);
        return e->nr;
    }
    query->rval = NULL;

    if (ti_do_statement(query, nd->children->next->next, e) ||
        fn_arg_str("set_interface", DOC_SET_INTERFACE, 2, query->rval, e))
        goto fail0;

    if (target.member)
    {
        if (!collection)
        {
            ex_set(e, EX_LOOKUP_ERROR,
                "interface `%.*s` not found",  // not in thingsdb scope
                (int) raw->n, (const char *) raw->data);
            goto fail0;
        }
        ti_type_t *type = ti_types_by_strn(
                collection->types,
                target.base,
                target.base_n);
        if (type)
        {
            ti_method_t *method;
            ti_name_t *name = ti_names_weak_get_strn(target.member, target.member_n);
            if (name && (method = ti_type_get_method(type, name)))
            {
                (void) set_interface__type_method(query, type, method, name, e);
                goto done;
            }
        }
        ti_enum_t *enu = ti_enums_by_strn(
                collection->enums,
                target.base,
                target.base_n);
        if (enu)
        {
            ti_method_t *method;
            ti_name_t *name = ti_names_weak_get_strn(target.member, target.member_n);
            if (name && (method = ti_enum_get_method(enu, name)))
            {
                (void) set_interface__enum_method(query, enu, method, name, e);
                goto done;
            }
        }
        ex_set(e, EX_LOOKUP_ERROR,
            "interface `%.*s` not found",
            (int) raw->n, (const char *) raw->data);
    }
    else
    {
        smap_t *procedures = ti_query_procedures(query);
        ti_procedure_t *procedure = ti_procedures_by_strn(
                procedures,
                target.base,
                target.base_n);

        if (query->collection)
        {
            smap_t *funcs = query->collection->funcs;
            ti_procedure_t *func = ti_procedures_by_strn(
                    funcs,
                    target.base,
                    target.base_n);
            if (func && procedure)
            {
                ex_set(e, EX_LOOKUP_ERROR,
                    "both a procedure and a function named `%.*s` exist; "
                    "disambiguate instead of relying on set_interfaces"
                    DOC_MOD_FUNC""DOC_MOD_PROCEDURE,
                    (int) target.base_n, (const char *) target.base);
                goto fail0;
            }

            if (func)
            {
                (void) set_interface__func(query, func, e);
                goto done;
            }
        }

        if (procedure)
        {
            (void) set_interface__procedure(query, procedure, e);
            goto done;
        }

        ex_set(e, EX_LOOKUP_ERROR,
                "interface `%.*s` not found",  // no func or procedure exists
                (int) raw->n, (const char *) raw->data);
    }

done:
    ti_val_unsafe_drop(query->rval);
    query->rval = (ti_val_t *)ti_nil_get();
fail0:
    ti_val_unsafe_drop((ti_val_t *)raw);
    return e->nr;
}