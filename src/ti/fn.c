#include <ti/fn/fn.h>

int fn_arg_str_err(
        const char *name,
        const char *doc,
        int argn,
        ti_val_t *val,
        ex_t *e)
{
    ex_set(e, EX_TYPE_ERROR,
        "function `%s` expects argument %d to be of "
        "type `"TI_VAL_STR_S"` but got type `%s` instead%s",
        name, argn, ti_val_str(val), doc);
    return e->nr;
}

int fn_arg_int_err(
        const char *name,
        const char *doc,
        int argn,
        ti_val_t *val,
        ex_t *e)
{
    ex_set(e, EX_TYPE_ERROR,
        "function `%s` expects argument %d to be of "
        "type `"TI_VAL_INT_S"` but got type `%s` instead%s",
        name, argn, ti_val_str(val), doc);
    return e->nr;
}

int fn_arg_bool_err(
        const char *name,
        const char *doc,
        int argn,
        ti_val_t *val,
        ex_t *e)
{
    ex_set(e, EX_TYPE_ERROR,
        "function `%s` expects argument %d to be of "
        "type `"TI_VAL_BOOL_S"` but got type `%s` instead%s",
        name, argn, ti_val_str(val), doc);
    return e->nr;
}

int fn_pack(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    assert(fn_get_nargs(nd) == 1);
    ti_raw_t *raw;
    msgpack_sbuffer buffer;
    ti_vp_t vp = {
            .query=query,
            .size_limit=ti.cfg->result_size_limit,
    };

    if (ti_do_statement(query, nd->children, e) ||
        ti_val_is_mpdata(query->rval))
        return e->nr;

    if (mp_sbuffer_alloc_init(
            &buffer,
            ti_val_alloc_size(query->rval),
            sizeof(ti_raw_t)))
    {
        ex_set_mem(e);
        return e->nr;
    }

    msgpack_packer_init(&vp.pk, &buffer, msgpack_sbuffer_write);

    if (ti_val_to_client_pk(
            query->rval,
            &vp,
            (int) query->qbind.deep,
            (int) query->flags & TI_FLAGS_NO_IDS))
    {
        if (buffer.size > vp.size_limit)
            ex_set(e, EX_RESULT_TOO_LARGE,
                    "too much data to pack; "
                    "try to use a lower `deep` value and/or `wrap` things to "
                    "reduce the data size"DOC_THING_WRAP);
        else
            ex_set_mem(e);
        msgpack_sbuffer_destroy(&buffer);
        return e->nr;
    }
    ti_val_unsafe_drop(query->rval);
    raw = (ti_raw_t *)buffer.data;
    ti_raw_init(raw, TI_VAL_MPDATA, buffer.size);
    query->rval = (ti_val_t *)raw;
    return e->nr;
}
