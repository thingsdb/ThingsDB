#include <ti/fn/fn.h>


static int render__scoped(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    vec16_t *vec16;
    ti_thing_t *thing;
    ti_template_t *tpl = (ti_template_t *)query->rval;

    if (ti_template_try_lock(tpl, e))
        return e->nr;

    query->rval = NULL;

    if (ti_do_statement(query, nd->children, e) ||
        fn_arg_thing("render", DOC_TEMPLATE_RENDER, 1, query->rval, e))
        goto fail0;

    thing = (ti_thing_t *)query->rval;
    query->rval = NULL;

    if (ti_thing_is_dict(thing))
    {
        ti_raw_t *incompatible;
        if (ti_thing_i_to_p(thing, &incompatible))
        {
            if (incompatible)
                ex_set(e, EX_VALUE_ERROR,
                        "cannot set property `%s` as scope variable: "
                        "invalid variable name",
                        ti_raw_as_printable_str(incompatible));
            else
                ex_set_mem(e);
            goto fail1;
        }
    }

    vec16 = vec16_new(ti_thing_len(thing));
    if (!vec16)
    {
        ex_set_mem(e);
        goto fail1;
    }

    if (ti_thing_is_object(thing))
    {
        for (vec16_each(thing->items.props, ti_prop_t, prop))
        {
            ti_incref(prop->name);
            ti_incref(prop->val);
            VEC16_push(vec16, prop->name, prop->val);
        }
    }
    else
    {
        ti_name_t *name = thing->via.type->idname;
        ti_val_t *val;
        if (name)
        {
            if (!(val = ti_thing_get_weak_id(thing)))
            {
                ex_set_mem(e);
                goto fail2;
            }
            ti_incref(name);
            ti_incref(val);
            VEC16_push(vec16, name, val);
        }
        for (thing_t_each(thing, name, val))
        {
            ti_incref(name);
            ti_incref(val);
            VEC16_push(vec16, name, val);
        }
    }
    if (vec16_extend(&query->va16, vec16->data, vec16->n))
        goto fail2;

    (void) ti_template_compile(tpl, query, e);
    query->va16->n -= vec16->n;
fail2:
    vec16_destroy(vec16, (vec16_destroy_cb) ti_prop_destroy_cb);
fail1:
    ti_val_unsafe_gc_drop((ti_val_t *)thing);
fail0:
    ti_template_unlock(tpl);
    ti_val_unsafe_drop((ti_val_t *)tpl);
    return e->nr;
}

static int do__f_render(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    ti_template_t *tpl = (ti_template_t *)query->rval;

    if (!ti_val_is_template(query->rval))
        return fn_call_try("render", query, nd, e);

    if (fn_nargs_max("render", DOC_TEMPLATE_RENDER, 1, nargs, e))
        return e->nr;

    if (!query->change && (tpl->flags & TI_TEMPLATE_FLAG_WSE))
    {
        ex_set(e, EX_OPERATION,
            "template with side effects require a change but none is created; "
            "use `wse(...)` or append `!` to enforce a change"DOC_WSE);
        return e->nr;
    }

    if (nargs == 1)
        return render__scoped(query, nd, e);

    if (ti_template_try_lock(tpl, e))
        return e->nr;

    query->rval = NULL;
    (void) ti_template_compile(tpl, query, e);

    ti_template_unlock(tpl);
    ti_val_unsafe_drop((ti_val_t *)tpl);
    return e->nr;
}
