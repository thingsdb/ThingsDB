#include <ti/fn/fn.h>

static int session__enable(ti_query_t *query, ex_t *e)
{
    ti_task_t *task = ti_task_get_task(query->change, ti.thing0);
    if (!task)
    {
        ex_set_mem(e);
        return e->nr;
    }
    for (vec_each(ti.users, ti_user_t, user))
        ti_uuid_set(&user->uuid);

    for (vec_each(ti.collections->vec, ti_collection_t, collection))
        ti_uuid_set(&collection->uuid);

    ti_uuid_set(&ti.uuid);
    if (ti_task_add_enable_sessions(task))
    {
        ti_uuid_unset(&ti.uuid);
        ex_set_mem(e);
        return e->nr;
    }
    ti_flag_set(TI_FLAG_TI_CHANGED);
    return e->nr;
}

static int do__f_set_on_session(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    ti_task_t *task;
    ti_closure_t *closure;

    if (fn_not_thingsdb_or_collection_scope("set_on_session", query, e) ||
        fn_commit("set_on_session", query, e) ||
        fn_nargs("set_on_session", DOC_SET_ON_SESSION, 1, nargs, e) ||
        ti_do_statement(query, nd->children, e) ||
        fn_arg_closure_nil("set_on_session", DOC_SET_ON_SESSION, 1, query->rval, e))
        return e->nr;

    if (!ti_uuid_is_set(&ti.uuid))
    {
        if (query->collection)
        {
            ex_set(e, EX_OPERATION,
                "session sub-system is not enabled; "
                "enable it once in the @thingsdb scope "
                "using `set_on_session(nil);`");
            return e->nr;
        }
        if (session__enable(query, e))
            return e->nr;
    }

    if (ti_val_is_nil(query->rval))
    {
        if (query->collection)
        {
            ti_collection_t *collection = query->collection;
            if (!collection->on_session_cb)
                return e->nr;  /* nothing to do, val is nil */

            task = ti_task_get_task(query->change, collection->root);
            if (!task)
            {
                ex_set_mem(e);
                return e->nr;
            }
            ti_val_unsafe_drop((ti_val_t *) &collection->on_session_cb);
            closure = collection->on_session_cb = NULL;
            goto done;
        }

        if (!ti.on_session_cb)
            return e->nr;  /* nothing to do, val is nil */

        task = ti_task_get_task(query->change, ti.thing0);
        if (!task)
        {
            ex_set_mem(e);
            return e->nr;
        }
        ti_val_unsafe_drop((ti_val_t *) &ti.on_session_cb);
        closure = ti.on_session_cb = NULL;
        ti_flag_set(TI_FLAG_TI_CHANGED);
        goto done;
    }
    else
    {
        if (((ti_closure_t *)query->rval)->flags & TI_CLOSURE_FLAG_WSE)
        {
            ex_set(e, EX_VALUE_ERROR,
                "`on_session` closure callback must not have "
                "side effects (wse)");
            return e->nr;
        }
        if (((ti_closure_t *)query->rval)->vars->n)
        {
            ex_set(e, EX_VALUE_ERROR,
                "`on_session` closure callback must not accept parameters");
            return e->nr;
        }

        closure = (ti_closure_t *)query->rval;
        if (ti_closure_unbound(closure, e))
            return e->nr;

        if (query->collection)
        {
            ti_collection_t *collection = query->collection;
            task = ti_task_get_task(query->change, collection->root);
            if (!task)
            {
                ex_set_mem(e);
                return e->nr;
            }
            ti_val_drop((ti_val_t *) collection->on_session_cb);
            collection->on_session_cb = closure;
            goto set_nil;
        }
        task = ti_task_get_task(query->change, ti.thing0);
        if (!task)
        {
            ex_set_mem(e);
            return e->nr;
        }
        ti_val_drop((ti_val_t *) &ti.on_session_cb);
        ti.on_session_cb = closure;
        ti_flag_set(TI_FLAG_TI_CHANGED);
    }

set_nil:
    query->rval = (ti_val_t *)ti_nil_get();
done:
    if (ti_task_add_set_on_session(task, closure))
    {
        ti_panic("failed to create task for on_session callback");
        ex_set_mem(e);
        return e->nr;
    }
    return e->nr;
}
