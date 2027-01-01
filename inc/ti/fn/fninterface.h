#include <ti/fn/fn.h>
#include <stddef.h>
#include <string.h>
#include <stdbool.h>

typedef struct {
    const char *base;
    size_t base_n;
    const char *member;   /* NULL if no '.' */
    size_t member_n;      /* 0 if no '.' */
} interface_target_t;


static int interface__split_target(
        const char *s,
        size_t n,
        interface_target_t *out)
{
    const char *dot;

    if (n == 0)
        return -1;

    dot = memchr(s, '.', n);
    if (!dot)
    {
        out->base = s;
        out->base_n = n;
        out->member = NULL;
        out->member_n = 0;
        return 0;
    }

    size_t base_n = (size_t)(dot - s);
    size_t member_n = n - base_n - 1;
    const char *member = dot + 1;

    if (base_n == 0 || member_n == 0 || memchr(member, '.', member_n))
        return -1;

    out->base = s;
    out->base_n = base_n;
    out->member = member;
    out->member_n = member_n;
    return 0;
}


static int do__f_interface(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    ti_collection_t *collection = query->collection;  /* may be NULL */
    ti_raw_t *raw;
    interface_target_t target;

    if (fn_nargs("interface", DOC_INTERFACE, 1, nargs, e) ||
        ti_do_statement(query, nd->children, e) ||
        fn_arg_str("interface", DOC_INTERFACE, 1, query->rval, e))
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
    raw = NULL;

    uint8_t scope_flag = TI_BUILTIN_SCOPE_COLLECTION;
    if (query->qbind.flags & TI_QBIND_FLAG_THINGSDB)
    {
        scope_flag = TI_BUILTIN_SCOPE_THINGSDB;
    }
    else if (!collection)
    {
        scope_flag = TI_BUILTIN_SCOPE_NODE;
    }

    if (target.member)
    {
        raw = ti_builtin_types_method_get(
                target.base,
                target.base_n,
                target.member,
                target.member_n);
        if (raw)
            goto exit;

        ti_name_t *name = ti_names_weak_get_strn(
                target.member,
                target.member_n);


        if (name && collection)
        {
            ti_method_t *method;
            ti_type_t *type = ti_types_by_strn(
                    collection->types,
                    target.base,
                    target.base_n);
            if (type)
            {
                method = ti_type_get_method(type, name);
                if (method)
                {
                    raw = ti_method_iface(method, type->rname);
                    if (!raw)
                        ex_set_mem(e);
                    goto exit;
                }
            }
            ti_enum_t *enu = ti_enums_by_strn(
                    collection->enums,
                    target.base,
                    target.base_n);
            if (enu)
            {
                method = ti_enum_get_method(enu, name);
                if (method)
                {
                    raw = ti_method_iface(method, enu->rname);
                    if (!raw)
                        ex_set_mem(e);
                    goto exit;
                }
            }
        }

        ti_module_t *module = smap_getn(ti.modules, target.base, target.base_n);
        if (module && (
                !module->scope_id  ||
                *module->scope_id == ti_query_scope_id(query)))
        {
            ti_mod_expose_t *expose;
            expose = smap_getn(
                    module->manifest.exposes,
                    target.member,
                    target.member_n);
            if (expose)
            {
                raw = ti_module_iface_method(
                        module,
                        expose,
                        target.member,
                        target.member_n);
                if (!raw)
                    ex_set_mem(e);
                goto exit;
            }
        }
    }
    else
    {
        raw = ti_builtin_functions_get(scope_flag, target.base, target.base_n);
        if (raw)
            goto exit;

        if (collection)
        {
            smap_t *funcs = collection->funcs;
            ti_procedure_t *func = ti_procedures_by_strn(
                    funcs,
                    target.base,
                    target.base_n);
            if (func)
            {
                raw = ti_procedure_iface(func, "func");
                if (!raw)
                    ex_set_mem(e);
                goto exit;
            }
        }

        smap_t *procedures = collection
                ? collection->procedures
                : ti.procedures;
        ti_procedure_t *procedure = ti_procedures_by_strn(
                procedures,
                target.base,
                target.base_n);
        if (procedure)
        {
            raw = ti_procedure_iface(procedure, "procedure");
            if (!raw)
                ex_set_mem(e);
            goto exit;
        }
    }

    raw = (ti_raw_t *)query->rval;
    ex_set(e, EX_LOOKUP_ERROR,
       "interface `%.*s` not found",
       (int) raw->n, (const char *) raw->data);
    return e->nr;

exit:
    ti_val_unsafe_drop((ti_val_t *)query->rval);
    query->rval = (ti_val_t *)raw;
    return e->nr;
}