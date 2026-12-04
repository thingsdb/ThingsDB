#include <ti/fn/fn.h>

static int do__f_history_enabled(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    _Bool history_enabled;
    uint64_t scope_id;
    vec_t **access_;

    if (fn_nargs_max("history_enabled", DOC_HISTORY_ENABLED, 1, nargs, e) ||
        fn_not_thingsdb_or_collection_scope("history_enabled", query, e))
        return e->nr;

    if (nargs == 0)
    {
        history_enabled = !!(*ti_query_commits(query));
        query->rval = (ti_val_t *)ti_vbool_get(history_enabled);
        return e->nr;
    }

    if (~query->qbind.flags & TI_QBIND_FLAG_THINGSDB)
    {
        ex_set(e, EX_FORBIDDEN,
            "function `history_enabled` can only be used in the `%s` scope "
            "without arguments; "
            "you might want to query the `@thingsdb` scope?"DOC_SCOPES,
            ti_query_scope_name(query));
        return e->nr;
    }

    if (ti_do_statement(query, nd->children, e) ||
        fn_arg_str("history_enabled", DOC_HISTORY_ENABLED, 1, query->rval, e))
        return e->nr;

    access_ = ti_val_get_access(query->rval, e, &scope_id);
    if (e->nr || ti_access_check_err(*access_, query->user, TI_AUTH_QUERY, e))
        return e->nr;

    if (scope_id == TI_SCOPE_THINGSDB)
        history_enabled = !!ti.commits;
    else
    {
        ti_collection_t * c = ti_collections_get_by_id(scope_id);
        history_enabled = c && !!c->commits;
    }

    ti_val_unsafe_drop(query->rval);
    query->rval = (ti_val_t *)ti_vbool_get(history_enabled);
    return e->nr;
}




