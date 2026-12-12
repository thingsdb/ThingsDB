#include <ti/fn/fn.h>


static int do__f_run(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    smap_t *procedures = ti_query_procedures(query);
    ti_procedure_t *procedure;
    ti_closure_t *closure;
    vec_t *args;
    size_t n;
    cleri_node_t *child = nd->children;    /* first in argument list */

    if (fn_not_thingsdb_or_collection_scope("run", query, e) ||
        fn_nargs_min("run", DOC_RUN_PROCEDURE, 1, nargs, e) ||
        ti_do_statement(query, child, e) ||
        fn_arg_str("run", DOC_RUN_PROCEDURE, 1, query->rval, e))
        return e->nr;

    procedure = ti_procedures_by_name(procedures, (ti_raw_t *)query->rval);
    if (!procedure)
        return ti_raw_err_not_found((ti_raw_t *)query->rval, "procedure", e);
    closure = procedure->closure;
    n = closure->vars->n;

    ti_val_unsafe_drop((ti_val_t *) query->rval);
    query->rval = NULL;
    ti_incref(closure);  /* take a reference */

    if (!n || !child->next || !child->next->next)
    {
        (void) ti_closure_call(closure, query, NULL, e);
        goto exit0;
    }
    child = child->next->next;
    if (!child->next || !child->next->next)
    {
        ti_val_t *arg;

        if (ti_do_statement(query, child, e))
            goto exit0;

        arg = query->rval;
        query->rval = NULL;

        if (ti_closure_call_one_arg(closure, query, arg, e) == 0)
            ti_closure_dec(closure, query);
        ti_val_unsafe_drop(arg);
        goto exit0;
    }

    args = vec_new(n);
    if (!args)
    {
        ex_set_mem(e);
        goto exit0;
    }

    do
    {
        --n;  // outside while so we do not go below zero
        if (ti_do_statement(query, child, e))
            goto fail1;

        VEC_push(args, query->rval);
        query->rval = NULL;
    }
    while (child->next && (child = child->next->next) && n);

    (void) ti_closure_call(closure, query, args, e);

fail1:
    vec_destroy(args, (vec_destroy_cb) ti_val_unsafe_drop);
exit0:
    ti_val_unsafe_drop((ti_val_t *)closure);
    return e->nr;
}
