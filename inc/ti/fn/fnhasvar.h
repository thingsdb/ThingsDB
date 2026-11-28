#include <ti/fn/fn.h>

static int do__f_has_var(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    _Bool has_var = false;
    ti_name_t *needle;

    if (fn_not_collection_scope("has_var", query, e) ||
        fn_nargs("has_var", DOC_HAS_VAR, 1, nargs, e) ||
        ti_do_statement(query, nd->children, e) ||
        fn_arg_str("has_var", DOC_HAS_VAR, 1, query->rval, e))
        return e->nr;

    needle = ti_names_weak_from_raw((ti_raw_t *) query->rval);
    if (needle) for (vec_each(query->vars, ti_prop_t, prop))
    {
        if (prop->name == needle)
        {
            has_var = true;
            break;
        }
    }
    ti_val_unsafe_drop(query->rval);
    query->rval = (ti_val_t *) ti_vbool_get(has_var);

    return e->nr;
}
