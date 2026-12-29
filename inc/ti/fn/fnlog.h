#include <ti/fn/fn.h>

static int do__f_log(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    int rc;
    ti_raw_t *data;

    if (fn_nargs("log", DOC_LOG, 1, nargs, e) ||
        ti_do_statement(query, nd->children, e) ||
        ti_val(query->rval)->to_str(&query->rval, e))
        return e->nr;

    data = (ti_raw_t *)query->rval;

    log_warning("Log (%.*s): %.*s",
            query->user->name->n,
            query->user->name->data,
            data->n,
            data->data);

    rc = ti_query_warn(query, data->data, data->n);
    if (rc)
        log_error("failed to write log");

    ti_val_unsafe_drop(query->rval);
    query->rval = (ti_val_t *)ti_nil_get();
    return e->nr;
}
