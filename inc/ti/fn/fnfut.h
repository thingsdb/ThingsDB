#include <ti/fn/fn.h>

static int do__f_fut(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    cleri_node_t *child = nd->children;
    ti_future_t *fut;
    ti_module_t *module;
    ti_closure_t *closure;
    ti_varr_t *varr = NULL;
    size_t num_args;

    if (fn_nargs_range("fut", DOC_FUT, 1, 2, nargs, e))
        return e->nr;

    if (ti.futures_count >= TI_MAX_FUTURE_COUNT)
    {
        ex_set(e, EX_MAX_QUOTA,
                "maximum number of active futures (%u) is reached",
                TI_MAX_FUTURE_COUNT);
        return e->nr;
    }

    if (ti_do_statement(query, child, e) ||
        fn_arg_closure("fut", DOC_FUT, 1, query->rval, e))
        return e->nr;

    closure = (ti_closure_t *)query->rval;
    num_args = closure->vars->n;
    query->rval = NULL;

    if (ti_closure_unbound(closure, e) ||
        ti_closure_inc_future(closure, e))
        goto fail1;

    if (nargs == 2)
    {
        if (ti_do_statement(query, child->next->next, e) ||
            fn_arg_array("fut", DOC_FUT, 2, query->rval, e))
            goto fail2;
        varr = (ti_varr_t *)query->rval;
        query->rval = NULL;
        num_args = ((ti_closure_t *)query->rval)->vars->n;
    }
    else
        num_args = 0;

    if (num_args != closure->vars->n)
    {
        if (varr)
            ex_set(e, EX_NUM_ARGUMENTS,
                    "closure expects %u argument%s, "
                    "got %zu in the provided list",
                    closure->vars->n,
                    closure->vars->n == 1 ? "" : "s",
                    num_args);
        else
            ex_set(e, EX_NUM_ARGUMENTS,
                    "closure expects %u argument%s, "
                    "but no list of arguments was provided",
                    closure->vars->n,
                    closure->vars->n == 1 ? "" : "s");
        goto fail2;
    }

    module = ti_async_get_module();
    if (varr && varr->ref == 1)
    {
        fut = ti_future_create(query, module, 0, 0, TI_MODULE_DEFAULT_LOAD);
        if (!fut)
        {
            ex_set_mem(e);
            goto fail2;
        }
        /* Steal the vec to avoid reallocating */
        fut->args = varr->vec;
        free(varr);
        varr = NULL;
    }
    else
    {
        fut = ti_future_create(query, module, num_args, 0, TI_MODULE_DEFAULT_LOAD);
        if (!fut)
        {
            ex_set_mem(e);
            goto fail2;
        }
    }

    /*
     * We are will register this future so arguments must be set. In case
     * of a closure this means we might have empty arguments thus may
     * require an empty list of arguments.
     */
    if (!fut->args)
    {
        fut->args = vec_new(0);
        if (!fut->args)
        {
            ex_set_mem(e);
            goto fail3;
        }
    }
    else if (varr)
    {
        for (vec_each(varr->vec, ti_val_t, v))
        {
            VEC_push(fut->args, v);
            ti_incref(v);
        }
        ti_val_unsafe_drop((ti_val_t *)varr);
        varr = NULL;
    }

    fut->then = closure;
    if (ti_future_register(fut))
    {
        ex_set_mem(e);
        goto fail4;
    }

    query->rval = (ti_val_t *)fut;
    return e->nr;

fail4:
    closure = NULL;
fail3:
    ti_val_unsafe_drop((ti_val_t *)fut);
fail2:
    if (closure)
        ti_closure_dec_future(closure);
fail1:
    ti_val_drop((ti_val_t *)closure);
    ti_val_drop((ti_val_t *)varr);
    return e->nr;
}

