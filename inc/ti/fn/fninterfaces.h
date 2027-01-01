#include <ti/fn/fn.h>

typedef struct
{
    _Bool include_builtins;
    _Bool include_root;
    _Bool include_types;
    _Bool include_wpo_types;
    _Bool include_wpo_names;
    _Bool include_enums;
    _Bool include_funcs;
    _Bool include_procedures;
    _Bool include_modules;
    ex_t *e;
} interfaces__walk_t;

static const uint8_t interfaces__schema = 1;

static int interfaces__option(
        ti_raw_t *key,
        ti_val_t *val,
        interfaces__walk_t *w)
{
    _Bool *dst;
    const char *opt;

    if (ti_raw_eq_strn(key, "include_builtins", 16))
    {
        dst = &w->include_builtins;
        opt = "include_builtins";
    }
    else if (ti_raw_eq_strn(key, "include_root", 12))
    {
        dst = &w->include_root;
        opt = "include_root";
    }
    else if (ti_raw_eq_strn(key, "include_types", 13))
    {
        dst = &w->include_types;
        opt = "include_types";
    }
    else if (ti_raw_eq_strn(key, "include_wpo_types", 17))
    {
        dst = &w->include_wpo_types;
        opt = "include_wpo_types";
    }
    else if (ti_raw_eq_strn(key, "include_wpo_names", 17))
    {
        dst = &w->include_wpo_names;
        opt = "include_wpo_names";
    }
    else if (ti_raw_eq_strn(key, "include_enums", 13))
    {
        dst = &w->include_enums;
        opt = "include_enums";
    }
    else if (ti_raw_eq_strn(key, "include_funcs", 18))
    {
        dst = &w->include_funcs;
        opt = "include_funcs";
    }
    else if (ti_raw_eq_strn(key, "include_procedures", 18))
    {
        dst = &w->include_procedures;
        opt = "include_procedures";
    }
    else if (ti_raw_eq_strn(key, "include_modules", 15))
    {
        dst = &w->include_modules;
        opt = "include_modules";
    }
    else
    {
        ex_set(w->e, EX_VALUE_ERROR,
            "invalid interfaces option `%.*s`"DOC_INTERFACES,
            key->n, key->data);
        return w->e->nr;
    }

    if (!ti_val_is_bool(val))
    {
        ex_set(w->e, EX_TYPE_ERROR,
                "expecting `%s` to be of "
                "type `"TI_VAL_BOOL_S"` but "
                "got type `%s` instead"DOC_INTERFACES,
                opt,
                ti_val_str(val));
        return w->e->nr;
    }

    *dst = VBOOL(val);
    return 0;
}

static int interfaces__keys(
        ti_raw_t *key,
        ti_val_t *val,
        msgpack_packer *pk)
{
    return -(
        mp_pack_strn(pk, key->data, key->n) ||
        mp_pack_str(pk, ti_val_str(val))
    );
}

static int interfaces__count_wpo(ti_type_t *type, size_t *wpo)
{
    if (ti_type_is_wrap_only(type))
        (*wpo)++;
    return 0;
}

static int interfaces__type(ti_type_t *type, msgpack_packer *pk)
{
    if (ti_type_is_wrap_only(type))
        return 0;
    return -(
        mp_pack_strn(pk, type->rname->data, type->rname->n) ||
        ti_type_interface(type, pk)
    );
}

static int interfaces__wpo_type(ti_type_t *type, msgpack_packer *pk)
{
    if (!ti_type_is_wrap_only(type))
        return 0;
    return -(
        mp_pack_strn(pk, type->rname->data, type->rname->n) ||
        ti_type_interface(type, pk)
    );
}

static int interfaces__wpo_name(ti_type_t *type, msgpack_packer *pk)
{
    if (!ti_type_is_wrap_only(type))
        return 0;
    return mp_pack_strn(pk, type->rname->data, type->rname->n);
}

static int interfaces__enum(ti_enum_t *enum_, msgpack_packer *pk)
{
    return -(
        mp_pack_strn(pk, enum_->rname->data, enum_->rname->n) ||
        ti_enum_interface(enum_, pk)
    );
}

static int interfaces__func(ti_procedure_t *func, msgpack_packer *pk)
{
    return -(
        mp_pack_strn(pk, func->name->str, func->name->n) ||
        ti_procedure_interface(func, "func", pk)
    );
}

static int interfaces__procedure(ti_procedure_t *procedure, msgpack_packer *pk)
{
    return -(
        mp_pack_strn(pk, procedure->name->str, procedure->name->n) ||
        ti_procedure_interface(procedure, "procedure", pk)
    );
}

typedef struct
{
    size_t count;
    uint64_t scope_id;
    msgpack_packer *pk;
} interfaces__module_t;

static int interfaces__module_count(ti_module_t *module, interfaces__module_t *w)
{
    if (!module->scope_id || *module->scope_id == w->scope_id)
        w->count++;
    return 0;
}

static int interfaces__module(ti_module_t *module, interfaces__module_t *w)
{
    return -((!module->scope_id || *module->scope_id == w->scope_id) && (
        mp_pack_strn(w->pk, module->name->str, module->name->n) ||
        ti_module_interface(module, w->pk)
    ));
}

static int do__f_interfaces(ti_query_t *query, cleri_node_t *nd, ex_t *e)
{
    const int nargs = fn_get_nargs(nd);
    interfaces__walk_t o = {
        .include_root = false,
        .include_types = false,
        .include_wpo_types = false,
        .include_wpo_names = false,
        .include_enums = false,
        .include_funcs = false,
        .include_procedures = false,
        .include_modules = false,
        .include_builtins = false,
        .e = e,
    };
    ti_collection_t *collection = query->collection;  /* may be NULL */
    ti_raw_t *raw;
    msgpack_sbuffer buffer;
    msgpack_packer pk;
    size_t keys, wpo = 0;
    uint8_t scope_flag = TI_BUILTIN_SCOPE_COLLECTION;

    if (fn_nargs_max("interfaces", DOC_INTERFACES, 1, nargs, e))
        return e->nr;

    if (nargs == 1)
    {
        if (ti_do_statement(query, nd->children, e) ||
            fn_arg_thing("interfaces", DOC_INTERFACES, 1, query->rval, e))
            return e->nr;

        ti_thing_t *t = (ti_thing_t *)query->rval;
        if (ti_thing_walk(t, (ti_thing_item_cb) interfaces__option, &o))
            return e->nr;

        ti_val_unsafe_drop(query->rval);
        query->rval = NULL;
    }

    if (query->qbind.flags & TI_QBIND_FLAG_THINGSDB)
    {
        scope_flag = TI_BUILTIN_SCOPE_THINGSDB;
        o.include_root = false;
        o.include_types = false;
        o.include_wpo_types = false;
        o.include_wpo_names = false;
        o.include_enums = false;
        o.include_funcs = false;
    }
    else if (!collection)
    {
        scope_flag = TI_BUILTIN_SCOPE_NODE;
        o.include_root = false;
        o.include_types = false;
        o.include_wpo_types = false;
        o.include_wpo_names = false;
        o.include_enums = false;
        o.include_funcs = false;
        o.include_procedures = false;
    }

    keys = 3 + (
        o.include_root +
        o.include_types +
        o.include_wpo_types +
        o.include_wpo_names +
        o.include_enums +
        o.include_funcs +
        o.include_procedures +
        o.include_modules +
        o.include_builtins
    );

    if (o.include_types || o.include_wpo_types || o.include_wpo_names)
    {
        smap_t *smap = collection->types->smap;
        (void) smap_values(smap, (smap_val_cb) interfaces__count_wpo, &wpo);
    }

    mp_sbuffer_alloc_init(&buffer, sizeof(ti_raw_t), sizeof(ti_raw_t));
    msgpack_packer_init(&pk, &buffer, msgpack_sbuffer_write);

    if (msgpack_pack_map(&pk, keys) ||
        mp_pack_str(&pk, "schema") ||
        msgpack_pack_uint8(&pk, interfaces__schema) ||
        mp_pack_str(&pk, "version") ||
        mp_pack_str(&pk, TI_VERSION) ||
        mp_pack_str(&pk, "scope") ||
        ti_query_pack_scope(query, &pk))
        goto mem_error;

    /*****************************************
     * Pack Root
     *****************************************/
    if (o.include_root)
    {
        if (mp_pack_str(&pk, "root") ||
            msgpack_pack_map(&pk, 2))
            goto mem_error;

        ti_thing_t *root = collection->root;
        if (ti_thing_is_instance(root))
        {
            ti_raw_t *tpname = root->via.type->rname;
            if (mp_pack_str(&pk, "kind") ||
                mp_pack_str(&pk, "type") ||
                mp_pack_str(&pk, "name") ||
                mp_pack_strn(&pk, tpname->data, tpname->n))
                goto mem_error;
        }
        else if (ti_thing_o_is_restricted(root))
        {
            if (mp_pack_str(&pk, "kind") ||
                mp_pack_str(&pk, "thing") ||
                mp_pack_str(&pk, "type") ||
                ti_spec_pack_type(root->via.spec, collection, &pk))
                goto mem_error;
        }
        else
        {
            if (mp_pack_str(&pk, "kind") ||
                mp_pack_str(&pk, "thing") ||
                mp_pack_str(&pk, "keys") ||
                msgpack_pack_map(&pk, ti_thing_n(root)) ||
                ti_thing_walk(root, (ti_thing_item_cb) interfaces__keys, &pk))
                goto mem_error;
        }
    }

    /*****************************************
     * Pack Types
     *****************************************/
    if (o.include_types)
    {
        smap_t *smap = collection->types->smap;
        if (mp_pack_str(&pk, "types") ||
            msgpack_pack_map(&pk, smap->n - wpo) ||
            smap_values(smap, (smap_val_cb) interfaces__type, &pk))
            goto mem_error;
    }

    /*****************************************
     * Pack WPO Types
     *****************************************/
    if (o.include_wpo_types)
    {
        smap_t *smap = collection->types->smap;
        if (mp_pack_str(&pk, "wpo_types") ||
            msgpack_pack_map(&pk, wpo) ||
            smap_values(smap, (smap_val_cb) interfaces__wpo_type, &pk))
            goto mem_error;
    }

    /*****************************************
     * Pack WPO Names
     *****************************************/
    if (o.include_wpo_names)
    {
        smap_t *smap = collection->types->smap;
        if (mp_pack_str(&pk, "wpo_names") ||
            msgpack_pack_array(&pk, wpo) ||
            smap_values(smap, (smap_val_cb) interfaces__wpo_name, &pk))
            goto mem_error;
    }

    /*****************************************
     * Pack Enums
     *****************************************/
    if (o.include_enums)
    {
        smap_t *smap = collection->enums->smap;
        if (mp_pack_str(&pk, "enums") ||
            msgpack_pack_map(&pk, smap->n) ||
            smap_values(smap, (smap_val_cb) interfaces__enum, &pk))
            goto mem_error;
    }

    /*****************************************
     * Pack Funcs
     *****************************************/
    if (o.include_funcs)
    {
        smap_t *smap = collection->funcs;
        if (mp_pack_str(&pk, "funcs") ||
            msgpack_pack_map(&pk, smap->n) ||
            smap_values(smap, (smap_val_cb) interfaces__func, &pk))
            goto mem_error;
    }

    /*****************************************
     * Pack Procedures
     *****************************************/
    if (o.include_procedures)
    {
        smap_t *smap = collection ? collection->procedures : ti.procedures;
        if (mp_pack_str(&pk, "procedures") ||
            msgpack_pack_map(&pk, smap->n) ||
            smap_values(smap, (smap_val_cb) interfaces__procedure, &pk))
            goto mem_error;
    }

    /*****************************************
     * Pack Modules
     *****************************************/
    if (o.include_modules)
    {
        smap_t *smap = ti.modules;
        interfaces__module_t w = {
            .count = 0,
            .scope_id = ti_query_scope_id(query),
            .pk = &pk,

        };
        (void) smap_values(smap, (smap_val_cb) interfaces__module_count, &w);
        if (mp_pack_str(&pk, "modules") ||
            msgpack_pack_map(&pk, w.count) ||
            smap_values(smap, (smap_val_cb) interfaces__module, &w))
            goto mem_error;
    }

    /*****************************************
     * Pack Builtins
     *****************************************/
    if (o.include_builtins)
    {
        if (mp_pack_str(&pk, "builtins") ||
            msgpack_pack_map(&pk, 3))
            goto mem_error;

        if (mp_pack_str(&pk, "types") ||
            ti_builtin_types_pack(&pk))
            goto mem_error;

        if (mp_pack_str(&pk, "functions") ||
            ti_builtin_functions_pack(scope_flag, &pk))
            goto mem_error;

        if (mp_pack_str(&pk, "constants") ||
            ti_do_interface_pack(&pk))
            goto mem_error;

    }

    raw = (ti_raw_t *)buffer.data;
    ti_raw_init(raw, TI_VAL_MPDATA, buffer.size);

    query->rval = (ti_val_t *)raw;
    return e->nr;

mem_error:
    msgpack_sbuffer_destroy(&buffer);
    ex_set_mem(e);
    return e->nr;
}
