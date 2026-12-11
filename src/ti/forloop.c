/*
 * ti/forloop.c
 *
 * Note: in a for.in loop we always need to use `ti_val_unsafe_gc_drop` on
 *       props as an iteration does not have its own local stack scope.
 */
#include <langdef/hasprop.h>
#include <ti/dict.inline.h>
#include <ti/do.h>
#include <ti/forloop.h>
#include <ti/nil.h>
#include <ti/val.inline.h>
#include <ti/varr.h>
#include <ti/vset.h>
#include <util/imap.h>
#include <util/logger.h>

typedef struct
{
    const int nargs;
    uint32_t idx0;
    uint32_t idx1;
    ti_query_t *query;
    cleri_node_t *code_nd;
    ex_t *e;
} forloop__walk_t;


static inline void forloop__init_indices(
        int nargs,
        cleri_node_t *vars_nd,
        uint32_t *idx0,
        uint32_t *idx1)
{
    switch (nargs)
    {
    default:
    case 2:
        *idx0 = (uint32_t) (uintptr_t) vars_nd->children->next->data;
        /* fall through */
    case 1:
        *idx1 = (uint32_t) (uintptr_t) vars_nd->data;
        /* fall through */
    case 0:
        break;
    }
}

static inline void forloop__set_prop(
        int nargs,
        ti_query_t *query,
        cleri_node_t *vars_nd,
        ti_name_t *name,
        ti_val_t *val)
{
    ti_prop_t *prop;
    uint32_t idx0 = 0;
    uint32_t idx1 = 0;
    forloop__init_indices(nargs, vars_nd, &idx0, &idx1);

    switch (nargs)
    {
    default:
    case 2:
        prop = (ti_prop_t *)VEC16_get(query->va16, idx0);
        ti_incref(val);
        ti_val_unsafe_gc_drop(prop->val);
        prop->val = val;
        /* fall through */
    case 1:
        prop = (ti_prop_t *)VEC16_get(query->va16, idx1);
        ti_incref(name);
        ti_val_unsafe_gc_drop(prop->val);
        prop->val = (ti_val_t *)name;
        /* fall through */
    case 0:
        break;
    }
}

static int forloop__walk_thing(ti_item_t *item, forloop__walk_t *w)
{
    int rc;
    ti_prop_t *prop;

    switch (w->nargs)
    {
    default:
    case 2:
        prop = (ti_prop_t *)VEC16_get(w->query->va16, w->idx0);
        ti_incref(item->val);
        ti_val_unsafe_gc_drop(prop->val);
        prop->val = item->val;
        /* fall through */
    case 1:
        prop = (ti_prop_t *)VEC16_get(w->query->va16, w->idx1);
        ti_incref(item->key);
        ti_val_unsafe_gc_drop(prop->val);
        prop->val = (ti_val_t *)item->key;
        /* fall through */
    case 0:
        break;
    }

    w->query->rval = NULL;
    rc = ti_do_statement(w->query, w->code_nd, w->e);
    switch (rc)
    {
    case EX_SUCCESS:
        ti_val_unsafe_drop(w->query->rval);
        return 0;
    case EX_CONTINUE:
        ti_val_drop(w->query->rval);  /* may be NULL */
        w->e->nr = 0;
        return 0;
    case EX_BREAK:
        ti_val_drop(w->query->rval);  /* may be NULL */
        w->e->nr = 0;
        return 1;  /* success, but stop the loop */
    }
    return -1;  /* fail (or EX_RETURN), leave query->rval as-is */
}

static int forloop__walk_set(ti_thing_t *t, forloop__walk_t *w)
{
    int rc;
    ti_prop_t *prop;

    switch (w->nargs)
    {
    default:
    case 2:
    {
        ti_val_t *thingid = ti_thing_get_id(t);
        if (!thingid)
        {
            ex_set_mem(w->e);
            return -1;
        }
        prop = (ti_prop_t *) VEC16_get(w->query->va16, w->idx0);
        ti_val_unsafe_gc_drop(prop->val);
        prop->val = thingid;
    }
    /* fall through */
    case 1:
        prop = (ti_prop_t *) VEC16_get(w->query->va16, w->idx1);
        ti_incref(t);
        ti_val_unsafe_gc_drop(prop->val);
        prop->val = (ti_val_t *) t;
    /* fall through */
    case 0:
        break;
    }

    w->query->rval = NULL;
    rc = ti_do_statement(w->query, w->code_nd, w->e);
    switch (rc)
    {
    case EX_SUCCESS:
        ti_val_unsafe_drop(w->query->rval);
        return 0;
    case EX_CONTINUE:
        ti_val_drop(w->query->rval);  /* may be NULL */
        w->e->nr = 0;
        return 0;
    case EX_BREAK:
        ti_val_drop(w->query->rval);  /* may be NULL */
        w->e->nr = 0;
        return 1;  /* success, but stop the loop */
    }
    return -1;  /* fail (or EX_RETURN), leave query->rval as-is */
}

static int forloop__walk_dict_items(ti_val_t *key,
                                    ti_val_t *val,
                                    forloop__walk_t *w)
{
    int rc;
    ti_prop_t *prop;
    switch (w->nargs)
    {
    default:
    case 2:
        prop = (ti_prop_t *)VEC16_get(w->query->va16, w->idx0);
        ti_incref(val);
        ti_val_unsafe_gc_drop(prop->val);
        prop->val = val;
        /* fall through */
    case 1:
        prop = (ti_prop_t *)VEC16_get(w->query->va16, w->idx1);
        ti_incref(key);
        ti_val_unsafe_gc_drop(prop->val);
        prop->val = key;
        /* fall through */
    case 0:
        break;
    }

    w->query->rval = NULL;
    rc = ti_do_statement(w->query, w->code_nd, w->e);
    switch (rc)
    {
    case EX_SUCCESS:
        ti_val_unsafe_drop(w->query->rval);
        return 0;
    case EX_CONTINUE:
        ti_val_drop(w->query->rval);  /* may be NULL */
        w->e->nr = 0;
        return 0;
    case EX_BREAK:
        ti_val_drop(w->query->rval);  /* may be NULL */
        w->e->nr = 0;
        return 1;  /* success, but stop the loop */
    }
    return -1;  /* fail (or EX_RETURN), leave query->rval as-is */
}

static int forloop__walk_dict_values(ti_val_t *val,
                                     forloop__walk_t *w)
{
    int rc;
    ti_prop_t *prop = NULL;
    switch (w->nargs)
    {
    default:
    case 2:
        prop = (ti_prop_t *)VEC16_get(w->query->va16, w->idx0);
        ti_incref(val);
        ti_val_unsafe_gc_drop(prop->val);
        prop->val = val;
        /* fall through */
    case 1:  /* key is not used */
    case 0:
        break;
    }

    w->query->rval = NULL;
    rc = ti_do_statement(w->query, w->code_nd, w->e);
    switch (rc)
    {
    case EX_SUCCESS:
        ti_val_unsafe_drop(w->query->rval);
        return 0;
    case EX_CONTINUE:
        ti_val_drop(w->query->rval);  /* may be NULL */
        w->e->nr = 0;
        return 0;
    case EX_BREAK:
        ti_val_drop(w->query->rval);  /* may be NULL */
        w->e->nr = 0;
        return 1;  /* success, but stop the loop */
    }
    return -1;  /* fail (or EX_RETURN), leave query->rval as-is */
}

int ti_forloop_no_iter(
        ti_query_t *query,
        cleri_node_t *UNUSED(vars_nd),
        cleri_node_t *UNUSED(code_nd),
        ex_t *e)
{
    ex_set(e, EX_TYPE_ERROR,
            "type `%s` is not iterable", ti_val_str(query->rval));
    return e->nr;
}

int ti_forloop_arr(
        ti_query_t *query,
        cleri_node_t *vars_nd,
        cleri_node_t *code_nd,
        ex_t *e)
{
    int nargs = 0;
    int lock_was_set;
    ti_varr_t *varr = (ti_varr_t *) query->rval;
    int64_t idx = 0;
    uint32_t idx0 = 0;
    uint32_t idx1 = 0;

    if (!varr->vec->n)
        return 0;

    nargs = ti_do_prepare_for_loop(query, vars_nd);
    if (nargs < 0)
        return ex_set_mem(e), e->nr;

    forloop__init_indices(nargs, vars_nd, &idx0, &idx1);

    lock_was_set = ti_val_ensure_lock(query->rval);

    for (vec_each(varr->vec, ti_val_t, v), ++idx)
    {
        int rc;
        ti_prop_t *prop;

        switch (nargs)
        {
        default:
        case 2:
            prop = (ti_prop_t *)VEC16_get(query->va16, idx0);
            ti_val_unsafe_gc_drop(prop->val);
            prop->val = (ti_val_t *) ti_vint_create(idx);
            if (!prop->val)
            {
                ex_set_mem(e);
                goto fail0;
            }
            /* fall through */
        case 1:
            prop = (ti_prop_t *)VEC16_get(query->va16, idx1);
            ti_incref(v);
            ti_val_unsafe_gc_drop(prop->val);
            prop->val = v;
            /* fall through */
        case 0:
            break;
        }

        query->rval = NULL;
        rc = ti_do_statement(query, code_nd, e);

        switch (rc)
        {
        case EX_SUCCESS:
            ti_val_unsafe_drop(query->rval);
            continue;
        case EX_CONTINUE:
            ti_val_drop(query->rval);  /* may be NULL */
            e->nr = 0;
            continue;
        case EX_BREAK:
            ti_val_drop(query->rval);  /* may be NULL */
            e->nr = 0;
            goto done;  /* success, but stop the loop */
        }
        goto fail0;  /* EX_RETURN must leave the value alone */
    }

done:
    query->rval = (ti_val_t *) ti_nil_get();

fail0:
    ti_val_unlock((ti_val_t *) varr, lock_was_set);
    ti_val_unsafe_drop((ti_val_t *) varr);
    return e->nr;
}

int ti_forloop_set(
        ti_query_t *query,
        cleri_node_t *vars_nd,
        cleri_node_t *code_nd,
        ex_t *e)
{
    int rc;
    int nargs = 0;
    int lock_was_set;
    ti_vset_t *vset = (ti_vset_t *)query->rval;

    if (!vset->imap->n)
        return 0;

    nargs = ti_do_prepare_for_loop(query, vars_nd);
    if (nargs < 0)
        return ex_set_mem(e), e->nr;

    lock_was_set = ti_val_ensure_lock(query->rval);

    forloop__walk_t w = {
            .nargs = nargs,
            .query = query,
            .code_nd = code_nd,
            .e = e,
    };
    forloop__init_indices(nargs, vars_nd, &w.idx0, &w.idx1);

    query->rval = NULL;

    rc = (query->change && ti_vset_has_relation(vset))
            ? imap_walk_cp(vset->imap,
                    (imap_cb) forloop__walk_set,
                    &w,
                    (imap_destroy_cb) ti_val_unsafe_drop)
            : imap_walk(vset->imap, (imap_cb) forloop__walk_set, &w);

    if (rc >= 0)
        query->rval = (ti_val_t *)ti_nil_get();
    else if (!e->nr)
        ex_set_mem(e);

    ti_val_unlock((ti_val_t *)vset, lock_was_set);
    ti_val_unsafe_drop((ti_val_t *)vset);
    return e->nr;
}

int ti_forloop_dict(
        ti_query_t *query,
        cleri_node_t *vars_nd,
        cleri_node_t *code_nd,
        ex_t *e)
{
    int rc;
    int nargs = 0;
    int lock_was_set;
    ti_dict_t *dict = (ti_dict_t *)query->rval;

    if (!ti_dict_n(dict))
        return 0;

    nargs = ti_do_prepare_for_loop(query, vars_nd);
    if (nargs < 0)
        return ex_set_mem(e), e->nr;

    lock_was_set = ti_val_ensure_lock(query->rval);

    forloop__walk_t w = {
            .nargs = nargs,
            .query = query,
            .code_nd = code_nd,
            .e = e,
    };
    forloop__init_indices(nargs, vars_nd, &w.idx0, &w.idx1);

    query->rval = NULL;

    /* one argument is guaranteed;
     * as the key is not lightweight for a dict, check if needed */
    rc = langdef_hasprop(code_nd,
                         vars_nd->children->str,
                         vars_nd->children->len)
        ? ti_dict_items(dict, (ti_dict_item_cb) forloop__walk_dict_items, &w)
        : ti_dict_walk(dict, (ti_dict_cb) forloop__walk_dict_values, &w);

    if (rc >= 0)
        query->rval = (ti_val_t *)ti_nil_get();
    else if (!e->nr)
        ex_set_mem(e);

    ti_val_unlock((ti_val_t *)dict, lock_was_set);
    ti_val_unsafe_drop((ti_val_t *)dict);
    return e->nr;
}

int ti_forloop_thing(
        ti_query_t *query,
        cleri_node_t *vars_nd,
        cleri_node_t *code_nd,
        ex_t *e)
{
    int nargs = 0;
    int lock_was_set;
    ti_thing_t *thing = (ti_thing_t *)query->rval;

    if (!ti_thing_len(thing))
        return 0;

    nargs = ti_do_prepare_for_loop(query, vars_nd);
    if (nargs < 0)
        return ex_set_mem(e), e->nr;

    lock_was_set = ti_val_ensure_lock(query->rval);

    if (!ti_thing_is_object(thing))
    {
        ti_name_t *name = thing->via.type->idname;
        ti_val_t *val;
        if (name)
        {
            int rc;
            query->rval = NULL;
            if (!(val = ti_thing_get_weak_id(thing)))
                goto fail0;

            forloop__set_prop(nargs, query, vars_nd, name, val);

            rc = ti_do_statement(query, code_nd, e);
            switch (rc)
            {
            case EX_SUCCESS:
                ti_val_unsafe_drop(query->rval);
                break;
            case EX_CONTINUE:
                ti_val_drop(query->rval);  /* may be NULL */
                e->nr = 0;
                break;
            case EX_BREAK:
                ti_val_drop(query->rval);  /* may be NULL */
                e->nr = 0;
                goto done;  /* success, but stop the loop */
            default:
                goto fail0;  /* EX_RETURN must leave the value alone */
            }
        }
        for (thing_t_each(thing, name, val))
        {
            int rc;
            query->rval = NULL;
            forloop__set_prop(nargs, query, vars_nd, name, val);

            rc = ti_do_statement(query, code_nd, e);
            switch (rc)
            {
            case EX_SUCCESS:
                ti_val_unsafe_drop(query->rval);
                continue;
            case EX_CONTINUE:
                ti_val_drop(query->rval);  /* may be NULL */
                e->nr = 0;
                continue;
            case EX_BREAK:
                ti_val_drop(query->rval);  /* may be NULL */
                e->nr = 0;
                goto done;  /* success, but stop the loop */
            }
            goto fail0;  /* EX_RETURN must leave the value alone */
        }
        goto done;
    }

    if (ti_thing_is_dict(thing))
    {
        forloop__walk_t w = {
                .nargs = nargs,
                .query = query,
                .code_nd = code_nd,
                .e = e,
        };
        forloop__init_indices(nargs, vars_nd, &w.idx0, &w.idx1);

        if (smap_values(
                thing->items.smap,
                (smap_val_cb) forloop__walk_thing,
                &w) >= 0)
            goto done;
        goto fail0;
    }

    for (vec16_each(thing->items.props, ti_prop_t, p))
    {
        int rc;
        forloop__set_prop(nargs, query, vars_nd, p->name, p->val);

        query->rval = NULL;
        rc = ti_do_statement(query, code_nd, e);
        switch (rc)
        {
        case EX_SUCCESS:
            ti_val_unsafe_drop(query->rval);
            continue;
        case EX_CONTINUE:
            ti_val_drop(query->rval);  /* may be NULL */
            e->nr = 0;
            continue;
        case EX_BREAK:
            ti_val_drop(query->rval);  /* may be NULL */
            e->nr = 0;
            goto done;  /* success, but stop the loop */
        }
        goto fail0;  /* EX_RETURN must leave the value alone */
    }

done:
    query->rval = (ti_val_t *)ti_nil_get();

fail0:
    ti_val_unlock((ti_val_t *)thing, lock_was_set);
    ti_val_unsafe_drop((ti_val_t *)thing);
    return e->nr;
}
