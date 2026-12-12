#include <ti/fn/fn.h>

typedef struct
{
    ex_t *e;
    ti_closure_t *closure;
    ti_query_t *query;
    ti_vset_t *vset;
} filter__walk_set_t;

static int filter__walk_set(ti_thing_t *t, filter__walk_set_t *w)
{
    if (ti_closure_vars_vset(w->closure, w->query, t) ||
        ti_closure_do_statement(w->closure, w->query, w->e))
        return -1;

    if (ti_val_as_bool(w->query->rval))
    {
        if (ti_vset_add(w->vset, t))
            return -1;
        ti_incref(t);
    }

    ti_val_unsafe_drop(w->query->rval);
    w->query->rval = NULL;
    return 0;
}

typedef struct
{
    ex_t *e;
    ti_closure_t *closure;
    ti_query_t *query;
    ti_thing_t *thing;
} filter__walk_i_t;

static int filter__walk_i(ti_item_t *item, filter__walk_i_t *w)
{
    ti_closure_vars_item(w->closure, w->query, item);
    if (ti_closure_do_statement(w->closure, w->query, w->e))
        return -1;

    if (ti_val_as_bool(w->query->rval) &&
        ti_thing_i_item_add_assign(w->thing, item->key, item->val, w->e))
        return -1;

    ti_val_unsafe_drop(w->query->rval);
    w->query->rval = NULL;
    return 0;
}

typedef struct
{
    ex_t *e;
    ti_closure_t *closure;
    ti_query_t *query;
    ti_dict_t *dict;
} filter__walk_dict_t;

static int filter__walk_dict_items(ti_val_t *k,
                                   ti_val_t *v,
                                   filter__walk_dict_t *w)
{
    ti_closure_vars_dict(w->closure, w->query, k, v);
    if (ti_closure_do_statement(w->closure, w->query, w->e))
        return -1;

    if (ti_val_as_bool(w->query->rval) && ti_dict_set(w->dict, k, &v, w->e))
        return -1;

    ti_val_unsafe_drop(w->query->rval);
    w->query->rval = NULL;
    return 0;
}

static int filter__walk_pair(ti_dict_key_t *k,
                             ti_val_t *v,
                             filter__walk_dict_t *w)
{
    ti_closure_vars_dict(w->closure, w->query, (ti_val_t *)ti_nil_weak_get(), v);
    if (ti_closure_do_statement(w->closure, w->query, w->e))
        return -1;

    if (ti_val_as_bool(w->query->rval) && ti_dict_setr(w->dict, k, v))
        return -1;

    ti_val_unsafe_drop(w->query->rval);
    w->query->rval = NULL;
    return 0;
}

static int do__f_filter(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const char *doc;
    const int nargs = fn_get_nargs(nd);
    ti_val_t *retval = NULL;
    ti_closure_t *closure;
    ti_val_t *iterval;
    int lock_was_set;

    doc = doc_filter(query->rval);
    if (!doc)
        return fn_call_try("filter", query, nd, e);

    if (fn_nargs("filter", doc, 1, nargs, e))
        return e->nr;

    lock_was_set = ti_val_ensure_lock(query->rval);
    iterval = query->rval;
    query->rval = NULL;

    if (ti_do_statement(query, nd->children, e) ||
        fn_arg_closure("filter", doc, 1, query->rval, e))
        goto fail0;

    closure = (ti_closure_t *)query->rval;
    query->rval = NULL;

    if (    ti_closure_try_wse(closure, query, e) ||
            ti_closure_inc(closure, query, e))
        goto fail1;

    switch (iterval->tp)
    {
    case TI_VAL_THING:
    {
        ti_thing_t *thing, *t = (ti_thing_t *)iterval;

        if (ti_thing_is_dict(t))
        {
            thing = ti_thing_i_create(0, query->collection);
            if (!thing)
                goto fail2;

            retval = (ti_val_t *)thing;

            filter__walk_i_t w = {
                    .closure = closure,
                    .e = e,
                    .query = query,
                    .thing = thing,
            };

            if (smap_values(t->items.smap, (smap_val_cb) filter__walk_i, &w))
                goto fail2;
            break;
        }

        thing = ti_thing_o_create(0, ti_thing_len(t), query->collection);
        if (!thing)
            goto fail2;

        retval = (ti_val_t *)thing;

        if (ti_thing_is_object(t))
        {
            for (vec16_each(t->items.props, ti_prop_t, p))
            {
                ti_closure_vars_prop(closure, query, p);
                if (ti_closure_do_statement(closure, query, e))
                    goto fail2;

                if (ti_val_as_bool(query->rval) &&
                    ti_thing_p_prop_add_assign(thing, p->name, p->val, e))
                    goto fail2;

                ti_val_unsafe_drop(query->rval);
                query->rval = NULL;
            }
        }
        else
        {
            ti_name_t *name = t->via.type->idname;
            ti_val_t *val;
            if (name)
            {
                if (!(val = ti_thing_get_weak_id(t)))
                    goto fail2;

                ti_closure_vars_nameval(closure, query, (ti_val_t *)name, val);
                if (ti_closure_do_statement(closure, query, e))
                    goto fail2;

                if (ti_val_as_bool(query->rval) &&
                    ti_thing_p_prop_add_assign(thing, name, val, e))
                    goto fail2;

                ti_val_unsafe_drop(query->rval);
                query->rval = NULL;
            }
            for (thing_t_each(t, name, val))
            {
                ti_closure_vars_nameval(closure, query, (ti_val_t *)name, val);
                if (ti_closure_do_statement(closure, query, e))
                    goto fail2;

                if (ti_val_as_bool(query->rval) &&
                    ti_thing_p_prop_add_assign(thing, name, val, e))
                    goto fail2;

                ti_val_unsafe_drop(query->rval);
                query->rval = NULL;
            }
        }
        break;
    }
    case TI_VAL_ARR:
    {
        int64_t idx = 0;
        ti_varr_t *varr = ti_varr_create(VARR(iterval)->n);
        if (!varr)
            goto fail2;

        retval = (ti_val_t *)varr;

        for (vec_each(VARR(iterval), ti_val_t, v), ++idx)
        {
            if (ti_closure_vars_val_idx(closure, query, v, idx) ||
                ti_closure_do_statement(closure, query, e))
                goto fail2;

            if (ti_val_as_bool(query->rval))
            {
                ti_incref(v);
                (void) ti_val_varr_append(varr, &v, e);
                assert(e->nr == 0);  /* the above should always succeed */
            }

            ti_val_unsafe_drop(query->rval);
            query->rval = NULL;

        }
        (void) vec_shrink(&varr->vec);
        break;
    }
    case TI_VAL_SET:
    {
        filter__walk_set_t w = {
                .e = e,
                .closure = closure,
                .query = query,
                .vset = ti_vset_create(),
        };

        if (!w.vset)
            goto fail2;

        retval = (ti_val_t *)w.vset;

        if (ti_vset_walk(
                (ti_vset_t *)iterval,
                query,
                closure,
                (imap_cb) filter__walk_set,
                &w))
            goto fail2;
        break;
    }
    case TI_VAL_DICT:
    {
        filter__walk_dict_t w = {
                .e = e,
                .closure = closure,
                .query = query,
                .dict = ti_dict_create(),
        };

        if (!w.dict)
            goto fail2;

        retval = (ti_val_t *)w.dict;

        if (ti_closure_arg_used(closure, 0)
            ? ti_dict_items(
                (ti_dict_t *)iterval,
                (ti_dict_item_cb) filter__walk_dict_items,
                &w)
            : ti_dict_pairs(
                (ti_dict_t *)iterval,
                (ti_dict_pair_cb) filter__walk_pair,
                &w))
            goto fail2;
        break;
    }
    }

    assert(query->rval == NULL);
    query->rval = retval;

    goto done;

fail2:
    if (!e->nr)
        ex_set_mem(e);
    ti_val_drop(retval);

done:
    ti_closure_dec(closure, query);

fail1:
    ti_val_unsafe_drop((ti_val_t *)closure);

fail0:
    ti_val_unlock(iterval, lock_was_set);
    ti_val_unsafe_drop(iterval);
    return e->nr;
}
