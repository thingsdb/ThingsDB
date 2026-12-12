#include <ti/fn/fn.h>

static int values__walk_i(ti_item_t *item, vec_t *vec)
{
    VEC_push(vec, item->val);
    ti_incref(item->val);
    return 0;
}

static int values__dict_items(ti_val_t *val, vec_t *vec)
{
    VEC_push(vec, val);
    ti_incref(val);
    return 0;
}

static int do__f_values_thing(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    ti_thing_t *thing;
    ti_varr_t *varr;

    if (fn_nargs("values", DOC_THING_VALUES, 0, nargs, e))
        return e->nr;

    thing = (ti_thing_t *)query->rval;
    varr = ti_varr_create(ti_thing_len(thing));
    if (!varr)
    {
        ex_set_mem(e);
        return e->nr;
    }

    if (ti_thing_is_object(thing))
    {
        if (ti_thing_is_dict(thing))
        {
            (void) smap_values(
                    thing->items.smap,
                    (smap_val_cb) values__walk_i,
                    varr->vec);
        }
        else
        {
            for (vec16_each(thing->items.props, ti_prop_t, prop))
            {
                VEC_push(varr->vec, prop->val);
                ti_incref(prop->val);
            }
        }
    }
    else
    {
        if (thing->via.type->idname)
        {
            ti_val_t *val = ti_thing_get_id(thing);
            if (!val)
            {
                ex_set_mem(e);
                ti_val_unsafe_drop((ti_val_t *)varr);
                return e->nr;
            }
            VEC_push(varr->vec, val);
        }
        for (vec_each(thing->items.values, ti_val_t, val))
        {
            VEC_push(varr->vec, val);
            ti_incref(val);
        }
    }

    query->rval = (ti_val_t *)varr;
    ti_val_unsafe_drop((ti_val_t *)thing);

    return e->nr;
}

static int do__f_values_dict(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    ti_dict_t *dict;
    ti_varr_t *varr;

    if (fn_nargs("values", DOC_DICT_VALUES, 0, nargs, e))
        return e->nr;

    dict = (ti_dict_t *)query->rval;
    varr = ti_varr_create(ti_dict_n(dict));
    if (!varr)
    {
        ex_set_mem(e);
        return e->nr;
    }

    (void) ti_dict_walk(dict, (ti_dict_cb) values__dict_items, varr->vec);

    query->rval = (ti_val_t *)varr;
    ti_val_unsafe_drop((ti_val_t *)dict);

    return e->nr;
}

static int do__f_values(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    return ti_val_is_thing(query->rval)
            ? do__f_values_thing(query, nd, e)
            : ti_val_is_dict(query->rval)
            ? do__f_values_dict(query, nd, e)
            : fn_call_try("values", query, nd, e);
}