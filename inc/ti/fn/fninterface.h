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
    ti_module_t *module;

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

        module = smap_getn(ti.modules, target.base, target.base_n);
        if (module)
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