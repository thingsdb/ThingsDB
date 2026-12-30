#include <ti/fn/fn.h>

static int do__f_pack(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    if (fn_nargs("pack", DOC_PACK, 1, nargs, e))
        return e->nr;
    return fn_pack(query, nd, e);
}
