/*
 * ti/field.c
 */
#include <assert.h>
#include <doc.h>
#include <math.h>
#include <stdlib.h>
#include <ti.h>
#include <ti/closure.h>
#include <ti/collection.inline.h>
#include <ti/condition.h>
#include <ti/data.h>
#include <ti/dict.inline.h>
#include <ti/enum.h>
#include <ti/enum.inline.h>
#include <ti/enums.inline.h>
#include <ti/field.h>
#include <ti/gc.h>
#include <ti/method.h>
#include <ti/names.h>
#include <ti/nil.h>
#include <ti/query.h>
#include <ti/room.h>
#include <ti/spec.h>
#include <ti/spec.inline.h>
#include <ti/thing.inline.h>
#include <ti/types.inline.h>
#include <ti/val.inline.h>
#include <ti/varr.h>
#include <ti/vbool.h>
#include <ti/verror.h>
#include <ti/vfloat.h>
#include <ti/vint.h>
#include <ti/vset.h>
#include <ti/vtask.h>
#include <util/strx.h>

static int field__auto_convert(
        ti_val_t **val,
        ti_collection_t *collection,
        uint16_t spec,
        uint16_t nested_spec,
        ex_t *e);

static void field__remove_dep(ti_field_t *field)
{
    ti_type_t *type;
    uint32_t idx;
    uint16_t spec;

    spec = field->spec & TI_SPEC_MASK_NILLABLE;
    if (spec < TI_SPEC_ANY)
        goto decref_type;
    if (spec >= TI_ENUM_ID_FLAG)
        goto decref_enum;

    spec = field->nested_spec & TI_SPEC_MASK_NILLABLE;
    if (spec < TI_SPEC_ANY)
        goto decref_type;
    if (spec >= TI_ENUM_ID_FLAG)
        goto decref_enum;

    return;

decref_enum:
    spec &= TI_ENUM_ID_MASK;
    type = (ti_type_t *)ti_enums_by_id(
            field->type->types->collection->enums,
            spec);
    goto decref;

decref_type:
    type = ti_types_by_id(field->type->types, spec);
    if (type == field->type)
    {
        type->selfref--;
        return;  /* self references are not counted within dependencies */
    }
decref:
    idx = 0;
    for(vec_each(field->type->dependencies, ti_type_t, t), ++idx)
    {
        if (t == type)
        {
            vec_swap_remove(field->type->dependencies, idx);
            break;
        }
    }
    --type->refcount;
    return;
}

static inline _Bool field__maps_dict_keys(ti_field_t *t_field,
                                          ti_field_t *f_field)
{
    return (
        t_field->condition.key->spec == TI_SPEC_ANY ||
        f_field->condition.key->spec == t_field->condition.key->spec
    );
}

/* Used for detecting circular references between types */
static int field__dep_check(ti_type_t *dep, ti_type_t *type)
{
    for (vec_each(dep->fields, ti_field_t, field))
    {
        if (field->spec == type->type_id)
            return -1;

        if (field->spec < TI_SPEC_ANY &&
            field__dep_check(
                ti_types_by_id(field->type->types, field->spec),
                type)
        ) return -1;
    }
    return 0;
}

static int field__add_dep(ti_field_t *field)
{
    ti_type_t *type;
    uint16_t spec;

    spec = field->spec & TI_SPEC_MASK_NILLABLE;
    if (spec < TI_SPEC_ANY)
        goto incref_type;
    if (spec >= TI_ENUM_ID_FLAG)
        goto incref_enum;

    spec = field->nested_spec & TI_SPEC_MASK_NILLABLE;
    if (spec < TI_SPEC_ANY)
        goto incref_type;
    if (spec >= TI_ENUM_ID_FLAG)
        goto incref_enum;
    return 0;

incref_enum:
    spec &= TI_ENUM_ID_MASK;
    type = (ti_type_t *)ti_enums_by_id(
            field->type->types->collection->enums,
            spec);
    goto incref;

incref_type:
    type = ti_types_by_id(field->type->types, spec);
    if (type == field->type)
        /* self references are not counted within dependencies */
        return ++type->selfref, 0;

incref:
    if (vec_push(&field->type->dependencies, type))
        return -1;

    ++type->refcount;
    return 0;
}

static _Bool field__spec_is_ascii(
        ti_field_t *field,
        const char *str,
        size_t n,
        ex_t *e)
{
    if (!strx_is_asciin(str, n))
    {
        ex_set(e, EX_VALUE_ERROR,
                "invalid declaration for `%s` on type `%s`; "
                "type declarations must only contain valid ASCII characters"
                DOC_T_TYPE,
                field->name->str, field->type->name);
        return false;
    }
    return true;
}

#define field__cmp(__a, __na, __str) \
        strlen(__str) == __na && memcmp(__a, __str, __na) == 0

static ti_val_t *field__dval_nil(ti_field_t *UNUSED(field))
{
    return (ti_val_t *)ti_nil_get();
}

static ti_val_t *field__dval_arr(ti_field_t *UNUSED(field))
{
     return (ti_val_t *)ti_varr_create(0);
}

static ti_val_t *field__dval_dict(ti_field_t *UNUSED(field))
{
     return (ti_val_t *)ti_dict_create();
}

static ti_val_t *field__dval_set(ti_field_t *UNUSED(field))
{
    return (ti_val_t *)ti_vset_create();;
}

static ti_val_t *field__dval_thing(ti_field_t *field)
{
    return (ti_val_t *)ti_thing_o_create(
            0,      /* id */
            0,      /* initial size */
            field->type->types->collection);
}

static ti_val_t *field__dval_restricted(ti_field_t *field)
{
     ti_thing_t *thing = ti_thing_o_create(
            0,      /* id */
            0,      /* initial size */
            field->type->types->collection);
     if (thing)
         thing->via.spec = field->nested_spec;
     return (ti_val_t *)thing;
}

static ti_val_t *field__dval_str(ti_field_t *UNUSED(field))
{
    return ti_val_empty_str();
}

static ti_val_t *field__dval_bin(ti_field_t *UNUSED(field))
{
    return ti_val_empty_bin();
}

static ti_val_t *field__dval_int(ti_field_t *UNUSED(field))
{
    return (ti_val_t *)ti_vint_create(0);
}

static ti_val_t *field__dval_pint(ti_field_t *UNUSED(field))
{
    return (ti_val_t *)ti_vint_create(1);
}

static ti_val_t *field__dval_nint(ti_field_t *UNUSED(field))
{
    return (ti_val_t *)ti_vint_create(-1);
}

static ti_val_t *field__dval_float(ti_field_t *UNUSED(field))
{
    return (ti_val_t *)ti_vfloat_create(0.0);
}

static ti_val_t *field__dval_bool(ti_field_t *UNUSED(field))
{
    return (ti_val_t *)ti_vbool_get(false);
}

static ti_val_t *field__dval_uuid(ti_field_t *UNUSED(field))
{
    return (ti_val_t *)ti_uuid_new();
}

static ti_val_t *field__dval_template(ti_field_t *UNUSED(field))
{
    return ti_val_empty_template();
}

static ti_val_t *field__dval_regex(ti_field_t *UNUSED(field))
{
    return ti_val_default_re();
}

static ti_val_t *field__dval_closure(ti_field_t *UNUSED(field))
{
    return ti_val_default_closure();
}

static ti_val_t *field__dval_error(ti_field_t *UNUSED(field))
{
    return (ti_val_t *)ti_verror_from_code(TI_VERROR_DEF_CODE);
}

static ti_val_t *field__dval_room(ti_field_t *field)
{
    return (ti_val_t *)ti_room_create(0, field->type->types->collection);
}

static ti_val_t *field__dval_task(ti_field_t *UNUSED(field))
{
    return (ti_val_t *)ti_vtask_nil();
}

static ti_val_t *field__dval_datetime(ti_field_t *field)
{
    return (ti_val_t *)ti_datetime_from_u64(
            util_now_usec(),
            field->type->types->collection->tz);
}

static ti_val_t *field__dval_timeval(ti_field_t *field)
{
    return (ti_val_t *)ti_timeval_from_u64(
            util_now_usec(),
            field->type->types->collection->tz);
}

static ti_val_t *field__dval_type(ti_field_t *field)
{
    return ti_type_dval(ti_types_by_id(field->type->types, field->spec));
}

static ti_val_t *field__dval_enum(ti_field_t *field)
{
    return ti_enum_dval(ti_enums_by_id(
            field->type->types->collection->enums,
            field->spec & TI_ENUM_ID_MASK));
}

static inline void field__set_cb(ti_field_t *field, ti_field_dval_cb cb)
{
    if (!field->dval_cb)
        field->dval_cb = cb;
}

/*
 * The following `enum` and `asso_values` are generated using `gperf` and
 * the utility `pcregrep` to generate the input.
 *
 * Command:
 *
 *    pcre2grep -o1 '\.name\=\"([\w\{\}\[\]]+)' field.c | gperf -E -k '*,1,$' -m 200
 */
enum
{
    TOTAL_KEYWORDS = 29,
    MIN_WORD_LENGTH = 2,
    MAX_WORD_LENGTH = 8,
    MIN_HASH_VALUE = 2,
    MAX_HASH_VALUE = 30
};

static inline unsigned int field__hash(
        register const char *s,
        register size_t n)
{
    static unsigned short asso_values[] =
    {
        31, 31, 31, 31, 31, 31, 31, 31, 31, 31,
        31, 31, 31, 31, 31, 31, 31, 31, 31, 31,
        31, 31, 31, 31, 31, 31, 31, 31, 31, 31,
        31, 31, 31, 31, 31, 31, 31, 31, 31, 31,
        31, 31, 31, 31, 31, 31, 31, 31, 31, 31,
        31, 31, 31, 31, 31, 31,  3, 31, 31, 31,
        31, 31, 31, 31, 31, 31, 31, 31, 31, 31,
        31, 31, 31, 31, 31, 31, 31, 31, 31, 31,
        31, 31, 31, 31, 31, 31, 31, 31, 31, 31,
        31, 14, 31, 13, 31, 31, 31,  0, 10,  8,
        4,  1, 23,  8,  9,  3, 31, 15,  0,  6,
        1,  0,  9, 31,  0,  2,  0,  0,  3, 13,
        7,  9, 31,  0, 31,  0, 31, 31, 31, 31,
        31, 31, 31, 31, 31, 31, 31, 31, 31, 31,
        31, 31, 31, 31, 31, 31, 31, 31, 31, 31,
        31, 31, 31, 31, 31, 31, 31, 31, 31, 31,
        31, 31, 31, 31, 31, 31, 31, 31, 31, 31,
        31, 31, 31, 31, 31, 31, 31, 31, 31, 31,
        31, 31, 31, 31, 31, 31, 31, 31, 31, 31,
        31, 31, 31, 31, 31, 31, 31, 31, 31, 31,
        31, 31, 31, 31, 31, 31, 31, 31, 31, 31,
        31, 31, 31, 31, 31, 31, 31, 31, 31, 31,
        31, 31, 31, 31, 31, 31, 31, 31, 31, 31,
        31, 31, 31, 31, 31, 31, 31, 31, 31, 31,
        31, 31, 31, 31, 31, 31, 31, 31, 31, 31,
        31, 31, 31, 31, 31, 31
    };

    register unsigned int hval = n;

    switch (hval)
    {
        default:
            hval += asso_values[(unsigned char)s[7]];
            /*fall through*/
        case 7:
            hval += asso_values[(unsigned char)s[6]];
            /*fall through*/
        case 6:
            hval += asso_values[(unsigned char)s[5]];
            /*fall through*/
        case 5:
            hval += asso_values[(unsigned char)s[4]];
            /*fall through*/
        case 4:
            hval += asso_values[(unsigned char)s[3]];
            /*fall through*/
        case 3:
            hval += asso_values[(unsigned char)s[2]];
            /*fall through*/
        case 2:
            hval += asso_values[(unsigned char)s[1]];
            /*fall through*/
        case 1:
            hval += asso_values[(unsigned char)s[0]];
            break;
    }
    return hval;
}

ti_field_map_t field__mapping[TOTAL_KEYWORDS] = {
    {.name="any",       .spec=TI_SPEC_ANY,      .dval_cb=field__dval_nil},
    {.name="thing",     .spec=TI_SPEC_OBJECT,   .dval_cb=field__dval_thing},
    {.name="raw",       .spec=TI_SPEC_RAW,      .dval_cb=field__dval_str},
    {.name="str",       .spec=TI_SPEC_STR,      .dval_cb=field__dval_str},
    {.name="utf8",      .spec=TI_SPEC_UTF8,     .dval_cb=field__dval_str},
    {.name="bytes",     .spec=TI_SPEC_BYTES,    .dval_cb=field__dval_bin},
    {.name="int",       .spec=TI_SPEC_INT,      .dval_cb=field__dval_int},
    {.name="uint",      .spec=TI_SPEC_UINT,     .dval_cb=field__dval_int},
    {.name="pint",      .spec=TI_SPEC_PINT,     .dval_cb=field__dval_pint},
    {.name="nint",      .spec=TI_SPEC_NINT,     .dval_cb=field__dval_nint},
    {.name="float",     .spec=TI_SPEC_FLOAT,    .dval_cb=field__dval_float},
    {.name="number",    .spec=TI_SPEC_NUMBER,   .dval_cb=field__dval_int},
    {.name="bool",      .spec=TI_SPEC_BOOL,     .dval_cb=field__dval_bool},
    {.name="uuid",      .spec=TI_SPEC_UUID,     .dval_cb=field__dval_uuid},
    {.name="template",  .spec=TI_SPEC_TEMPLATE, .dval_cb=field__dval_template},
    {.name="[]",        .spec=TI_SPEC_ARR,      .dval_cb=field__dval_arr},
    {.name="{}",        .spec=TI_SPEC_SET,      .dval_cb=field__dval_set},
    {.name="dict",      .spec=TI_SPEC_DICT,     .dval_cb=field__dval_dict},
    {.name="datetime",  .spec=TI_SPEC_DATETIME, .dval_cb=field__dval_datetime},
    {.name="timeval",   .spec=TI_SPEC_TIMEVAL,  .dval_cb=field__dval_timeval},
    {.name="regex",     .spec=TI_SPEC_REGEX,    .dval_cb=field__dval_regex},
    {.name="closure",   .spec=TI_SPEC_CLOSURE,  .dval_cb=field__dval_closure},
    {.name="error",     .spec=TI_SPEC_ERROR,    .dval_cb=field__dval_error},
    {.name="room",      .spec=TI_SPEC_ROOM,     .dval_cb=field__dval_room},
    {.name="task",      .spec=TI_SPEC_TASK,     .dval_cb=field__dval_task},
    {.name="email",     .spec=TI_SPEC_EMAIL,    .dval_cb=field__dval_str},
    {.name="url",       .spec=TI_SPEC_URL,      .dval_cb=field__dval_str},
    {.name="tel",       .spec=TI_SPEC_TEL,      .dval_cb=field__dval_str},
    {.name="enum",      .spec=TI_SPEC_ENUM,     .dval_cb=field__dval_nil},
};

static ti_field_map_t *field__map[MAX_HASH_VALUE+1];

/*
 * Initializes ThingsDB function mapping.
 *
 * Note: must be called exactly once when starting ThingsDB.
 */
void ti_field_init(void)
{
    for (size_t i = 0, n = TOTAL_KEYWORDS; i < n; ++i)
    {
        uint32_t key;
        ti_field_map_t *fmap = &field__mapping[i];

        fmap->n = strlen(fmap->name);
        key = field__hash(fmap->name, fmap->n);

        assert(field__map[key] == NULL);
        assert(key <= MAX_HASH_VALUE);

        field__map[key] = fmap;
    }
}

ti_field_map_t *ti_field_map_by_strn(const char *s, size_t n)
{
    register uint32_t key = field__hash(s, n);
    ti_field_map_t *fmap = key <= MAX_HASH_VALUE
            ? field__map[key] : NULL;
    return fmap && memcmp(s, fmap->name, n) == 0 ? fmap : NULL;
}

ti_field_map_t *ti_field_map_by_spec(const uint16_t spec)
{
    if (spec < TI_SPEC_ANY || spec >= TI_SPEC_ANY + TOTAL_KEYWORDS)
        return NULL;
    return &field__mapping[spec-TI_SPEC_ANY];
}

static int field__init(ti_field_t *field, ex_t *e)
{
    const char *str = (const char *)field->spec_raw->data;
    size_t n = field->spec_raw->n;
    uint16_t *spec = &field->spec;
    ti_field_map_t *fmap;

    field->flags = 0;
    field->spec = 0;
    field->nested_spec = 0;
    field->dval_cb = NULL;
    field->condition.none = NULL;

    if (!n)
    {
        ex_set(e, EX_VALUE_ERROR,
                "invalid declaration for `%s` on type `%s`; "
                "type declarations must not be empty"DOC_T_TYPE,
                field->name->str, field->type->name);
        return e->nr;
    }

    if (ti_raw_is_mpdata(field->spec_raw))
        return ti_condition_init_type(field, e);

    do
    {
        /* WARNING: do not forget to update types.c when modifying the flags in
         * this code; (types__spec_flags_pos)
         * WARNING: never implement | as a flag or start of definition, this
         * is used to read closures (methods) when storing nested types for
         * wrap-only types. (see as example condition.c)
         */
        switch(*str)
        {
        case '&':
            if (field->flags & TI_FIELD_FLAG_SAME_DEEP)
                goto duplicate_flag;
            field->flags |= TI_FIELD_FLAG_SAME_DEEP;
            break;
        case '-':
            if (field->flags & TI_FIELD_FLAG_MIN_DEEP)
                goto duplicate_flag;
            field->flags |= TI_FIELD_FLAG_MIN_DEEP;
            break;
        case '+':
            if (field->flags & TI_FIELD_FLAG_MAX_DEEP)
                goto duplicate_flag;
            field->flags |= TI_FIELD_FLAG_MAX_DEEP;
            break;
        case '^':
            if (field->flags & TI_FIELD_FLAG_NO_IDS)
                goto duplicate_flag;
            field->flags |= TI_FIELD_FLAG_NO_IDS;
            break;
        case '*':
            if (field->flags & TI_FIELD_FLAG_ENAME)
                goto duplicate_flag;
            field->flags |= TI_FIELD_FLAG_ENAME;
            break;
        case '?':
            if (field->flags & TI_FIELD_FLAG_SKIP_NIL)
                goto duplicate_flag;
            field->flags |= TI_FIELD_FLAG_SKIP_NIL;
            break;
        case '!':
            if (field->flags & TI_FIELD_FLAG_SKIP_FALSE)
                goto duplicate_flag;
            field->flags |= TI_FIELD_FLAG_SKIP_FALSE;
            break;
        /* Read warnings above before adding new flags */
        default:
            goto done_flags;
        }
        ++str;
    }
    while (--n);

    ex_set(e, EX_VALUE_ERROR,
            "invalid declaration for `%s` on type `%s`; "
            "missing declaration after flags"DOC_T_TYPE,
            field->name->str, field->type->name);
    return e->nr;

done_flags:
    switch (field->flags & TI_FIELD_MIN_MAX)
    {
    case TI_FIELD_MIN_MAX:
        ex_set(e, EX_VALUE_ERROR,
                "invalid declaration for `%s` on type `%s`; "
                "conflicting flags `-` and `+`"DOC_T_TYPE,
                field->name->str, field->type->name);
        return e->nr;
    case 0:
        field->flags |= TI_FIELD_FLAG_DEEP;  /* most common, first check */
    }

    if (n >= 4 && memcmp(str+n-4, "(ro)", 4) == 0)
    {
        n-=4;
        field->flags |= TI_FIELD_FLAG_RO;
    }

    if (str[n-1] == '?')
    {
        field->spec |= TI_SPEC_NILLABLE;
        field__set_cb(field, field__dval_nil);
        if (!--n)
            goto invalid;
    }

    if (*str == '[')
    {
        if (str[n-1] != ']')
            goto invalid;
        field->spec |= TI_SPEC_ARR;
        field__set_cb(field, field__dval_arr);
    }
    else if (*str == '{')
    {
        if (str[n-1] != '}')
            goto invalid;
        field->spec |= TI_SPEC_SET;
        field__set_cb(field, field__dval_set);
    }
    else if (n >= 6 && memcmp(str, "dict<", 5) == 0)
    {
        if (str[n-1] != '>')
            goto invalid;
        field->spec |= TI_SPEC_DICT;
        field__set_cb(field, field__dval_dict);
        str += 4;
        n -= 4;
        int klen = ti_condition_field_key_init(field, str, n, e);
        if (klen < 0)
            return e->nr;  /* error message is ensured */
        str += klen;
        n -= klen;
    }
    else if (n >= 7 && memcmp(str, "thing<", 6) == 0)
    {
        if (str[n-1] != '>')
            goto invalid;
        field->spec |= TI_SPEC_OBJECT;
        field__set_cb(field, field__dval_restricted);
        str += 5;
        n -= 5;
    }
    else
    {
        field->nested_spec = TI_SPEC_ANY;  /* must default to any */
        goto skip_nesting;
    }

    /* continue array or set definition */

    if (!(n -= 2))
    {
        field->nested_spec = TI_SPEC_ANY;  /* must default to any */
        return 0;  /* dval_cb is set to nil, array, set or restricted */
    }

    spec = &field->nested_spec;
    ++str;

    if (str[n-1] == '?')
    {
        *spec |= TI_SPEC_NILLABLE;
        if (!--n)
            goto invalid;
    }

    if (*str == '/')
    {
        ex_set(e, EX_VALUE_ERROR,
            "invalid declaration for `%s` on type `%s`; "
            "nested pattern conditions are not allowed"
            DOC_T_TYPE, field->name->str, field->type->name);
        return e->nr;
    }

    if (str[n-1] == '>')
    {
        ex_set(e, EX_VALUE_ERROR,
            "invalid declaration for `%s` on type `%s`; "
            "nested value restrictions are not allowed"
            DOC_T_TYPE, field->name->str, field->type->name);
        return e->nr;
    }

    if (n == 4 && memcmp(str, "dict", 4) == 0)
    {
        ex_set(e, EX_VALUE_ERROR,
            "invalid declaration for `%s` on type `%s`; "
            "nested dict declarations are not allowed"
            DOC_T_TYPE, field->name->str, field->type->name);
        return e->nr;
    }

skip_nesting:

    assert(n);

    switch (*str)
    {
    case '[':
        ex_set(e, EX_VALUE_ERROR,
            "invalid declaration for `%s` on type `%s`; "
            "unexpected `[`; nested array declarations are not allowed"
            DOC_T_TYPE, field->name->str, field->type->name);
        return e->nr;
    case '{':
        ex_set(e, EX_VALUE_ERROR,
            "invalid declaration for `%s` on type `%s`; "
            "unexpected `{`; nested set declarations are not allowed"
            DOC_T_TYPE, field->name->str, field->type->name);
        return e->nr;
    case '/':
        return ti_condition_field_re_init(field, str, n, e);
    }

    if (str[n-1] == '>')
        return ti_condition_field_info_init(field, str, n, e);

    fmap = ti_field_map_by_strn(str, n);
    if (fmap)
    {
        if (fmap->spec == TI_SPEC_ANY)
            *spec = TI_SPEC_ANY;  /* overwrite any */
        else
            *spec |= fmap->spec;  /* append all the rest */

        field__set_cb(field, fmap->dval_cb);
        goto found;
    }

    if (str[n-1] == '}')
    {
        /* possible enum with default */
        size_t m = 0;
        for (; m < n; m++)
        {
            if (str[m] == '{')
            {
                ti_enum_t *enum_ = ti_enums_by_strn(
                    field->type->types->collection->enums,
                    str,
                    m);

                m++;

                if (enum_)
                {
                    ti_member_t *member;

                    if (enum_->flags & TI_ENUM_FLAG_LOCK)
                    {
                        ex_set(e, EX_OPERATION,
                            "invalid declaration for `%s` on type `%s`; "
                            "cannot assign enum type `%s` while the "
                            "enum is in use"DOC_T_TYPE,
                            field->name->str, field->type->name,
                            enum_->name);

                        return e->nr;
                    }

                    if ((field->spec & TI_SPEC_MASK_NILLABLE) == TI_SPEC_ARR)
                    {
                        ex_set(e, EX_TYPE_ERROR,
                            "invalid declaration for `%s` on type `%s`; "
                            "type `"TI_VAL_LIST_S"` cannot contain "
                            "enum type `%s` with a default value"DOC_T_TYPE,
                            field->name->str, field->type->name,
                            enum_->name);
                        return e->nr;
                    }

                    if ((field->spec & TI_SPEC_MASK_NILLABLE) == TI_SPEC_SET)
                    {
                        ex_set(e, EX_TYPE_ERROR,
                            "invalid declaration for `%s` on type `%s`; "
                            "type `"TI_VAL_SET_S"` cannot contain "
                            "enum type `%s`"DOC_T_TYPE,
                            field->name->str, field->type->name,
                            enum_->name);
                        return e->nr;
                    }

                    if ((field->spec & TI_SPEC_MASK_NILLABLE) == TI_SPEC_DICT)
                    {
                        ex_set(e, EX_TYPE_ERROR,
                            "invalid declaration for `%s` on type `%s`; "
                            "type `"TI_VAL_DICT_S"` cannot contain "
                            "enum type `%s`"DOC_T_TYPE,
                            field->name->str, field->type->name,
                            enum_->name);
                        return e->nr;
                    }

                    if ((field->spec & TI_SPEC_MASK_NILLABLE) == TI_SPEC_OBJECT)
                    {
                        ex_set(e, EX_TYPE_ERROR,
                            "invalid declaration for `%s` on type `%s`; "
                            "type `"TI_VAL_THING_S"` cannot contain "
                            "enum type `%s` with a default value"DOC_T_TYPE,
                            field->name->str, field->type->name,
                            enum_->name);
                        return e->nr;
                    }

                    if (m == n-1)
                    {
                        ex_set(e, EX_TYPE_ERROR,
                            "invalid declaration for `%s` on type `%s`; "
                            "if you want the default enum member, remove "
                            "the curly brackets `{}` from the definition"
                            DOC_T_TYPE,
                            field->name->str, field->type->name);
                        return e->nr;
                    }

                    member = ti_enum_member_by_strn(enum_, str+m, n-m-1);
                    if (!member)
                    {
                        if (field__spec_is_ascii(field, str, n, e))
                            ex_set(e, EX_LOOKUP_ERROR,
                                "invalid declaration for `%s` on type `%s`; "
                                "cannot find member `%.*s` on "
                                "enum type `%s`"DOC_T_TYPE,
                                field->name->str, field->type->name,
                                (int) (n-m-1), str+m,
                                enum_->name);
                        return e->nr;
                    }

                    if (ti_condition_init_enum(field, member, e))
                        return e->nr;

                    *spec |= enum_->enum_id | TI_ENUM_ID_FLAG;

                    if (vec_push(&field->type->dependencies, enum_))
                    {
                        ex_set_mem(e);
                        return e->nr;
                    }

                    ++enum_->refcount;
                    goto found;
                }
                m--;
                break;
            }
        }
        if (field__spec_is_ascii(field, str, m, e))
        {
            ex_set(e, EX_TYPE_ERROR,
                    "invalid declaration for `%s` on type `%s`; "
                    "unknown type `%.*s` in declaration"DOC_T_TYPE,
                    field->name->str, field->type->name,
                    (int) m, str);
            return e->nr;
        }
        goto done;
    }

    if (field__cmp(str, n, field->type->name))
    {
        if (field->type->type_id == TI_SPEC_TYPE)
            goto found;  /* we must skip setting spec and selfref */

        *spec |= field->type->type_id;

        if (&field->spec == spec &&
            (~field->spec & TI_SPEC_NILLABLE) &&
            !ti_type_is_wrap_only(field->type))
            goto circular_dep;

        if (field->type->selfref == UINT8_MAX)
        {
            ex_set(e, EX_MAX_QUOTA,
                    "invalid declaration for `%s` on type `%s`; "
                    "maximum number of self references has been reached"
                    DOC_T_TYPE,
                    field->name->str, field->type->name);
            return e->nr;
        }

        /* dval must have been set, or type is wrap-only */
        ++field->type->selfref;
    }
    else
    {
        ti_type_t *dep = ti_types_by_strn(field->type->types, str, n);
        if (!dep)
        {
            ti_enum_t *enum_ = ti_enums_by_strn(
                    field->type->types->collection->enums,
                    str,
                    n);

            if (!enum_)
            {
                if (field__spec_is_ascii(field, str, n, e))
                    ex_set(e, EX_TYPE_ERROR,
                            "invalid declaration for `%s` on type `%s`; "
                            "unknown type `%.*s` in declaration"DOC_T_TYPE,
                            field->name->str, field->type->name,
                            (int) n, str);
                return e->nr;
            }

            /* assign the enum as dependency */
            dep = (ti_type_t *)enum_;

            if (enum_->flags & TI_ENUM_FLAG_LOCK)
            {
                ex_set(e, EX_OPERATION,
                    "invalid declaration for `%s` on type `%s`; "
                    "cannot assign enum type `%s` while the "
                    "enum is in use"DOC_T_TYPE,
                    field->name->str, field->type->name,
                    enum_->name);

                return e->nr;
            }

            if ((field->spec & TI_SPEC_MASK_NILLABLE) == TI_SPEC_SET)
            {
                ex_set(e, EX_TYPE_ERROR,
                    "invalid declaration for `%s` on type `%s`; "
                    "type `"TI_VAL_SET_S"` cannot contain "
                    "enum type `%s`"DOC_T_TYPE,
                    field->name->str, field->type->name,
                    enum_->name);
                return e->nr;
            }

            *spec |= enum_->enum_id | TI_ENUM_ID_FLAG;
            field__set_cb(field, field__dval_enum);
        }
        else
        {
            if (dep->flags & TI_TYPE_FLAG_LOCK)
            {
                ex_set(e, EX_OPERATION,
                    "invalid declaration for `%s` on type `%s`; "
                    "cannot assign type `%s` while the type is in use"
                    DOC_T_TYPE,
                    field->name->str, field->type->name,
                    dep->name);

                return e->nr;
            }

            *spec |= dep->type_id;
            field__set_cb(field, field__dval_type);

            if (&field->spec == spec && (~field->spec & TI_SPEC_NILLABLE))
            {
                if (field__dep_check(dep, field->type))
                    goto circular_dep;

                if (!ti_type_is_wrap_only(field->type) &&
                    ti_type_is_wrap_only(dep))
                {
                    ex_set(e, EX_TYPE_ERROR,
                        "invalid declaration for `%s` on type `%s`; "
                        "when depending on a type in wrap-only mode, both "
                        "types must have wrap-only mode enabled; either add "
                        "a `?` to make the dependency nillable or make `%s` a "
                        "wrap-only type as well"
                        DOC_T_TYPE,
                        field->name->str, field->type->name,
                        field->type->name);
                    return e->nr;
                }
            }
        }

        if (vec_push(&field->type->dependencies, dep))
        {
            ex_set_mem(e);
            return e->nr;
        }

        ++dep->refcount;
    }

found:
    if ((field->spec & TI_SPEC_MASK_NILLABLE) == TI_SPEC_DICT &&
        !field->condition.key &&
        ti_condition_field_key(field, TI_SPEC_ANY, e))
        return e->nr;

    if ((field->spec & TI_SPEC_MASK_NILLABLE) == TI_SPEC_SET)
    {
        if (field->nested_spec & TI_SPEC_NILLABLE)
           ex_set(e, EX_TYPE_ERROR,
               "invalid declaration for `%s` on type `%s`; "
               "type `"TI_VAL_SET_S"` cannot contain "
               "a nillable type"DOC_T_TYPE,
               field->name->str, field->type->name);
        else if (field->nested_spec > TI_SPEC_OBJECT)
            ex_set(e, EX_TYPE_ERROR,
                "invalid declaration for `%s` on type `%s`; "
                "type `"TI_VAL_SET_S"` cannot contain type `%s`"
                DOC_T_TYPE,
                field->name->str, field->type->name,
                ti_spec_approx_type_str(field->nested_spec));
        else if (field->nested_spec == TI_SPEC_OBJECT)
            field->nested_spec = TI_SPEC_ANY;
    }
done:
    if ((field->flags & TI_FIELD_FLAG_SKIP_NIL) && !(
        (field->spec & TI_SPEC_NILLABLE) ||
        (field->spec == TI_SPEC_ANY)))
    {
        ex_set(e, EX_TYPE_ERROR,
            "invalid declaration for `%s` on type `%s`; "
            "skip nil flags for property which cannot contain nil"DOC_T_TYPE,
            field->name->str, field->type->name);
    }
    /* assert(field->dval_cb);  callback must have been set except for fields
                                on anonymous type */
    return e->nr;

invalid:
    if (!field__spec_is_ascii(
            field,
            (const char *)field->spec_raw->data,
            field->spec_raw->n,
            e))
        return e->nr;

    ex_set(e, EX_VALUE_ERROR,
        "invalid declaration for `%s` on type `%s`; "
        "expecting a valid type declaration but got `%.*s` instead"
        DOC_T_TYPE,
        field->name->str, field->type->name,
        field->spec_raw->n, (const char *)field->spec_raw->data);
    return e->nr;

circular_dep:
    ex_set(e, EX_VALUE_ERROR,
        "invalid declaration for `%s` on type `%s`; "
        "missing `?` after declaration `%.*s`; "
        "circular dependencies must be nillable "
        "at least at one point in the chain"DOC_T_TYPE,
        field->name->str, field->type->name,
        field->spec_raw->n, (const char *)field->spec_raw->data);
    return e->nr;

duplicate_flag:
    ex_set(e, EX_VALUE_ERROR,
        "invalid declaration for `%s` on type `%s`; "
        "duplicate flags"DOC_T_TYPE,
        field->name->str, field->type->name);
    return e->nr;
}

/*
 * If successful, the reference counter for `name` and `spec_raw` will
 * increase.
 */
ti_field_t *ti_field_create(
        ti_name_t *name,
        ti_raw_t *spec_raw,
        ti_type_t *type,
        ex_t *e)
{
    ti_field_t *field = malloc(sizeof(ti_field_t));
    if (!field)
    {
        ex_set_mem(e);
        return NULL;
    }

    field->type = type;
    field->name = name;
    field->spec_raw = spec_raw;
    field->idx = type->fields->n;
    field->condition.none = NULL;

    ti_incref(name);
    ti_incref(spec_raw);

    if (vec_push(&type->fields, field))
    {
        ex_set_mem(e);
        ti_field_destroy(field);
        return NULL;
    }

    if (field__init(field, e))
    {
        assert(e->nr);        ;
        ti_field_destroy(vec_pop(type->fields));
        return NULL;
    }

    assert(e->nr == 0);
    return field;
}

typedef struct
{
    ti_data_t *data;
    ti_name_t *name;
    ti_val_t **vaddr;
    uint64_t val_idx;
    uint16_t type_id;
    ex_t e;
} field__mod_t;

ti_field_t *ti_field_as_new(ti_field_t *field, ti_raw_t *spec_raw, ex_t *e)
{
    ti_field_t *new_field = malloc(sizeof(ti_field_t));
    if (!new_field)
    {
        ex_set_mem(e);
        return NULL;
    }

    new_field->name = field->name;
    new_field->spec_raw = spec_raw;
    new_field->type = field->type;
    new_field->idx = field->idx;
    new_field->condition.none = NULL;

    ti_incref(new_field->name);
    ti_incref(new_field->spec_raw);

    if (field__init(new_field, e))
    {
        ti_field_destroy(new_field);
        return NULL;  /* error is set */
    }

    return new_field;
}

/*
 * Destroys `with_field` and sets this pointer to NULL
 */
void ti_field_replace(ti_field_t *field, ti_field_t **with_field)
{
    assert(field->idx == (*with_field)->idx);
    assert(field->type == (*with_field)->type);

    field__remove_dep(field);

    ti_val_unsafe_drop((ti_val_t *)field->spec_raw);
    ti_condition_destroy(field->condition, field->spec);

    field->spec = (*with_field)->spec;
    field->nested_spec = (*with_field)->nested_spec;
    field->spec_raw = (*with_field)->spec_raw;
    field->condition = (*with_field)->condition;
    field->dval_cb = (*with_field)->dval_cb;
    field->flags = (*with_field)->flags;

    (*with_field)->condition.none = NULL;

    ti_incref(field->spec_raw);

    ti_field_destroy(*with_field);  /* dependencies are moved */
    *with_field = NULL;
}

int ti_field_mod_force(ti_field_t *field, ti_raw_t *spec_raw, ex_t *e)
{
    ti_raw_t *prev_spec_raw = field->spec_raw;
    ti_condition_via_t prev_condition = field->condition;
    uint16_t prev_spec = field->spec;
    uint16_t prev_nested_spec = field->nested_spec;
    ti_field_dval_cb prev_dval_cb = field->dval_cb;
    int prev_flags = field->flags;

    field__remove_dep(field);

    field->spec_raw = spec_raw;

    if (field__init(field, e))
        goto undo;

    ti_incref(spec_raw);
    ti_val_unsafe_drop((ti_val_t *)prev_spec_raw);
    ti_condition_destroy(prev_condition, prev_spec);
    return 0;

undo:
    field->spec_raw = prev_spec_raw;
    field->spec = prev_spec;
    field->nested_spec = prev_nested_spec;
    field->condition = prev_condition;
    field->dval_cb = prev_dval_cb;
    field->flags = prev_flags;
    (void) field__add_dep(field);

    return e->nr;
}

int ti_field_mod(
        ti_field_t *field,
        ti_raw_t *spec_raw,
        ex_t *e)
{
    ti_raw_t *prev_spec_raw = field->spec_raw;
    ti_condition_via_t prev_condition = field->condition;
    uint16_t prev_spec = field->spec;
    uint16_t prev_nested_spec = field->nested_spec;
    ti_field_dval_cb prev_dval_cb = field->dval_cb;
    int prev_flags = field->flags;

    field__remove_dep(field);

    field->spec_raw = spec_raw;
    if (field__init(field, e))
        goto undo;

    if (ti_type_is_wrap_only(field->type))
        goto done;

    switch (ti_spec_check_mod(
            prev_spec,
            field->spec,
            prev_condition,
            field->condition))
    {
    case TI_SPEC_MOD_SUCCESS:           goto done;
    case TI_SPEC_MOD_ERR:               goto incompatible;
    case TI_SPEC_MOD_NILLABLE_ERR:      goto nillable;
    case TI_SPEC_MOD_NESTED:
        switch (ti_spec_check_mod(
                prev_nested_spec,
                field->nested_spec,
                prev_condition,
                field->condition))
        {
        case TI_SPEC_MOD_SUCCESS:           goto done;
        case TI_SPEC_MOD_ERR:               goto incompatible;
        case TI_SPEC_MOD_NILLABLE_ERR:      goto nillable;
        case TI_SPEC_MOD_NESTED:            goto incompatible;
        }
    }

    assert(0);

nillable:
    /* not reached for wrap-only type, therefore spec_raw is always str type */
    ex_set(e, EX_OPERATION,
        "cannot apply type declaration `%.*s` to `%s` on type `%s` without a "
        "closure to migrate existing instances; the old declaration "
        "was nillable while the new declaration is not"DOC_MOD_TYPE_MOD,
        spec_raw->n, (const char *)spec_raw->data,
        field->name->str,
        field->type->name);
    goto undo_dep;

incompatible:
    /* not reached for wrap-only type, therefore spec_raw is always str type */
    ex_set(e, EX_OPERATION,
        "cannot apply type declaration `%.*s` to `%s` on type `%s` without a "
        "closure to migrate existing instances; the old declaration `%.*s` "
        "is not compatible with the new declaration"DOC_MOD_TYPE_MOD,
        spec_raw->n, (const char *)spec_raw->data,
        field->name->str,
        field->type->name,
        prev_spec_raw->n, (const char *)prev_spec_raw->data);

undo_dep:
    field__remove_dep(field);
    ti_condition_destroy(field->condition, field->spec);

undo:
    field->spec_raw = prev_spec_raw;
    field->spec = prev_spec;
    field->nested_spec = prev_nested_spec;
    field->condition = prev_condition;
    field->dval_cb = prev_dval_cb;
    field->flags = prev_flags;
    (void) field__add_dep(field);

    return e->nr;

done:
    ti_incref(spec_raw);
    ti_val_unsafe_drop((ti_val_t *)prev_spec_raw);
    ti_condition_destroy(prev_condition, prev_spec);
    return 0;
}

int ti_field_set_name(
        ti_field_t *field,
        const char *s,
        size_t n,
        ex_t *e)
{
    ti_name_t *name;

    if (!ti_name_is_valid_strn(s, n))
    {
        ex_set(e, EX_VALUE_ERROR,
            "property name must follow the naming rules"DOC_NAMES);
        return e->nr;
    }

    name = ti_names_get(s, n);
    if (!name)
    {
        ex_set_mem(e);
        return e->nr;
    }

    if (field->type->idname == name ||
        ti_field_by_name(field->type, name) ||
        ti_type_get_method(field->type, name))
    {
        ex_set(e, EX_VALUE_ERROR,
            "property or method `%s` already exists on type `%s`"DOC_T_TYPED,
            name->str,
            field->type->name);
        goto fail0;
    }

    ti_name_drop(field->name);
    field->name = name;

    return 0;

fail0:
    ti_name_drop(name);
    return e->nr;
}

int ti_field_del(ti_field_t *field)
{
    vec_t *vec = imap_vec_ref(field->type->types->collection->things);
    uint16_t type_id = field->type->type_id;
    if (!vec)
        return -1;

    for (vec_each(vec, ti_thing_t, thing))
    {
        if (thing->type_id == type_id)
            ti_val_unsafe_drop(vec_swap_remove(thing->items.values, field->idx));

        ti_val_unsafe_drop((ti_val_t *)thing);
    }

    /*
     * The garbage collector has a reference to each thing so things can never
     * be removed by a field which is removed.
     */
    for (queue_each(field->type->types->collection->gc, ti_gc_t, gc))
    {
        if (gc->thing->type_id == type_id)
            ti_val_unsafe_drop(vec_swap_remove(
                    gc->thing->items.values,
                    field->idx));
    }

    free(vec);
    ti_field_remove(field);
    return 0;
}

/* remove field from type and destroy; no update of things; */
void ti_field_remove(ti_field_t *field)
{
    ti_field_t *swap;
    if (!field)
        return;

    /* removed dependency if required */
    field__remove_dep(field);

    (void) vec_swap_remove(field->type->fields, field->idx);

    swap = vec_get(field->type->fields, field->idx);
    if (swap)
        swap->idx = field->idx;

    ti_field_destroy(field);
}

/* just destroy a field object; no remove from type nor update things; */
void ti_field_destroy(ti_field_t *field)
{
    if (!field)
        return;

    ti_name_drop(field->name);
    if (field->spec_raw)
        ti_val_unsafe_drop((ti_val_t *)field->spec_raw);
    ti_condition_destroy(field->condition, field->spec);
    free(field);
}

void ti_field_destroy_dep(ti_field_t *field)
{
    if (!field)
        return;
    field__remove_dep(field);
    ti_field_destroy(field);
}

static inline int field__walk_assign(ti_thing_t *thing, ti_field_t *field)
{
    return thing->type_id != field->nested_spec;
}

typedef struct
{
    ti_field_t *field;
    ti_thing_t *relation;
    imap_t *imap;
} field__walk_set_t;

static int field__walk_unset_cb(ti_thing_t *thing, field__walk_set_t *w)
{
    w->field->condition.rel->del_cb(w->field, thing, w->relation);
    return 0;
}

static int field__walk_set_cb(ti_thing_t *thing, field__walk_set_t *w)
{
    if (w->imap && imap_pop(w->imap, ti_thing_key(thing)))
    {
        ti_decref(thing);
        return 0;
    }

    w->field->condition.rel->add_cb(w->field, thing, w->relation);
    return 0;
}

static int field__walk_tset_cb(ti_thing_t *thing, field__walk_set_t *w)
{
    ti_thing_t *other;

    if (w->imap && imap_pop(w->imap, ti_thing_key(thing)))
    {
        ti_decref(thing);
        return 0;
    }

    other = VEC_get(thing->items.values, w->field->idx);
    if (other->tp == TI_VAL_THING)
    {
        ti_field_t *ofield = w->field->condition.rel->field;
        ofield->condition.rel->del_cb(ofield, other, thing);
    }

    w->field->condition.rel->add_cb(w->field, thing, w->relation);
    return 0;
}

int ti_field_vset_pre_assign(
        ti_field_t *field,
        imap_t *imap,
        ti_thing_t *parent,
        ex_t *e,
        _Bool do_type_check)
{
    /*
     * This method may be called when field is either `any` or a `set.
     * In case of `any`, we have to make sure the specification will be
     * OBJECT, not ANY.
     */
    ti_vset_t *oset;
    _Bool with_relation = field->condition.rel && parent;

    if (field->nested_spec == TI_SPEC_ANY || imap->n == 0)
        goto done;

    if (do_type_check && imap_walk(imap, (imap_cb) field__walk_assign, field))
    {
        ex_set(e, EX_TYPE_ERROR,
                "mismatch in type `%s`; "
                "property `%s` has definition `%.*s` but got a set with "
                "at least one thing of another type",
                field->type->name,
                field->name->str,
                field->spec_raw->n, (const char *)field->spec_raw->data);
        return e->nr;
    }

    if (with_relation && !parent->id)
    {
        ex_set(e, EX_TYPE_ERROR,
                "mismatch in type `%s` on property `%s`; "
                "relations must be created using a property "
                "on a stored thing (a thing with an Id)",
                field->type->name,
                field->name->str);
        return e->nr;
    }

done:
    if (with_relation)
    {
        oset = VEC_get(parent->items.values, field->idx);
        field__walk_set_t w = {
                .field = field->condition.rel->field,
                .relation = parent,
                .imap = oset->imap,
        };

        (void) imap_walk(imap, w.field->spec == TI_SPEC_SET
                ? (imap_cb) field__walk_set_cb
                : (imap_cb) field__walk_tset_cb, &w);

        w.imap = imap;
        (void) imap_walk(oset->imap, (imap_cb) field__walk_unset_cb, &w);
    }
    return 0;
}

static int field__vset_assign(
        ti_field_t *field,
        ti_vset_t **vset,
        ti_thing_t *parent,
        ex_t *e)
{
    /*
     * This method may be called when field is either `any` or a `set.
     * In case of `any`, we have to make sure the specification will be
     * OBJECT, not ANY.
     */
    ti_vset_t *oset;
    _Bool with_relation = field->condition.rel && parent;

    if (field->nested_spec == TI_SPEC_ANY ||
        field->nested_spec == ti_vset_spec(*vset) ||
        (*vset)->imap->n == 0)
        goto done;

    if (imap_walk((*vset)->imap, (imap_cb) field__walk_assign, field))
    {
        ex_set(e, EX_TYPE_ERROR,
                "mismatch in type `%s`; "
                "property `%s` has definition `%.*s` but got a set with "
                "at least one thing of another type",
                field->type->name,
                field->name->str,
                field->spec_raw->n, (const char *)field->spec_raw->data);
        return e->nr;
    }

    if (with_relation && !parent->id)
    {
        ex_set(e, EX_TYPE_ERROR,
                "mismatch in type `%s` on property `%s`; "
                "relations must be created using a property "
                "on a stored thing (a thing with an Id)",
                field->type->name,
                field->name->str);
        return e->nr;
    }

done:
    if (ti_vset_assign(vset))
    {
        ex_set_mem(e);
        return e->nr;
    }
    (*vset)->parent = parent;
    (*vset)->key_ = field;

    if (with_relation)
    {
        oset = vec_get(parent->items.values, field->idx);

        field__walk_set_t w = {
                .field = field->condition.rel->field,
                .relation = parent,
                .imap = oset ? oset->imap : NULL,
        };

        imap_walk((*vset)->imap, w.field->spec == TI_SPEC_SET
                ? (imap_cb) field__walk_set_cb
                : (imap_cb) field__walk_tset_cb, &w);

        if (oset)
        {
            w.imap = (*vset)->imap;
            (void) imap_walk(oset->imap, (imap_cb) field__walk_unset_cb, &w);
        }
    }

    return 0;
}

static int field__varr_assign(
        ti_field_t *field,
        ti_varr_t **varr,
        ti_thing_t *parent,
        ex_t *e)
{
    if (field->nested_spec == TI_SPEC_ANY ||
        field->nested_spec == ti_varr_spec(*varr) ||
        (*varr)->vec->n == 0)
        goto done;

    for (vec_each((*varr)->vec, ti_val_t, val))
    {
        switch (ti_spec_check_nested_val(field->nested_spec, val))
        {
        case TI_SPEC_RVAL_SUCCESS:
            continue;
        case TI_SPEC_RVAL_TYPE_ERROR:
            ex_set(e, EX_TYPE_ERROR,
                "mismatch in type `%s`; "
                "property `%s` requires an array with items that match "
                "definition `%.*s`",
                field->type->name,
                field->name->str,
                field->spec_raw->n, (const char *)field->spec_raw->data);
            return e->nr;
        case TI_SPEC_RVAL_UTF8_ERROR:
            ex_set(e, EX_VALUE_ERROR,
                "mismatch in type `%s`; "
                "property `%s` requires an array with UTF8 string values",
                field->type->name,
                field->name->str);
            return e->nr;
        case TI_SPEC_RVAL_UINT_ERROR:
            ex_set(e, EX_VALUE_ERROR,
                "mismatch in type `%s`; "
                "property `%s` requires an array with integer values "
                "greater than or equal to 0",
                field->type->name,
                field->name->str);
            return e->nr;
        case TI_SPEC_RVAL_PINT_ERROR:
            ex_set(e, EX_VALUE_ERROR,
                "mismatch in type `%s`; "
                "property `%s` requires an array with positive integer values",
                field->type->name,
                field->name->str);
            return e->nr;
        case TI_SPEC_RVAL_NINT_ERROR:
            ex_set(e, EX_VALUE_ERROR,
                "mismatch in type `%s`; "
                "property `%s` requires an array with negative integer values",
                field->type->name,
                field->name->str);
            return e->nr;
        case TI_SPEC_RVAL_EMAIL_ERROR:
            ex_set(e, EX_VALUE_ERROR,
                "mismatch in type `%s`; "
                "property `%s` requires an array with email addresses",
                field->type->name,
                field->name->str);
            return e->nr;
        case TI_SPEC_RVAL_URL_ERROR:
            ex_set(e, EX_VALUE_ERROR,
                "mismatch in type `%s`; "
                "property `%s` requires an array with URL's",
                field->type->name,
                field->name->str);
            return e->nr;
        case TI_SPEC_RVAL_TEL_ERROR:
            ex_set(e, EX_VALUE_ERROR,
                "mismatch in type `%s`; "
                "property `%s` requires an array with telephone numbers",
                field->type->name,
                field->name->str);
            return e->nr;
        }
    }
done:
    if (ti_varr_to_list(varr))
    {
        ex_set_mem(e);
        return e->nr;
    }
    (*varr)->parent = parent;
    (*varr)->key_ = field;

    return 0;
}

typedef struct
{
    ti_field_t *field;
    ex_t *e;
} field__pair_t;

static int field__dict_pair_cb(ti_dict_key_t *key,
                               ti_val_t *val,
                               field__pair_t *w)
{
    register uint16_t key_spec = w->field->condition.key->spec;
    register uint16_t val_spec = w->field->nested_spec;
    switch (key_spec)
    {
        case TI_SPEC_UUID:
            if (key->tp != TI_DICT_KEY_UUID)
            {
                ex_set(w->e, EX_TYPE_ERROR,
                    "mismatch in type `%s`; "
                    "property `%s` requires a dict with keys of type `uuid`",
                    w->field->type->name,
                    w->field->name->str);
                return w->e->nr;
            }
            break;
        case TI_SPEC_INT:
            if (key->tp != TI_DICT_KEY_INT)
            {
                ex_set(w->e, EX_TYPE_ERROR,
                    "mismatch in type `%s`; "
                    "property `%s` requires a dict with keys of type `int`",
                    w->field->type->name,
                    w->field->name->str);
                return w->e->nr;
            }
            break;
        case TI_SPEC_STR:
            if (key->tp != TI_DICT_KEY_STR)
            {
                ex_set(w->e, EX_TYPE_ERROR,
                    "mismatch in type `%s`; "
                    "property `%s` requires a dict with keys of type `str`",
                    w->field->type->name,
                    w->field->name->str);
                return w->e->nr;
            }
            break;
        case TI_SPEC_ANY:
        default:
            break;
    }

    switch (ti_spec_check_nested_val(val_spec, val))
    {
        case TI_SPEC_RVAL_SUCCESS:
            return 0;
        case TI_SPEC_RVAL_TYPE_ERROR:
            ex_set(w->e, EX_TYPE_ERROR,
                "mismatch in type `%s`; "
                "property `%s` requires a dict with values that match "
                "definition `%.*s`",
                w->field->type->name,
                w->field->name->str,
                w->field->spec_raw->n, (const char *)w->field->spec_raw->data);
            return w->e->nr;
        case TI_SPEC_RVAL_UTF8_ERROR:
            ex_set(w->e, EX_VALUE_ERROR,
                "mismatch in type `%s`; "
                "property `%s` requires a dict with UTF8 string values",
                w->field->type->name,
                w->field->name->str);
            return w->e->nr;
        case TI_SPEC_RVAL_UINT_ERROR:
            ex_set(w->e, EX_VALUE_ERROR,
                "mismatch in type `%s`; "
                "property `%s` requires a dict with integer values "
                "greater than or equal to 0",
                w->field->type->name,
                w->field->name->str);
            return w->e->nr;
        case TI_SPEC_RVAL_PINT_ERROR:
            ex_set(w->e, EX_VALUE_ERROR,
                "mismatch in type `%s`; "
                "property `%s` requires a dict with positive integer values",
                w->field->type->name,
                w->field->name->str);
            return w->e->nr;
        case TI_SPEC_RVAL_NINT_ERROR:
            ex_set(w->e, EX_VALUE_ERROR,
                "mismatch in type `%s`; "
                "property `%s` requires a dict with negative integer values",
                w->field->type->name,
                w->field->name->str);
            return w->e->nr;
        case TI_SPEC_RVAL_EMAIL_ERROR:
            ex_set(w->e, EX_VALUE_ERROR,
                "mismatch in type `%s`; "
                "property `%s` requires a dict with email address values",
                w->field->type->name,
                w->field->name->str);
            return w->e->nr;
        case TI_SPEC_RVAL_URL_ERROR:
            ex_set(w->e, EX_VALUE_ERROR,
                "mismatch in type `%s`; "
                "property `%s` requires a dict with URL values",
                w->field->type->name,
                w->field->name->str);
            return w->e->nr;
        case TI_SPEC_RVAL_TEL_ERROR:
            ex_set(w->e, EX_VALUE_ERROR,
                "mismatch in type `%s`; "
                "property `%s` requires a dict with telephone numbers values",
                w->field->type->name,
                w->field->name->str);
            return w->e->nr;
    }
    return 0;
}

static int field__dict_assign(
        ti_field_t *field,
        ti_dict_t **dictaddr,
        ti_thing_t *parent,
        ex_t *e)
{
    /* field can be either an `any` or `dict` field */
    if (field->condition.none == NULL || !ti_dict_bool(*dictaddr))
        goto done;

    field__pair_t w = {
        .field = field,
        .e = e,
    };

    /* we now are sure field->condition is or type "pair" */
    if (ti_dict_pairs(*dictaddr, (ti_dict_pair_cb) field__dict_pair_cb, &w))
        return e->nr;

done:
    if (ti_dict_assign(dictaddr))
    {
        ex_set_mem(e);
        return e->nr;
    }
    (*dictaddr)->parent = parent;
    (*dictaddr)->key_ = field;

    return 0;
}

static int field__restrict_cb(ti_prop_t *prop, ti_field_t *field)
{
    return ti_spec_check_nested_val(field->nested_spec, prop->val);
}

static int field__thing_assign(
        ti_field_t *field,
        ti_thing_t *thing,
        ex_t *e)
{
    ti_spec_rval_enum rc = TI_SPEC_RVAL_SUCCESS;

    if (ti_thing_is_instance(thing))
    {
        ex_set(e, EX_TYPE_ERROR,
            "mismatch in type `%s`; "
            "property `%s` requires a non-typed thing but got type `%s`",
            field->type->name,
            field->name->str,
            thing->via.type->name);
        return e->nr;
    }

    if (thing->via.spec == field->nested_spec)
        return 0;  /* already the appropriate restriction */

    if (thing->via.spec != TI_SPEC_ANY)
    {
        ex_set(e, EX_VALUE_ERROR,
            "mismatch in type `%s` on property `%s`; "
            "restriction mismatch",
            field->type->name,
            field->name->str);
        return e->nr;
    }

    if (ti_thing_n(thing) == 0)
    {
        thing->via.spec = field->nested_spec;
        return 0;
    }

    if (ti_thing_is_dict(thing))
    {
        rc = (ti_spec_rval_enum) smap_values(
                thing->items.smap,
                (smap_val_cb) field__restrict_cb,
                field);
    }
    else for (vec16_each(thing->items.props, ti_prop_t, prop))
        if ((rc = ti_spec_check_nested_val(field->nested_spec, prop->val)))
            break;

    switch (rc)
    {
    case TI_SPEC_RVAL_SUCCESS:
        thing->via.spec = field->nested_spec;
        return 0;
    case TI_SPEC_RVAL_TYPE_ERROR:
        ex_set(e, EX_TYPE_ERROR,
            "mismatch in type `%s`; "
            "property `%s` requires a thing with values that match "
            "definition `%.*s`",
            field->type->name,
            field->name->str,
            field->spec_raw->n, (const char *)field->spec_raw->data);
        return e->nr;
    case TI_SPEC_RVAL_UTF8_ERROR:
        ex_set(e, EX_VALUE_ERROR,
            "mismatch in type `%s`; "
            "property `%s` requires a thing with UTF8 string values",
            field->type->name,
            field->name->str);
        return e->nr;
    case TI_SPEC_RVAL_UINT_ERROR:
        ex_set(e, EX_VALUE_ERROR,
            "mismatch in type `%s`; "
            "property `%s` requires a thing with integer values "
            "greater than or equal to 0",
            field->type->name,
            field->name->str);
        return e->nr;
    case TI_SPEC_RVAL_PINT_ERROR:
        ex_set(e, EX_VALUE_ERROR,
            "mismatch in type `%s`; "
            "property `%s` requires a thing with positive integer values",
            field->type->name,
            field->name->str);
        return e->nr;
    case TI_SPEC_RVAL_NINT_ERROR:
        ex_set(e, EX_VALUE_ERROR,
            "mismatch in type `%s`; "
            "property `%s` requires a thing with negative integer values",
            field->type->name,
            field->name->str);
        return e->nr;
    case TI_SPEC_RVAL_EMAIL_ERROR:
        ex_set(e, EX_VALUE_ERROR,
            "mismatch in type `%s`; "
            "property `%s` requires a thing with email addresses",
            field->type->name,
            field->name->str);
        return e->nr;
    case TI_SPEC_RVAL_URL_ERROR:
        ex_set(e, EX_VALUE_ERROR,
            "mismatch in type `%s`; "
            "property `%s` requires a thing with URL's",
            field->type->name,
            field->name->str);
        return e->nr;
    case TI_SPEC_RVAL_TEL_ERROR:
        ex_set(e, EX_VALUE_ERROR,
            "mismatch in type `%s`; "
            "property `%s` requires a thing with telephone numbers",
            field->type->name,
            field->name->str);
        return e->nr;
    }
    assert(0);
    return 0;
}

static int field__maps_dict_pair(ti_dict_key_t *key,
                                 ti_val_t *val,
                                 ti_field_t *field)
{
    switch (field->condition.key->spec)
    {
        case TI_SPEC_ANY:
            break;
        case TI_SPEC_UUID:
            if (key->tp != TI_DICT_KEY_UUID)
                return -1;
            break;
        case TI_SPEC_INT:
            if (key->tp != TI_DICT_KEY_INT)
                return -1;
            break;
        case TI_SPEC_STR:
            if (key->tp != TI_DICT_KEY_STR)
                return -1;
            break;
    }
    return !ti_spec_maps_to_nested_val(field, val);
}

static _Bool field__maps_dict_to_dict(ti_field_t *field, ti_dict_t *dict)
{
    if ((
            field->condition.key->spec == TI_SPEC_ANY ||
            field->condition.key->spec == ti_dict_key_spec(dict)
        ) && (
            field->nested_spec == TI_SPEC_ANY ||
            field->nested_spec == ti_dict_val_spec(dict)
        ))
        return true;

    return !ti_dict_pairs(dict, (ti_dict_pair_cb) field__maps_dict_pair, field);
}

static int field__maps_dict_walk(ti_val_t *val, ti_field_t *field)
{
    return !ti_spec_maps_to_nested_val(field, val);
}

static _Bool field__maps_dict_to_arr(ti_field_t *field, ti_dict_t *dict)
{
    if ((
        field->nested_spec == TI_SPEC_ANY ||
        field->nested_spec == ti_dict_val_spec(dict)
    ))
        return true;

    return !ti_dict_walk(dict, (ti_dict_cb) field__maps_dict_walk, field);
}

static _Bool field__maps_arr_to_arr(ti_field_t *field, ti_varr_t *varr)
{
    if (field->nested_spec == TI_SPEC_ANY ||
        varr->vec->n == 0 ||
        field->nested_spec == ti_varr_spec(varr))
        return true;

    for (vec_each(varr->vec, ti_val_t, val))
        if (!ti_spec_maps_to_nested_val(field, val))
            return false;

    return true;
}

static _Bool field__maps_arr_to_type(ti_varr_t *varr)
{
    for (vec_each(varr->vec, ti_val_t, val))
        if (!ti_val_is_thing(val))
            return false;
    return true;
}

static int field__dict_things(ti_val_t *val, void *UNUSED(_))
{
    return !ti_val_is_thing(val);
}

static _Bool field__maps_dict_to_type(ti_dict_t *dict)
{
    return !ti_dict_walk(dict, (ti_dict_cb) field__dict_things, NULL);
}

static int field__map_restrict_cb(ti_prop_t *prop, ti_field_t *field)
{
    return !ti_spec_maps_to_nested_val(field, prop->val);
}

static _Bool field__maps_restricted(ti_field_t *field, ti_thing_t *thing)
{
    if (field->nested_spec == TI_SPEC_ANY)
        return true;

    if (ti_thing_is_instance(thing))
        return false;

    if (thing->via.spec == field->nested_spec)
        return true;

    if (ti_thing_is_dict(thing))
        return !smap_values(
                thing->items.smap,
                (smap_val_cb) field__map_restrict_cb,
                field);

    for (vec16_each(thing->items.props, ti_prop_t, prop))
        if (!ti_spec_maps_to_nested_val(field, prop->val))
            return false;

    return true;
}

static _Bool field__maps_set_to_arr(ti_field_t *field)
{
    /*
     * A set can only map to an array if, and only if the array accepts a
     * custom type or `any` type, or thing type. Resolves issue #65.
     */
    return ((field->nested_spec & TI_SPEC_MASK_NILLABLE) <= TI_SPEC_OBJECT);
}

static int field__auto_convert_int(ti_val_t **val, ex_t *e)
{
    if (ti_val_is_float(*val))
    {
        double d = VFLOAT(*val);
        if (!isfinite(d))
        {
            ex_set(e, EX_VALUE_ERROR,
                    "cannot convert non-finite float to integer");
            return e->nr;
        }
        if (ti_val_overflow_cast(d))
        {
            ex_set_integer_overflow(e);
            return e->nr;
        }
        if (trunc(d) != d)
        {
            ex_set(e, EX_VALUE_ERROR,
                    "cannot convert float with fractional part to integer");
            return e->nr;
        }
        int64_t i = (int64_t) VFLOAT(*val);
        if (ti_val_make_int(val, i))
            ex_set_mem(e);
    }
    return e->nr;
}

static _Bool field__require_convert(uint16_t spec)
{
    if (spec < TI_SPEC_ANY)
        return true;

    switch ((ti_spec_enum_t) spec)
    {
    case TI_SPEC_ANY:
        return false;
    case TI_SPEC_OBJECT:
        return true;
    case TI_SPEC_RAW:
    case TI_SPEC_STR:
    case TI_SPEC_UTF8:
    case TI_SPEC_BYTES:
        return false;
    case TI_SPEC_INT:
    case TI_SPEC_UINT:
    case TI_SPEC_PINT:
    case TI_SPEC_NINT:
    case TI_SPEC_FLOAT:
        return true;
    case TI_SPEC_NUMBER:
    case TI_SPEC_BOOL:
        return false;
    case TI_SPEC_UUID:
    case TI_SPEC_TEMPLATE:
    case TI_SPEC_DATETIME:
    case TI_SPEC_TIMEVAL:
    case TI_SPEC_REGEX:
    case TI_SPEC_CLOSURE:
    case TI_SPEC_ERROR:
        return true;
    case TI_SPEC_ROOM:
    case TI_SPEC_TASK:
    case TI_SPEC_EMAIL:
    case TI_SPEC_URL:
    case TI_SPEC_TEL:
    case TI_SPEC_ENUM:
        return false;
    case TI_SPEC_ARR:
    case TI_SPEC_SET:
        return true;
    case TI_SPEC_DICT:
        return false;
    case TI_SPEC_REMATCH:
        return false;
    case TI_SPEC_INT_RANGE:
    case TI_SPEC_FLOAT_RANGE:
        return true;
    case TI_SPEC_STR_RANGE:
    case TI_SPEC_UTF8_RANGE:
    case TI_SPEC_TYPE:
    case TI_SPEC_ARR_TYPE:
        return false;
    }

    return true;
}

/* no conversion when nested in objects for arr, set and dict;
 * these need make assignable calls;
 */
static int field__test_object_convert(ti_val_t *val, uint16_t spec)
{
    if (spec < TI_SPEC_ANY)
        return (ti_val_is_object(val) ||
                ti_val_is_int(val) ||
                ti_val_is_float(val));

    switch ((ti_spec_enum_t) spec)
    {
    case TI_SPEC_ANY:
        return 0;
    case TI_SPEC_OBJECT:
        return (ti_val_is_int(val) || ti_val_is_float(val));
    case TI_SPEC_RAW:
    case TI_SPEC_STR:
    case TI_SPEC_UTF8:
    case TI_SPEC_BYTES:
        return 0;
    case TI_SPEC_INT:
    case TI_SPEC_UINT:
    case TI_SPEC_PINT:
    case TI_SPEC_NINT:
        return ti_val_is_float(val);
    case TI_SPEC_FLOAT:
        return ti_val_is_int(val);
    case TI_SPEC_NUMBER:
    case TI_SPEC_BOOL:
        return 0;
    case TI_SPEC_UUID:
        return ti_val_is_str(val) || ti_val_is_bytes(val);
    case TI_SPEC_TEMPLATE:
        return ti_val_is_str(val);
    case TI_SPEC_DATETIME:
        return ti_val_is_str(val);
    case TI_SPEC_TIMEVAL:
        return ti_val_is_int(val) || ti_val_is_float(val);
    case TI_SPEC_REGEX:
    case TI_SPEC_CLOSURE:
    case TI_SPEC_ERROR:
        return ti_val_is_str(val);
    case TI_SPEC_ROOM:
    case TI_SPEC_TASK:
    case TI_SPEC_EMAIL:
    case TI_SPEC_URL:
    case TI_SPEC_TEL:
    case TI_SPEC_ENUM:
    case TI_SPEC_ARR:  /* no conversion when nested in objects */
    case TI_SPEC_SET:  /* no conversion when nested in objects */
    case TI_SPEC_DICT:  /* no conversion when nested in objects */
    case TI_SPEC_REMATCH:
        return 0;
    case TI_SPEC_INT_RANGE:
        return ti_val_is_float(val);
    case TI_SPEC_FLOAT_RANGE:
        return ti_val_is_int(val);
    case TI_SPEC_STR_RANGE:
    case TI_SPEC_UTF8_RANGE:
    case TI_SPEC_TYPE:
    case TI_SPEC_ARR_TYPE:
        return 0;
    }

    assert(spec >= TI_ENUM_ID_FLAG);
    return !ti_val_is_member(val);
}

static int field__object_convert_wall(ti_item_t *item, uint16_t *spec)
{
    return field__test_object_convert(item->val, *spec);
}

static _Bool field__object_require_convert(ti_thing_t *thing, uint16_t spec)
{
    if (ti_thing_is_dict(thing))
        return smap_values(
                thing->items.smap,
                (smap_val_cb) field__object_convert_wall,
                &spec);

    for (vec16_each(thing->items.props, ti_prop_t, prop))
        if (field__test_object_convert(prop->val, spec))
            return true;
    return false;
}

typedef struct
{
    ti_collection_t *collection;
    ex_t *e;
    uint16_t nested_spec;
} field__auto_convert_t;

static int field__walk_auto_convert(ti_item_t *item, field__auto_convert_t *w)
{
    return field__auto_convert(
            &item->val,
            w->collection,
            w->nested_spec,
            TI_SPEC_ANY,
            w->e);
}

static int field__auto_convert_thing(
        ti_val_t **val,
        ti_collection_t *collection,
        uint16_t spec,
        uint16_t nested_spec,
        ex_t *e)
{
    if (ti_val_is_thing(*val))
    {
        ti_thing_t *tsrc = (ti_thing_t *)(*val);
        if (ti_thing_is_object(tsrc))
        {
            if (spec < TI_SPEC_ANY)
            {
                ti_thing_t *thing;
                ti_type_t *type = ti_types_by_id(collection->types, spec);
                assert(type && !ti_type_is_wrap_only(type));
                thing = ti_type_from_thing(type, tsrc, e);
                if (thing)
                {
                    ti_val_unsafe_gc_drop(*val);
                    *val = (ti_val_t *)thing;
                }
                return e->nr;
            }

            if (field__require_convert(nested_spec) &&
                field__object_require_convert(tsrc, nested_spec))
            {
                ti_thing_t *thing = tsrc;
                ti_incref(thing);
                if (ti_thing_copy(&thing, 1))
                {
                    ti_val_unsafe_drop((ti_val_t *)thing);
                    ex_set_mem(e);
                    return e->nr;
                }
                if (ti_thing_is_dict(thing))
                {
                    field__auto_convert_t w = {
                        .collection = collection,
                        .e = e,
                        .nested_spec = nested_spec,
                    };
                    if (smap_values(
                            thing->items.smap,
                            (smap_val_cb) field__walk_auto_convert,
                            &w))
                    {
                        ti_val_unsafe_drop((ti_val_t *)thing);
                        return e->nr;
                    }
                }
                else for (vec16_each(thing->items.props, ti_prop_t, prop))
                {
                    if (field__auto_convert(
                            &prop->val,
                            collection,
                            nested_spec,
                            TI_SPEC_ANY,
                            e))
                    {
                        ti_val_unsafe_drop((ti_val_t *)thing);
                        return e->nr;
                    }
                }
                ti_val_unsafe_gc_drop(*val);
                *val = (ti_val_t *)thing;
            }
        }
        return 0;
    }

    if (field__auto_convert_int(val, e))
        return e->nr;

    if (ti_val_is_int(*val))
    {
        ti_thing_t *thing;
        int64_t thing_id = VINT(*val);
        thing = thing_id
            ? ti_collection_thing_by_id(collection, (uint64_t) thing_id)
            : NULL;
        if (!thing)
        {
            ex_set(e, EX_LOOKUP_ERROR,
                    "collection `%.*s` has no `thing` with id %"PRId64,
                    collection->name->n,
                    (char *)collection->name->data,
                    thing_id);
            return e->nr;
        }
        ti_incref(thing);
        ti_val_unsafe_drop(*val);
        *val = (ti_val_t *)thing;
    }
    return 0;
}

static int field__auto_convert_arr(
        ti_val_t **val,
        ti_collection_t *collection,
        uint16_t nested_spec,
        ex_t *e)
{
    if (ti_val_is_array(*val))
    {
        /* there is no reason for testing if conversion is required,
         * by creating a new one we prevent duplication later */
        ti_varr_t *varr = ti_varr_cp((ti_varr_t *)(*val));
        if (!varr)
        {
            ex_set_mem(e);
            return e->nr;
        }

        for (vec_each_addr(varr->vec, ti_val_t, vaddr))
        {
            if (field__auto_convert(
                    vaddr,
                    collection,
                    nested_spec,
                    TI_SPEC_ANY,
                    e))
            {
                ti_varr_destroy(varr);
                return e->nr;
            }
        }
        ti_val_unsafe_drop(*val);
        *val = (ti_val_t *)varr;
    }
    return 0;
}

static int field__auto_convert_float(ti_val_t **val, ex_t *e)
{
    if (ti_val_is_int(*val))
    {
        double d = (double) VINT(*val);
        if (ti_val_make_float(val, d))
            ex_set_mem(e);
    }
    return e->nr;
}

static int field__auto_convert_regex(ti_val_t **val, ex_t *e)
{
    if (ti_val_is_str(*val))
    {
        ti_incref(*val);
        ti_regex_t *regex = ti_regex_from_raw((ti_raw_t *)*val, e);
        if (regex)
        {
            ti_val_unsafe_drop(*val);
            *val = (ti_val_t *)regex;
        }
    }
    return e->nr;
}

static int field__auto_convert_uuid(ti_val_t **val, ex_t *e)
{
    if (ti_val_is_str(*val))
        return val__str_to_uuid(val, e);
    if (ti_val_is_bytes(*val))
        return ti_val_bytes_to_uuid(val, e);
    return 0;
}

static int field__auto_convert_template(ti_val_t **val, ex_t *e)
{
    if (ti_val_is_str(*val))
    {
        ti_qbind_t syntax = {
            .immutable_n = 0,
            .flags = TI_QBIND_FLAG_COLLECTION
        };
        ti_str_t *str = (ti_str_t *)(*val);
        ti_template_t *template = ti_template_create(
                &syntax,
                str->str,
                str->n,
                e);
        if (template)
        {
            ti_val_unsafe_drop(*val);
            *val = (ti_val_t *)template;
        }
    }
    return 0;
}

static int field__auto_convert_closure(ti_val_t **val, ex_t *e)
{
    if (ti_val_is_str(*val))
    {
        ti_qbind_t syntax = {
            .immutable_n = 0,
            .flags = TI_QBIND_FLAG_COLLECTION
        };
        ti_str_t *str = (ti_str_t *)(*val);
        ti_closure_t *closure = ti_closure_from_strn(
                &syntax,
                str->str,
                str->n,
                e);
        if (closure)
        {
            ti_val_unsafe_drop(*val);
            *val = (ti_val_t *)closure;
        }
    }
    return e->nr;
}

static int field__auto_convert_error(ti_val_t **val, ex_t *e)
{
    if (ti_val_is_str(*val))
    {
        ti_str_t *msg = (ti_str_t *)(*val);
        if (ti_verror_check_msg(msg->str, msg->n, e))
            return e->nr;

        ti_verror_t *verror = ti_verror_create(
                msg->str,
                msg->n,
                TI_VERROR_DEF_CODE);
        if (!verror)
        {
            ex_set_mem(e);
            return e->nr;
        }
        ti_val_unsafe_drop(*val);
        *val = (ti_val_t *)verror;
    }
    return 0;
}

static int field__auto_convert_set(
        ti_val_t **val,
        ti_collection_t *collection,
        uint16_t nested_spec,
        ex_t *e)
{
    if (ti_val_is_array(*val))
    {
        ti_varr_t *varr = (ti_varr_t *)(*val);
        ti_vset_t *vset = ti_vset_create();
        if (!vset)
        {
            ex_set_mem(e);
            return e->nr;
        }
        for (vec_each(varr->vec, ti_val_t, v))
        {
            ti_incref(v);
            (void) field__auto_convert_thing(
                    &v,
                    collection,
                    nested_spec,
                    TI_SPEC_ANY,
                    e);

            if (!e->nr)
                (void) ti_vset_add_val(vset, v, e);
            ti_val_unsafe_drop(v);

            if (e->nr)
            {
                ti_vset_destroy(vset);
                return e->nr;
            }
        }
        ti_val_unsafe_drop(*val);
        *val = (ti_val_t *)vset;
    }
    return 0;
}

static int field__auto_convert_datetime(
            ti_val_t **val,
            ti_collection_t *collection,
            ex_t *e)
{
    if (ti_val_is_str(*val))
    {
        ti_datetime_t *dt = ti_datetime_from_str(
                (ti_raw_t *)(*val),
                collection->tz,
                e);
        if (dt)
        {
            ti_val_unsafe_drop(*val);
            *val = (ti_val_t *)dt;
        }
    }
    return e->nr;
}

static int field__auto_convert_timeval(
            ti_val_t **val,
            ti_collection_t *collection,
            ex_t *e)
{
    switch ((ti_val_enum) (*val)->tp)
    {
    case TI_VAL_INT:
    {
        int64_t i = VINT(*val);
        ti_datetime_t *dt = ti_datetime_from_i64(i, 0, collection->tz);
        if (dt)
        {
            dt->flags |= DT_AS_TIMEVAL;
            ti_val_unsafe_drop(*val);
            *val = (ti_val_t *)dt;
        }
        else
            ex_set_mem(e);
        return e->nr;
    }
    case TI_VAL_FLOAT:
    {
        double d = VFLOAT(*val);
        int64_t i;
        if (ti_val_overflow_cast(d))
        {
            ex_set(e, EX_OVERFLOW, "date/time overflow");
            return e->nr;
        }
        i = (int64_t) d;
        ti_datetime_t *dt = ti_datetime_from_i64(i, 0, collection->tz);
        if (dt)
        {
            dt->flags |= DT_AS_TIMEVAL;
            ti_val_unsafe_drop(*val);
            *val = (ti_val_t *)dt;
        }
        else
            ex_set_mem(e);
        return e->nr;
    }
    default:
        return 0;
    }
}

static int field__auto_convert_enum(
            ti_val_t **val,
            ti_collection_t *collection,
            uint16_t spec,
            ex_t *e)
{
    ti_member_t *member;
    ti_enum_t *enum_ = ti_enums_by_id(collection->enums,
                                       spec & TI_ENUM_ID_MASK);
    assert(enum_);

    member = ti_val_is_str(*val)
        ? ti_enum_member_by_raw(enum_, (ti_raw_t *)(*val))
        : NULL;

    if (!member)
    {
        member = ti_enum_member_by_val_e(enum_, *val, e);
        if (!member)
            return e->nr;
    }
    ti_incref(member);
    ti_val_unsafe_drop(*val);  /* this is always safe */
    *val = (ti_val_t *)member;
    return 0;
}

static int field__auto_convert(
        ti_val_t **val,
        ti_collection_t *collection,
        uint16_t spec,
        uint16_t nested_spec,
        ex_t *e)
{
    spec &= TI_SPEC_MASK_NILLABLE;
    nested_spec &= TI_SPEC_MASK_NILLABLE;

    if (spec < TI_SPEC_ANY)
        return field__auto_convert_thing(val, collection, spec, TI_SPEC_ANY, e);

    switch ((ti_spec_enum_t) spec)
    {
    case TI_SPEC_ANY:
        return 0;
    case TI_SPEC_OBJECT:
        return field__auto_convert_thing(val, collection, spec, nested_spec, e);
    case TI_SPEC_RAW:
    case TI_SPEC_STR:
    case TI_SPEC_UTF8:
    case TI_SPEC_BYTES:
        return 0;
    case TI_SPEC_INT:
    case TI_SPEC_UINT:
    case TI_SPEC_PINT:
    case TI_SPEC_NINT:
        return field__auto_convert_int(val, e);
    case TI_SPEC_FLOAT:
        return field__auto_convert_float(val, e);
    case TI_SPEC_NUMBER:
    case TI_SPEC_BOOL:
        return 0;
    case TI_SPEC_UUID:
        return field__auto_convert_uuid(val, e);
    case TI_SPEC_TEMPLATE:
        return field__auto_convert_template(val, e);
    case TI_SPEC_DATETIME:
        return field__auto_convert_datetime(val, collection, e);
    case TI_SPEC_TIMEVAL:
        return field__auto_convert_timeval(val, collection, e);
    case TI_SPEC_REGEX:
        return field__auto_convert_regex(val, e);
    case TI_SPEC_CLOSURE:
        return field__auto_convert_closure(val, e);
    case TI_SPEC_ERROR:
        return field__auto_convert_error(val, e);
    case TI_SPEC_ROOM:
    case TI_SPEC_TASK:
    case TI_SPEC_EMAIL:
    case TI_SPEC_URL:
    case TI_SPEC_TEL:
    case TI_SPEC_ENUM:
        return 0;
    case TI_SPEC_ARR:
        return field__require_convert(nested_spec)
            ? field__auto_convert_arr(val, collection, nested_spec, e)
            : 0;
    case TI_SPEC_SET:
        return field__auto_convert_set(val, collection, nested_spec, e);
    case TI_SPEC_DICT:
    case TI_SPEC_REMATCH:
        return 0;
    case TI_SPEC_INT_RANGE:
        return field__auto_convert_int(val, e);
    case TI_SPEC_FLOAT_RANGE:
        return field__auto_convert_float(val, e);
    case TI_SPEC_STR_RANGE:
    case TI_SPEC_UTF8_RANGE:
        return 0;
    case TI_SPEC_TYPE:
    case TI_SPEC_ARR_TYPE:
        assert(0);  /* both are only for wrap-only type */
    }

    assert(spec >= TI_ENUM_ID_FLAG);
    return ti_val_is_member(*val)
        ? 0
        : field__auto_convert_enum(val, collection, spec, e);
}

int ti_field_auto_convert(
        ti_field_t *field,
        ti_val_t **val,
        ti_thing_t *parent,
        ex_t *e)
{
    if (parent->collection && field__auto_convert(
            val,
            parent->collection,
            field->spec,
            field->nested_spec,
            e))
    {
        ex_t e_;
        ex_setn(&e_, e->nr, e->msg, e->n);
        ex_set(e, e_.nr,
            "mismatch in type `%s`; "
            "conversion error for property `%s`: %s",
            field->type->name,
            field->name->str,
            e_.msg);
    }
    return e->nr;
}

/*
 * Returns 0 if the given value is valid for this field
 */
int ti_field_make_assignable(
        ti_field_t *field,
        ti_val_t **val,
        ti_thing_t *parent,  /* may be NULL */
        ex_t *e)
{
    uint16_t spec = field->spec & TI_SPEC_MASK_NILLABLE;

    if ((field->flags & TI_FIELD_FLAG_RO) &&
        parent &&
        vec_get(parent->items.values, field->idx))
        goto read_only_error;

    if (spec < TI_SPEC_ANY)
    {
        /*
         * Just compare the specification with the type since the nillable
         * mask is removed the specification
         */
        if (parent && field->condition.rel)
        {
            ti_thing_t *relation = vec_get(parent->items.values, field->idx);
            ti_field_t *rfield = field->condition.rel->field;

            if (!ti_val_is_nil(*val) && (!ti_val_is_thing(*val) ||
                ((ti_thing_t *)*val)->type_id != spec))
                goto type_error;

            if (!parent->id && ti_val_is_thing(*val))
                goto relation_error;

            if (relation && relation->tp == TI_VAL_THING)
                rfield->condition.rel->del_cb(rfield, relation, parent);

            if (ti_val_is_thing(*val))
            {
                relation = (ti_thing_t *)*val;
                if (rfield->spec != TI_SPEC_SET)
                {
                    ti_thing_t *prev = \
                            VEC_get(relation->items.values, rfield->idx);
                    if (prev->tp == TI_VAL_THING)
                        field->condition.rel->del_cb(field, prev, relation);
                }

                rfield->condition.rel->add_cb(rfield, relation, parent);
            }

            return 0;
        }

        if (((field->spec & TI_SPEC_NILLABLE) && ti_val_is_nil(*val)) ||
            (ti_val_is_thing(*val) && ((ti_thing_t *)*val)->type_id == spec))
            return 0;

        goto type_error;
    }

    if ((field->spec & TI_SPEC_NILLABLE) && ti_val_is_nil(*val))
        return 0;

    switch ((ti_spec_enum_t) spec)
    {
    case TI_SPEC_ANY:
        switch ((ti_val_enum) (*val)->tp)
        {
        case TI_VAL_NIL:
        case TI_VAL_INT:
        case TI_VAL_FLOAT:
        case TI_VAL_BOOL:
        case TI_VAL_DATETIME:
        case TI_VAL_NAME:
        case TI_VAL_STR:
        case TI_VAL_BYTES:
        case TI_VAL_REGEX:
        case TI_VAL_THING:
        case TI_VAL_WRAP:
        case TI_VAL_ROOM:
        case TI_VAL_TASK:
            break;
        case TI_VAL_ARR:
            return field__varr_assign(field, (ti_varr_t **) val, parent, e);
        case TI_VAL_SET:
            return field__vset_assign(field, (ti_vset_t **) val, parent, e);
        case TI_VAL_DICT:
            return field__dict_assign(field, (ti_dict_t **) val, parent, e);
        case TI_VAL_ERROR:
        case TI_VAL_MEMBER:
        case TI_VAL_MPDATA:
            break;
        case TI_VAL_CLOSURE:
            return ti_closure_unbound((ti_closure_t *)*val, e);
        case TI_VAL_ANO:
        case TI_VAL_WANO:
        case TI_VAL_UUID:
        case TI_VAL_TEMPLATE:
            break;
        case TI_VAL_FUTURE:
        case TI_VAL_MODULE:
            goto future_module_error;
        }
        return 0;
    case TI_SPEC_OBJECT:
        if (ti_val_is_thing(*val))
            return field->nested_spec == TI_SPEC_ANY
                    ? 0
                    : field__thing_assign(field, (ti_thing_t *)*val, e);
        goto type_error;
    case TI_SPEC_RAW:
        if (ti_val_is_raw(*val))
            return 0;
        goto type_error;
    case TI_SPEC_STR:
        if (ti_val_is_str(*val))
            return 0;
        goto type_error;
    case TI_SPEC_UTF8:
        if (!ti_val_is_str(*val))
            goto type_error;
        if (!strx_is_utf8n(
                (const char *)((ti_raw_t *)*val)->data,
                ((ti_raw_t *)*val)->n))
            goto utf8_error;
        return 0;
    case TI_SPEC_BYTES:
        if (ti_val_is_bytes(*val))
            return 0;
        goto type_error;
    case TI_SPEC_INT:
        if (ti_val_is_int(*val))
            return 0;
        goto type_error;
    case TI_SPEC_UINT:
        if (!ti_val_is_int(*val))
            goto type_error;
        if (VINT(*val) < 0)
            goto uint_error;
        return 0;
    case TI_SPEC_PINT:
        if (!ti_val_is_int(*val))
            goto type_error;
        if (VINT(*val) <= 0)
            goto pint_error;
        return 0;
    case TI_SPEC_NINT:
        if (!ti_val_is_int(*val))
            goto type_error;
        if (VINT(*val) >= 0)
            goto nint_error;
        return 0;
    case TI_SPEC_FLOAT:
        if (ti_val_is_float(*val))
            return 0;
        goto type_error;
    case TI_SPEC_NUMBER:
        if (ti_val_is_number(*val))
            return 0;
        goto type_error;
    case TI_SPEC_BOOL:
        if (ti_val_is_bool(*val))
            return 0;
        goto type_error;
    case TI_SPEC_UUID:
        if (ti_val_is_uuid(*val))
            return 0;
        goto type_error;
    case TI_SPEC_TEMPLATE:
        if (ti_val_is_template(*val))
            return 0;
        goto type_error;
    case TI_SPEC_DATETIME:
        if (ti_val_is_datetime_strict(*val))
            return 0;
        goto type_error;
    case TI_SPEC_TIMEVAL:
        if (ti_val_is_timeval(*val))
            return 0;
        goto type_error;
    case TI_SPEC_REGEX:
        if (ti_val_is_regex(*val))
            return 0;
        goto type_error;
    case TI_SPEC_CLOSURE:
        if (ti_val_is_closure(*val))
            return ti_closure_unbound((ti_closure_t *)*val, e);
        goto type_error;
    case TI_SPEC_ERROR:
        if (ti_val_is_error(*val))
            return 0;
        goto type_error;
    case TI_SPEC_ROOM:
        if (ti_val_is_room(*val))
            return 0;
        goto type_error;
    case TI_SPEC_TASK:
        if (ti_val_is_task(*val))
            return 0;
        goto type_error;
    case TI_SPEC_EMAIL:
        if (!ti_val_is_str(*val))
            goto type_error;
        if (!ti_regex_test_or_empty(
                (ti_regex_t *)ti_val_borrow_re_email(),
                (ti_raw_t *)*val))
            goto email_error;
        return 0;
    case TI_SPEC_URL:
        if (!ti_val_is_str(*val))
            goto type_error;
        if (!ti_regex_test_or_empty(
                (ti_regex_t *)ti_val_borrow_re_url(),
                (ti_raw_t *)*val))
            goto url_error;
        return 0;
    case TI_SPEC_TEL:
        if (!ti_val_is_str(*val))
            goto type_error;
        if (!ti_regex_test_or_empty(
                (ti_regex_t *)ti_val_borrow_re_tel(),
                (ti_raw_t *)*val))
            goto tel_error;
        return 0;
    case TI_SPEC_ENUM:
        if (ti_val_is_member(*val) || ti_val_is_nil(*val))
            return 0;
        goto type_error;
    case TI_SPEC_ARR:
        if (ti_val_is_array(*val))
            return field__varr_assign(field, (ti_varr_t **) val, parent, e);
        goto type_error;
    case TI_SPEC_SET:
        if (ti_val_is_set(*val))
            return field__vset_assign(field, (ti_vset_t **) val, parent, e);
        goto type_error;
    case TI_SPEC_DICT:
        if (ti_val_is_dict(*val))
            return field__dict_assign(field, (ti_dict_t **) val, parent, e);
        goto type_error;
    case TI_SPEC_REMATCH:
        if (!ti_val_is_str(*val))
            goto type_error;
        if (!ti_regex_test(field->condition.re->regex, (ti_raw_t *)*val))
            goto re_error;
        return 0;
    case TI_SPEC_INT_RANGE:
        if (!ti_val_is_int(*val))
            goto type_error;
        if (VINT(*val) < field->condition.irange->mi ||
            VINT(*val) > field->condition.irange->ma)
            goto irange_error;
        return 0;
    case TI_SPEC_FLOAT_RANGE:
        if (!ti_val_is_float(*val))
            goto type_error;
        if (VFLOAT(*val) < field->condition.drange->mi ||
            VFLOAT(*val) > field->condition.drange->ma)
            goto drange_error;
        if (isnan(VFLOAT(*val)))
            goto nan_error;
        return 0;
    case TI_SPEC_STR_RANGE:
        if (!ti_val_is_str(*val))
            goto type_error;
        if (((ti_raw_t *)*val)->n < field->condition.srange->mi ||
            ((ti_raw_t *)*val)->n > field->condition.srange->ma)
            goto srange_error;
        return 0;
    case TI_SPEC_UTF8_RANGE:
        if (!ti_val_is_str(*val))
            goto type_error;
        if (!strx_is_utf8n(
                (const char *)((ti_raw_t *)*val)->data,
                ((ti_raw_t *)*val)->n))
            goto utf8_error;
        if (((ti_raw_t *)*val)->n < field->condition.srange->mi ||
            ((ti_raw_t *)*val)->n > field->condition.srange->ma)
            goto srange_error;
        return 0;
    case TI_SPEC_TYPE:
    case TI_SPEC_ARR_TYPE:
        assert(0);  /* both are only for wrap-only type */
    }

    assert(spec >= TI_ENUM_ID_FLAG);
    if (ti_spec_enum_eq_to_val(spec, *val))
        return 0;

    goto type_error;

future_module_error:
    ex_set(e, EX_TYPE_ERROR,
            "mismatch in type `%s`; "
            "property `%s` allows `any` type with the exception "
            "of the `"TI_VAL_FUTURE_S"` and `"TI_VAL_MODULE_S"` type",
            field->type->name,
            field->name->str);
    return e->nr;

irange_error:
    ex_set(e, EX_VALUE_ERROR,
            "mismatch in type `%s`; "
            "property `%s` requires an integer value between "
            "%"PRId64" and %"PRId64" (both inclusive)",
            field->type->name,
            field->name->str,
            field->condition.irange->mi,
            field->condition.irange->ma);
    return e->nr;

drange_error:
    ex_set(e, EX_VALUE_ERROR,
            "mismatch in type `%s`; "
            "property `%s` requires a float value between "
            "%f and %f (both inclusive)",
            field->type->name,
            field->name->str,
            field->condition.drange->mi,
            field->condition.drange->ma);
    return e->nr;


nan_error:
    ex_set(e, EX_VALUE_ERROR,
            "mismatch in type `%s`; "
            "property `%s` requires a float value between "
            "%f and %f but got nan (not a number)",
            field->type->name,
            field->name->str,
            field->condition.drange->mi,
            field->condition.drange->ma);
    return e->nr;

srange_error:
    if (field->condition.srange->ma == INT64_MAX)
        ex_set(e, EX_VALUE_ERROR,
                "mismatch in type `%s`; "
                "property `%s` requires a string with a length of at least "
                "%zu",
                field->type->name,
                field->name->str,
                field->condition.srange->mi);
    else if (field->condition.srange->mi == field->condition.srange->ma)
        ex_set(e, EX_VALUE_ERROR,
                "mismatch in type `%s`; "
                "property `%s` requires a string with a length "
                "of %zu",
                field->type->name,
                field->name->str,
                field->condition.srange->mi);
    else
        ex_set(e, EX_VALUE_ERROR,
                "mismatch in type `%s`; "
                "property `%s` requires a string with a length "
                "between %zu and %zu (both inclusive)",
                field->type->name,
                field->name->str,
                field->condition.srange->mi,
                field->condition.srange->ma);
    return e->nr;

re_error:
    if (field->condition.re->regex == (ti_regex_t *)ti_val_borrow_re_email())
        goto email_error;
    else if (field->condition.re->regex == (ti_regex_t *)ti_val_borrow_re_url())
        goto url_error;
    else if (field->condition.re->regex == (ti_regex_t *)ti_val_borrow_re_tel())
        goto tel_error;
    else
        ex_set(e, EX_VALUE_ERROR,
            "mismatch in type `%s`; "
            "property `%s` has a requirement to match pattern %.*s",
            field->type->name,
            field->name->str,
            field->condition.re->regex->pattern->n,
            (const char *)field->condition.re->regex->pattern->data);
    return e->nr;

uint_error:
    ex_set(e, EX_VALUE_ERROR,
            "mismatch in type `%s`; "
            "property `%s` only accepts integer values "
            "greater than or equal to 0",
            field->type->name,
            field->name->str);
    return e->nr;

pint_error:
    ex_set(e, EX_VALUE_ERROR,
            "mismatch in type `%s`; "
            "property `%s` only accepts positive integer values",
            field->type->name,
            field->name->str);
    return e->nr;

nint_error:
    ex_set(e, EX_VALUE_ERROR,
            "mismatch in type `%s`; "
            "property `%s` only accepts negative integer values",
            field->type->name,
            field->name->str);
    return e->nr;

utf8_error:
    ex_set(e, EX_VALUE_ERROR,
            "mismatch in type `%s`; "
            "property `%s` only accepts valid UTF8 data",
            field->type->name,
            field->name->str);
    return e->nr;

email_error:
    ex_set(e, EX_VALUE_ERROR,
            "mismatch in type `%s`; "
            "property `%s` only accepts an email address",
            field->type->name,
            field->name->str);
    return e->nr;

url_error:
    ex_set(e, EX_VALUE_ERROR,
            "mismatch in type `%s`; "
            "property `%s` only accepts a URL",
            field->type->name,
            field->name->str);
    return e->nr;

tel_error:
    ex_set(e, EX_VALUE_ERROR,
            "mismatch in type `%s`; "
            "property `%s` only accepts a telephone number",
            field->type->name,
            field->name->str);
    return e->nr;

type_error:
    ex_set(e, EX_TYPE_ERROR,
            "mismatch in type `%s`; "
            "type `%s` is invalid for property `%s` with definition `%.*s`",
            field->type->name,
            ti_val_str(*val),
            field->name->str,
            field->spec_raw->n, (const char *)field->spec_raw->data);
    return e->nr;

relation_error:
    ex_set(e, EX_TYPE_ERROR,
            "mismatch in type `%s` on property `%s`; "
            "relations must be created using a property "
            "on a stored thing (a thing with an Id)",
            field->type->name,
            field->name->str);
    return e->nr;

read_only_error:
    ex_set(e, EX_OPERATION,
            "mismatch in type `%s`; property `%s` is read-only",
            field->type->name,
            field->name->str);
    return e->nr;
}

/*
 * Used for wrapping
 */
_Bool ti_field_maps_to_val(ti_field_t *field, ti_val_t *val)
{
    uint16_t spec = field->spec;

    if ((field->flags & TI_FIELD_FLAG_SKIP_FALSE) && !ti_val_as_bool(val))
        return false;

    if (ti_val_is_nil(val))
    {
        if (field->flags & TI_FIELD_FLAG_SKIP_NIL)
            return false;
        if (spec & TI_SPEC_NILLABLE)
            return true;
    }

    spec &= TI_SPEC_MASK_NILLABLE;

    if (spec >= TI_ENUM_ID_FLAG)
        return ti_spec_enum_eq_to_val(spec, val);

    if (ti_val_is_member(val))
    {
        if (spec == TI_SPEC_ENUM)
            return true;

        val = (field->flags & TI_FIELD_FLAG_ENAME)
            ? (ti_val_t *)((ti_member_t *)val)->name
            : VMEMBER(val);
    }

    switch ((ti_spec_enum_t) spec)
    {
    case TI_SPEC_ANY:
        return true;
    case TI_SPEC_OBJECT:
        return (ti_val_is_thing(val) &&
                field__maps_restricted(field, (ti_thing_t *)val));
    case TI_SPEC_RAW:
        return ti_val_is_raw(val);
    case TI_SPEC_STR:
        return ti_val_is_str(val);
    case TI_SPEC_UTF8:
        return ti_val_is_str(val) && strx_is_utf8n(
                (const char *)((ti_raw_t *)val)->data,
                ((ti_raw_t *)val)->n);
    case TI_SPEC_BYTES:
        return ti_val_is_bytes(val);
    case TI_SPEC_INT:
        return ti_val_is_int(val);
    case TI_SPEC_UINT:
        return ti_val_is_int(val) && VINT(val) >= 0;
    case TI_SPEC_PINT:
        return ti_val_is_int(val) && VINT(val) > 0;
    case TI_SPEC_NINT:
        return ti_val_is_int(val) && VINT(val) < 0;
    case TI_SPEC_FLOAT:
        return ti_val_is_float(val);
    case TI_SPEC_NUMBER:
        return ti_val_is_number(val);
    case TI_SPEC_BOOL:
        return ti_val_is_bool(val);
    case TI_SPEC_UUID:
        return ti_val_is_uuid(val);
    case TI_SPEC_TEMPLATE:
        return ti_val_is_template(val);
    case TI_SPEC_DATETIME:
    case TI_SPEC_TIMEVAL:
        return ti_val_is_datetime(val);
    case TI_SPEC_REGEX:
        return ti_val_is_regex(val);
    case TI_SPEC_CLOSURE:
        return ti_val_is_closure(val);
    case TI_SPEC_ERROR:
        return ti_val_is_error(val);
    case TI_SPEC_ROOM:
        return ti_val_is_room(val);
    case TI_SPEC_TASK:
        return ti_val_is_task(val);
    case TI_SPEC_EMAIL:
        return ti_val_is_str(val) && ti_regex_test_or_empty(
                (ti_regex_t *)ti_val_borrow_re_email(),
                (ti_raw_t *)val);
    case TI_SPEC_URL:
        return ti_val_is_str(val) && ti_regex_test_or_empty(
                (ti_regex_t *)ti_val_borrow_re_url(),
                (ti_raw_t *)val);
    case TI_SPEC_TEL:
        return ti_val_is_str(val) && ti_regex_test_or_empty(
                (ti_regex_t *)ti_val_borrow_re_tel(),
                (ti_raw_t *)val);
    case TI_SPEC_ENUM:
        return (ti_val_is_member(val) || ti_val_is_nil(val));
    case TI_SPEC_ARR:
        /* we can map a set to an array */
        return ((
            ti_val_is_array(val) &&
            field__maps_arr_to_arr(field, (ti_varr_t *)val)
        ) || (
            ti_val_is_set(val) &&
            field__maps_set_to_arr(field)
        ) || (
            ti_val_is_dict(val) &&
            field__maps_dict_to_arr(field, (ti_dict_t *)val)
        ));
    case TI_SPEC_SET:
        return ti_val_is_set(val);
    case TI_SPEC_DICT:
        return (
            ti_val_is_dict(val) &&
            field__maps_dict_to_dict(field, (ti_dict_t *)val)
        );
    case TI_SPEC_REMATCH:
        return (ti_val_is_str(val) &&
                ti_regex_test(field->condition.re->regex, (ti_raw_t *)val));
    case TI_SPEC_INT_RANGE:
        return (ti_val_is_int(val) &&
                VINT(val) >= field->condition.irange->mi &&
                VINT(val) <= field->condition.irange->ma);
    case TI_SPEC_FLOAT_RANGE:
        return (ti_val_is_float(val) &&
                VFLOAT(val) >= field->condition.drange->mi &&
                VFLOAT(val) <= field->condition.drange->ma &&
                !isnan(VFLOAT(val)));
    case TI_SPEC_STR_RANGE:
        return (ti_val_is_str(val) &&
                ((ti_raw_t *)val)->n >= field->condition.srange->mi &&
                ((ti_raw_t *)val)->n <= field->condition.srange->ma);
    case TI_SPEC_UTF8_RANGE:
        return (ti_val_is_str(val) && strx_is_utf8n(
                (const char *)((ti_raw_t *)val)->data,
                ((ti_raw_t *)val)->n) &&
                ((ti_raw_t *)val)->n >= field->condition.srange->mi &&
                ((ti_raw_t *)val)->n <= field->condition.srange->ma);
    case TI_SPEC_TYPE:
        return ti_val_is_thing(val);
    case TI_SPEC_ARR_TYPE:
        return ((
            ti_val_is_array(val) &&
            field__maps_arr_to_type((ti_varr_t *)val)
        ) || ti_val_is_set(val) || (
            ti_val_is_dict(val) &&
            field__maps_dict_to_type((ti_dict_t *)val)
        ));
    }

    /* any *thing* can be mapped */
    return ti_val_is_thing(val);
}

/*
 * Used for wrapping
 */
static _Bool field__maps_to_nested(ti_field_t *t_field, ti_field_t *f_field)
{
    uint16_t t_spec, f_spec;

    /* both the t_field and f_field are either a set or array */

    if (t_field->nested_spec == TI_SPEC_ANY)
        return true;

    if (    (~t_field->nested_spec & TI_SPEC_NILLABLE) &&
            (f_field->nested_spec & TI_SPEC_NILLABLE))
        return false;

    t_spec = t_field->nested_spec & TI_SPEC_MASK_NILLABLE;
    f_spec = f_field->nested_spec & TI_SPEC_MASK_NILLABLE;

    if (t_spec >= TI_ENUM_ID_FLAG)
        return t_spec == f_spec;

    if (f_spec >= TI_ENUM_ID_FLAG)
    {
        if (t_spec == TI_SPEC_ENUM)
            return true;

        if (t_field->flags & TI_FIELD_FLAG_ENAME)
        {
            f_spec = TI_SPEC_STR;
        }
        else
        {
            ti_enum_t *enum_ = ti_enums_by_id(
                f_field->type->types->collection->enums,
                f_spec & TI_ENUM_ID_MASK);
            f_spec = ti_enum_spec(enum_);
        }
    }

    if (t_spec == f_spec)
        return true;

    switch ((ti_spec_enum_t) t_spec)
    {
    case TI_SPEC_ANY:
        return true;       /* already checked */
    case TI_SPEC_OBJECT:
        return  f_spec < TI_SPEC_ANY || ti_spec_is_set(f_field->spec);
    case TI_SPEC_RAW:
        return (f_spec == TI_SPEC_STR ||
                f_spec == TI_SPEC_UTF8 ||
                f_spec == TI_SPEC_BYTES ||
                f_spec == TI_SPEC_EMAIL ||
                f_spec == TI_SPEC_URL ||
                f_spec == TI_SPEC_TEL);
    case TI_SPEC_INT:
        return (f_spec == TI_SPEC_UINT ||
                f_spec == TI_SPEC_PINT ||
                f_spec == TI_SPEC_NINT);
    case TI_SPEC_UINT:
        return f_spec == TI_SPEC_PINT;
    case TI_SPEC_NUMBER:
        return (f_spec == TI_SPEC_INT ||
                f_spec == TI_SPEC_UINT ||
                f_spec == TI_SPEC_PINT ||
                f_spec == TI_SPEC_NINT ||
                f_spec == TI_SPEC_FLOAT);
    case TI_SPEC_STR:
        return (f_spec == TI_SPEC_UTF8 ||
                f_spec == TI_SPEC_EMAIL ||
                f_spec == TI_SPEC_URL ||
                f_spec == TI_SPEC_TEL);
    case TI_SPEC_DATETIME:
    case TI_SPEC_TIMEVAL:
        return (f_spec == TI_SPEC_DATETIME ||
                f_spec == TI_SPEC_TIMEVAL);
    case TI_SPEC_UTF8:
    case TI_SPEC_BYTES:
    case TI_SPEC_PINT:
    case TI_SPEC_NINT:
    case TI_SPEC_FLOAT:
    case TI_SPEC_BOOL:
    case TI_SPEC_UUID:
    case TI_SPEC_TEMPLATE:
    case TI_SPEC_REGEX:
    case TI_SPEC_CLOSURE:
    case TI_SPEC_ERROR:
    case TI_SPEC_ROOM:
    case TI_SPEC_TASK:
    case TI_SPEC_EMAIL:
    case TI_SPEC_URL:
    case TI_SPEC_TEL:
    case TI_SPEC_ENUM:
    case TI_SPEC_ARR:
    case TI_SPEC_SET:
    case TI_SPEC_DICT:
    case TI_SPEC_REMATCH:
    case TI_SPEC_INT_RANGE:
    case TI_SPEC_FLOAT_RANGE:
    case TI_SPEC_STR_RANGE:
    case TI_SPEC_UTF8_RANGE:
    case TI_SPEC_TYPE:
    case TI_SPEC_ARR_TYPE:
        return false;  /* exact match will not reach this */
    }

    assert(t_spec < TI_SPEC_ANY);  /* enumerators are already checked */

    return f_spec < TI_SPEC_ANY ||
           f_spec == TI_SPEC_OBJECT ||
           ti_spec_is_set(f_field->spec);
}

/*
 * Used for wrapping
 */
_Bool ti_field_maps_to_field(ti_field_t *t_field, ti_field_t *f_field)
{
    uint16_t t_spec, f_spec;
    assert(t_field->name == f_field->name);

    /* return 0 when `to` accepts `any` */
    if (t_field->spec == TI_SPEC_ANY)
        return true;

    /* if `to` does not accept `nil`, and from does, this is an error */
    if (    (~t_field->spec & TI_SPEC_NILLABLE) &&
            (f_field->spec & TI_SPEC_NILLABLE))
        return false;

    t_spec = t_field->spec & TI_SPEC_MASK_NILLABLE;
    f_spec = f_field->spec & TI_SPEC_MASK_NILLABLE;

    if (t_spec >= TI_ENUM_ID_FLAG)
        return t_spec == f_spec;

    if (f_spec >= TI_ENUM_ID_FLAG)
    {
        if (t_spec == TI_SPEC_ENUM)
            return true;

        if (t_field->flags & TI_FIELD_FLAG_ENAME)
        {
            f_spec = TI_SPEC_STR;
        }
        else
        {
            ti_enum_t *enum_ = ti_enums_by_id(
                f_field->type->types->collection->enums,
                f_spec & TI_ENUM_ID_MASK);
            f_spec = ti_enum_spec(enum_);
        }
    }

    switch ((ti_spec_enum_t) t_spec)
    {
    case TI_SPEC_ANY:
        return true;       /* already checked */
    case TI_SPEC_OBJECT:
        return (f_spec == TI_SPEC_OBJECT ||
                f_spec < TI_SPEC_ANY);
    case TI_SPEC_RAW:
        return (f_spec == TI_SPEC_RAW ||
                f_spec == TI_SPEC_STR ||
                f_spec == TI_SPEC_UTF8 ||
                f_spec == TI_SPEC_BYTES ||
                f_spec == TI_SPEC_EMAIL ||
                f_spec == TI_SPEC_URL ||
                f_spec == TI_SPEC_TEL ||
                f_spec == TI_SPEC_REMATCH ||
                f_spec == TI_SPEC_STR_RANGE ||
                f_spec == TI_SPEC_UTF8_RANGE);
    case TI_SPEC_STR:
        return (f_spec == TI_SPEC_STR ||
                f_spec == TI_SPEC_UTF8 ||
                f_spec == TI_SPEC_EMAIL ||
                f_spec == TI_SPEC_URL ||
                f_spec == TI_SPEC_TEL ||
                f_spec == TI_SPEC_REMATCH ||
                f_spec == TI_SPEC_STR_RANGE ||
                f_spec == TI_SPEC_UTF8_RANGE);
    case TI_SPEC_UTF8:
        return (f_spec == TI_SPEC_UTF8 ||
                f_spec == TI_SPEC_UTF8_RANGE);
    case TI_SPEC_BYTES:
        return f_spec == t_spec;
    case TI_SPEC_INT:
        return (f_spec == TI_SPEC_INT ||
                f_spec == TI_SPEC_UINT ||
                f_spec == TI_SPEC_PINT ||
                f_spec == TI_SPEC_NINT ||
                f_spec == TI_SPEC_INT_RANGE);
    case TI_SPEC_UINT:
        return (
            f_spec == TI_SPEC_UINT ||
            f_spec == TI_SPEC_PINT ||
            (f_spec == TI_SPEC_INT_RANGE && f_field->condition.irange->mi >= 0)
        );
    case TI_SPEC_PINT:
        return (
            f_spec == TI_SPEC_PINT ||
            (f_spec == TI_SPEC_INT_RANGE && f_field->condition.irange->mi > 0)
        );
    case TI_SPEC_NINT:
        return (
            f_spec == TI_SPEC_NINT ||
            (f_spec == TI_SPEC_INT_RANGE && f_field->condition.irange->ma < 0)
        );
    case TI_SPEC_FLOAT:
        return (f_spec == TI_SPEC_FLOAT ||
                f_spec == TI_SPEC_FLOAT_RANGE);
    case TI_SPEC_NUMBER:
        return (f_spec == TI_SPEC_NUMBER ||
                f_spec == TI_SPEC_FLOAT ||
                f_spec == TI_SPEC_INT ||
                f_spec == TI_SPEC_UINT ||
                f_spec == TI_SPEC_PINT ||
                f_spec == TI_SPEC_NINT ||
                f_spec == TI_SPEC_INT_RANGE ||
                f_spec == TI_SPEC_FLOAT_RANGE);
    case TI_SPEC_BOOL:
    case TI_SPEC_UUID:
    case TI_SPEC_TEMPLATE:
        return f_spec == t_spec;
    case TI_SPEC_DATETIME:
    case TI_SPEC_TIMEVAL:
        return (f_spec == TI_SPEC_DATETIME ||
                f_spec == TI_SPEC_TIMEVAL);
    case TI_SPEC_REGEX:
    case TI_SPEC_CLOSURE:
    case TI_SPEC_ERROR:
    case TI_SPEC_ROOM:
    case TI_SPEC_TASK:
    case TI_SPEC_EMAIL:
    case TI_SPEC_URL:
    case TI_SPEC_TEL:
    case TI_SPEC_ENUM:
        return f_spec == t_spec;
    case TI_SPEC_ARR:
        return (
            (f_spec == TI_SPEC_ARR ||
             f_spec == TI_SPEC_SET ||
             f_spec == TI_SPEC_DICT) &&
            field__maps_to_nested(t_field, f_field)
        );
    case TI_SPEC_SET:
        return f_spec == TI_SPEC_SET;
    case TI_SPEC_DICT:
        return (
            f_spec == TI_SPEC_DICT &&
            field__maps_dict_keys(t_field, f_field) &&
            field__maps_to_nested(t_field, f_field)
        );
    case TI_SPEC_REMATCH:
        return f_spec == TI_SPEC_REMATCH && ti_regex_eq(
                        t_field->condition.re->regex,
                        f_field->condition.re->regex);
    case TI_SPEC_INT_RANGE:
        return (
            f_spec == TI_SPEC_INT_RANGE &&
            f_field->condition.irange->mi >= t_field->condition.irange->mi &&
            f_field->condition.irange->ma <= t_field->condition.irange->ma);
    case TI_SPEC_FLOAT_RANGE:
        return (
            f_spec == TI_SPEC_FLOAT_RANGE &&
            f_field->condition.drange->mi >= t_field->condition.drange->mi &&
            f_field->condition.drange->ma <= t_field->condition.drange->ma);
    case TI_SPEC_STR_RANGE:
        return (
            (f_spec == TI_SPEC_STR_RANGE || f_spec == TI_SPEC_UTF8_RANGE) &&
            f_field->condition.srange->mi >= t_field->condition.srange->mi &&
            f_field->condition.srange->ma <= t_field->condition.srange->ma);
    case TI_SPEC_UTF8_RANGE:
        return (
            f_spec == TI_SPEC_UTF8_RANGE &&
            f_field->condition.srange->mi >= t_field->condition.srange->mi &&
            f_field->condition.srange->ma <= t_field->condition.srange->ma);
    case TI_SPEC_TYPE:
        return f_spec < TI_SPEC_ANY || f_spec == TI_SPEC_OBJECT;
    case TI_SPEC_ARR_TYPE:
        return (
            f_spec == TI_SPEC_SET ||
            (f_spec == TI_SPEC_ARR && ti_spec_is_thing(f_field->nested_spec)) ||
            (f_spec == TI_SPEC_DICT && ti_spec_is_thing(f_field->nested_spec))
        );
    }

    assert(t_spec < TI_SPEC_ANY);

    return f_spec < TI_SPEC_ANY || f_spec == TI_SPEC_OBJECT;
}

static int field__nested_to_pk(ti_field_t *field, msgpack_packer *pk)
{
    ti_type_t *type = field->condition.type;
    size_t size = type->fields->n + type->methods->n + !!type->idname;

    if ((field->spec & TI_SPEC_MASK_NILLABLE) == TI_SPEC_ARR_TYPE &&
        msgpack_pack_array(pk, 1))
        return -1;

    if (msgpack_pack_map(pk, size))
        return -1;

    if (type->idname && (
        mp_pack_strn(pk, type->idname->str, type->idname->n) ||
        mp_pack_strn(pk, "#", 1)))
        return -1;

    for (vec_each(type->fields, ti_field_t, f))
    {
        if (mp_pack_strn(pk, f->name->str, f->name->n))
            return -1;

        if ((f->spec & TI_SPEC_MASK_NILLABLE) == TI_SPEC_TYPE ||
            (f->spec & TI_SPEC_MASK_NILLABLE) == TI_SPEC_ARR_TYPE)
            return field__nested_to_pk(f, pk);

        if (mp_pack_strn(pk, f->spec_raw->data, f->spec_raw->n))
            return -1;
    }

    for (vec_each(type->methods, ti_method_t, m))
    {
        ti_raw_t *def = ti_method_def(m);
        if (!def ||
            mp_pack_strn(pk, m->name->str, m->name->n) ||
            mp_pack_strn(pk, def->data, def->n))
            return -1;
    }
    return 0;
}

ti_raw_t *ti_field_nested_to_mpdata(ti_field_t *field)
{
    ti_raw_t *raw;
    msgpack_packer pk;
    msgpack_sbuffer buffer;

    mp_sbuffer_alloc_init(&buffer, sizeof(ti_raw_t), sizeof(ti_raw_t));
    msgpack_packer_init(&pk, &buffer, msgpack_sbuffer_write);

    if (field__nested_to_pk(field, &pk))
    {
        msgpack_sbuffer_destroy(&buffer);
        return NULL;
    }

    raw = (ti_raw_t *)buffer.data;
    ti_raw_init(raw, TI_VAL_MPDATA, buffer.size);

    return raw;
}

typedef struct
{
    ti_field_t *field;
    ti_val_t **vaddr;
    uint16_t type_id;
    ex_t e;
} field__add_t;

static int field__add(ti_thing_t *thing, field__add_t *w)
{
    if (thing->type_id != w->type_id)
        return 0;

    /* closure is already unbound, so only a memory exception can occur */
    if (ti_val_make_assignable(w->vaddr, thing, w->field, &w->e) ||
        vec_push(&thing->items.values, *w->vaddr))
        return 1;

    ti_incref(*w->vaddr);
    return 0;
}

/*
 * Use only when adding a new field, to update the existing things;
 *
 * warn: ti_val_gen_ids() must have used on the given value before using this
 *       function
 * error: can only fail in case of a memory allocation error
 */
int ti_field_init_things(ti_field_t *field, ti_val_t **vaddr)
{
    assert(field == vec_last(field->type->fields));
    int rc;
    field__add_t addjob = {
            .field = field,
            .vaddr = vaddr,
            .type_id = field->type->type_id,
            .e = {0}
    };

    rc = imap_walk(
            field->type->types->collection->things,
            (imap_cb) field__add,
            &addjob);
    rc = rc ? rc : ti_gc_walk(
            field->type->types->collection->gc,
            (queue_cb) field__add,
            &addjob);

    return rc;
}

typedef struct
{
    ti_field_t *field;
    ti_field_t *ofield;
    ex_t *e;
} field__type_rel_chk_t;

static int field__type_rel_chk(
        ti_thing_t *thing,
        ti_field_t *field,
        ti_field_t *ofield,
        ex_t *e)
{
    ti_thing_t *me, *othing = VEC_get(thing->items.values, field->idx);
    if (othing->tp == TI_VAL_NIL)
        return 0;

    me = VEC_get(othing->items.values, ofield->idx);
    if (me->tp == TI_VAL_NIL || me == thing)
        return 0;

    if (thing->id)
        ex_set(e, EX_TYPE_ERROR,
            "failed to create relation; "
            "property `%s` on "TI_THING_ID" is referring to "TI_THING_ID
            " while property `%s` on "TI_THING_ID" is "
            "referring to "TI_THING_ID,
            field->name->str, thing->id, othing->id,
            ofield->name->str, othing->id, me->id);
    else
        ex_set(e, EX_TYPE_ERROR,
            "failed to create relation; "
            "property `%s` on a `thing` is referring to a second `thing` "
            "while property `%s` on that second thing is referring to "
            "a third `thing`",
            field->name->str, ofield->name->str);
    return e->nr;
}

static int field__type_rel_chk_cb(ti_thing_t *thing, field__type_rel_chk_t *w)
{
    /* check type_id, as here we may get an object.
     * (Objects do not use via.type)
     */
    if (thing->type_id == w->field->type->type_id &&
        field__type_rel_chk(thing, w->field, w->ofield, w->e))
        return w->e->nr;

    /* the fields may be different but of the same type, therefore
     * the code must bubble down and also check the "set" below.
     */
    return thing->type_id == w->ofield->type->type_id
        ? field__type_rel_chk(thing, w->ofield, w->field, w->e)
        : 0;
}

typedef struct
{
    imap_t *collect;
    ti_field_t *field;
    ti_field_t *ofield;
    ti_thing_t *parent;
    ex_t *e;
} field__set_rel_chk_t;

static int field__set_rel_cb(ti_thing_t *thing, field__set_rel_chk_t *w)
{
    ti_thing_t *other = VEC_get(thing->items.values, w->field->idx);
    if (other->tp == TI_VAL_THING && other != w->parent)
    {
        if (thing->id)
            ex_set(w->e, EX_TYPE_ERROR,
                    "failed to create relation; "
                    "thing "TI_THING_ID" belongs to a set `%s` on "TI_THING_ID
                    " but is referring to "TI_THING_ID,
                    thing->id, w->ofield->name->str, w->parent->id, other->id);
        else
            ex_set(w->e, EX_TYPE_ERROR,
                    "failed to create relation; "
                    "at least one thing belongs to a set (`%s.%s`) of a "
                    "different thing than the thing it is referring "
                    "to (`%s.%s`)",
                    w->ofield->type->name, w->ofield->name->str,
                    w->field->type->name, w->field->name->str);
        return w->e->nr;
    }

    switch (imap_add(w->collect, ti_thing_key(thing), thing))
    {
    case IMAP_SUCCESS:
        return 0;
    case IMAP_ERR_EXIST:
        if (thing->id)
            ex_set(w->e, EX_TYPE_ERROR,
                    "failed to create relation; "
                    "thing "TI_THING_ID" belongs to at least two "
                    "different sets; (property `%s` on type `%s`)",
                    thing->id, w->ofield->name->str, w->ofield->type->name);
        else
            ex_set(w->e, EX_TYPE_ERROR,
                    "failed to create relation; "
                    "at least one thing belongs to at least two "
                    "different sets; (property `%s` on type `%s`)",
                    w->ofield->name->str, w->ofield->type->name);
        return w->e->nr;
    case IMAP_ERR_ALLOC:
        ex_set_mem(w->e);
    }
    return w->e->nr;
}

static int field__set_rel_chk_cb(ti_thing_t *thing, field__set_rel_chk_t *w)
{
    if (thing->type_id == w->ofield->type->type_id)
    {
        w->parent = thing;
        ti_vset_t *vset = VEC_get(thing->items.values, w->ofield->idx);
        return imap_walk(vset->imap, (imap_cb) field__set_rel_cb, w);
    }
    return 0;
}

static int field__walk_things(
        vec16_t *vars,
        ti_collection_t *collection,
        imap_cb cb,
        void *w)
{
    return (
        (vars && ti_query_vars_walk(vars, collection, (imap_cb) cb, w)) ||
        imap_walk(collection->things, (imap_cb) cb, w) ||
        ti_gc_walk(collection->gc, (queue_cb) cb, w)
    );
}

static int field__non_id_chk(ti_thing_t *thing, field__set_rel_chk_t *w)
{
    if (thing->id)
        return 0;

    ex_set(w->e, EX_TYPE_ERROR,
            "failed to create relation; "
            "relations must be created using a property "
            "on a stored thing (a thing with an Id)");
    return w->e->nr;
}

int ti_field_relation_check(
        ti_field_t *field,
        ti_field_t *ofield,
        vec16_t *vars,
        ex_t *e)
{
    ti_collection_t *collection = field->type->types->collection;

    if (vars)
    {
        field__set_rel_chk_t w = {
                .collect = NULL,
                .field = field,
                .ofield = ofield,
                .e = e,
        };
        if (ti_query_vars_walk(
                vars,
                collection,
                (imap_cb) field__non_id_chk,
                &w))
            return e->nr;
    }

    if (field->spec == TI_SPEC_SET && ofield->spec == TI_SPEC_SET)
        return 0;

    if (field->spec != TI_SPEC_SET && ofield->spec != TI_SPEC_SET)
    {
        field__type_rel_chk_t w = {
                .field = field,
                .ofield = ofield,
                .e = e,
        };

        if (field__walk_things(
                vars,
                collection,
                (imap_cb) field__type_rel_chk_cb,
                &w) && !e->nr)
            ex_set_mem(e);
        return e->nr;
    }

    if (field->spec == TI_SPEC_SET)
    {
        ti_field_t *tmp = field;
        field = ofield;
        ofield = tmp;
    }

    field__set_rel_chk_t w = {
            .collect = imap_create(),
            .field = field,
            .ofield = ofield,
            .e = e,
    };

    if (!w.collect)
    {
        ex_set_mem(e);
        return e->nr;
    }

    if (field__walk_things(
            vars,
            collection,
            (imap_cb) field__set_rel_chk_cb,
            &w) && !e->nr)
        ex_set_mem(e);

    imap_destroy(w.collect, NULL);
    return e->nr;
}

typedef struct
{
    ti_field_t *field;
    ti_field_t *ofield;
} field__rel_t;

typedef struct
{
    ti_field_t *field;
    ti_thing_t *relation;
} field__rel_set_t;

static int field__rel_set_add(ti_thing_t *thing, field__rel_set_t *w)
{
    w->field->condition.rel->add_cb(w->field, thing, w->relation);
    return 0;
}

static int field__rel_set_cb(ti_thing_t *thing, field__rel_t *w)
{
    if (thing->type_id == w->field->type->type_id)
    {
        ti_vset_t *vset = VEC_get(thing->items.values, w->field->idx);
        field__rel_set_t r = {
                .field = w->ofield,
                .relation = thing,
        };
        (void) imap_walk(vset->imap, (imap_cb) field__rel_set_add, &r);
        /* the fields may be different but of the same type, therefore
         * the code must bubble down and also check the "set" below.
         */
    }

    if (thing->type_id == w->ofield->type->type_id)
    {
        ti_vset_t *vset = VEC_get(thing->items.values, w->ofield->idx);
        field__rel_set_t r = {
                .field = w->field,
                .relation = thing,
        };
        return imap_walk(vset->imap, (imap_cb) field__rel_set_add, &r);
    }

    return 0;
}

static int field__rel_type_cb(ti_thing_t *thing, field__rel_t *w)
{
    if (thing->type_id == w->field->type->type_id)
    {
        ti_thing_t *relation = VEC_get(thing->items.values, w->field->idx);
        if (relation->tp == TI_VAL_THING)
            w->ofield->condition.rel->add_cb(w->ofield, relation, thing);
        /* the fields may be different but of the same type, therefore
         * the code must bubble down and also check the "set" below.
         */
    }

    if (thing->type_id == w->ofield->type->type_id)
    {
        ti_thing_t *relation = VEC_get(thing->items.values, w->ofield->idx);
        if (relation->tp == TI_VAL_THING)
            w->field->condition.rel->add_cb(w->field, relation, thing);
    }
    return 0;
}

static int field__rel_st_cb(ti_thing_t *thing, field__rel_t *w)
{
    if (thing->type_id == w->field->type->type_id)
    {
        ti_thing_t *relation = VEC_get(thing->items.values, w->field->idx);
        if (relation->tp == TI_VAL_THING)
            w->ofield->condition.rel->add_cb(w->ofield, relation, thing);
        /* the fields may be different but of the same type, therefore
         * the code must bubble down and also check the "set" below.
         */
    }

    if (thing->type_id == w->ofield->type->type_id)
    {
        ti_vset_t *vset = VEC_get(thing->items.values, w->ofield->idx);
        field__rel_set_t r = {
                .field = w->field,
                .relation = thing,
        };
        return imap_walk(vset->imap, (imap_cb) field__rel_set_add, &r);
    }
    return 0;
}

int ti_field_relation_make(
        ti_field_t *field,
        ti_field_t *ofield,
        vec16_t *vars)   /* may be NULL */
{
    ti_collection_t *collection = field->type->types->collection;
    field__rel_t w = {
           .field = field,
           .ofield = ofield,
    };

    if (field->spec == TI_SPEC_SET && ofield->spec == TI_SPEC_SET)
    {
        return field__walk_things(
                vars,
                collection,
                (imap_cb) field__rel_set_cb,
                &w);
    }

    if (field->spec != TI_SPEC_SET && ofield->spec != TI_SPEC_SET)
    {
        return field__walk_things(
                vars,
                collection,
                (imap_cb) field__rel_type_cb,
                &w);
    }

    if (field->spec == TI_SPEC_SET)
    {
        w.ofield = field;
        w.field = ofield;
    }

    return field__walk_things(
            vars,
            collection,
            (imap_cb) field__rel_st_cb,
            &w);
}


int ti_field_interface(ti_field_t *field, msgpack_packer *pk)
{
    uint16_t spec = field->spec;
    uint16_t nested_spec = field->nested_spec;
    ti_collection_t *collection = field->type->types->collection;
    _Bool nillable = spec & TI_SPEC_NILLABLE;

    spec &= TI_SPEC_MASK_NILLABLE;
    if (spec < TI_SPEC_ANY)
    {
        ti_type_t *type = ti_types_by_id(collection->types, spec);
        if (!type)
            return mp_pack_str(pk, "any");
        ti_raw_t *tpname = type->rname;
        if (nillable)
            return mp_pack_fmt(pk, "(%.*s | nil)",
                (int)tpname->n, (const char *)tpname->data);
        return mp_pack_strn(pk, tpname->data, tpname->n);
    }
    switch ((ti_spec_enum_t) spec)
    {
    case TI_SPEC_ANY:
        return mp_pack_str(pk, "any");
    case TI_SPEC_OBJECT:
        if (nested_spec != TI_SPEC_ANY)
        {
            char buf[TI_NAME_MAX + 9];
            size_t n;
            const char *s = ti_spec_type_str(
                    nested_spec, collection, buf, sizeof(buf), &n);
            return nillable
                ? mp_pack_fmt(pk, "(thing<%.*s> | nil)", (int)n, s)
                : mp_pack_fmt(pk, "thing<%.*s>", (int)n, s);
        }
        return nillable
            ? mp_pack_str(pk, "(thing | typed | nil)")
            : mp_pack_str(pk, "(thing | typed)");
    case TI_SPEC_RAW:           return nillable
                                    ? mp_pack_str(pk, "(str | bytes | nil)")
                                    : mp_pack_str(pk, "(str | bytes)");
    case TI_SPEC_EMAIL:
    case TI_SPEC_URL:
    case TI_SPEC_TEL:
    case TI_SPEC_REMATCH:
    case TI_SPEC_STR_RANGE:
    case TI_SPEC_STR:
    case TI_SPEC_UTF8_RANGE:
    case TI_SPEC_UTF8:          return nillable
                                    ? mp_pack_str(pk, "(str | nil)")
                                    : mp_pack_str(pk, "str");
    case TI_SPEC_BYTES:         return nillable
                                    ? mp_pack_str(pk, "(bytes | nil)")
                                    : mp_pack_str(pk, "bytes");
    case TI_SPEC_INT_RANGE:
    case TI_SPEC_INT:
    case TI_SPEC_UINT:
    case TI_SPEC_PINT:
    case TI_SPEC_NINT:          return nillable
                                    ? mp_pack_str(pk, "(int | nil)")
                                    : mp_pack_str(pk, "int");
    case TI_SPEC_FLOAT_RANGE:
    case TI_SPEC_FLOAT:         return nillable
                                    ? mp_pack_str(pk, "(float | nil)")
                                    : mp_pack_str(pk, "float");
    case TI_SPEC_NUMBER:        return nillable
                                    ? mp_pack_str(pk, "(int | float | nil)")
                                    : mp_pack_str(pk, "(int | float)");
    case TI_SPEC_BOOL:          return nillable
                                    ? mp_pack_str(pk, "(bool | nil)")
                                    : mp_pack_str(pk, "bool");
    case TI_SPEC_UUID:          return nillable
                                    ? mp_pack_str(pk, "(uuid | nil)")
                                    : mp_pack_str(pk, "uuid");
    case TI_SPEC_TEMPLATE:      return nillable
                                    ? mp_pack_str(pk, "(template | nil)")
                                    : mp_pack_str(pk, "template");
    case TI_SPEC_ARR:
        if (nested_spec != TI_SPEC_ANY)
        {
            char buf[TI_NAME_MAX + 9];
            size_t n;
            const char *s = ti_spec_type_str(
                    nested_spec, collection, buf, sizeof(buf), &n);
            return nillable
                ? mp_pack_fmt(pk, "(list<%.*s> | nil)", (int)n, s)
                : mp_pack_fmt(pk, "list<%.*s>", (int)n, s);
        }
        return nillable
            ? mp_pack_str(pk, "(list | nil)")
            : mp_pack_str(pk, "list");
    case TI_SPEC_SET:
        if (nested_spec != TI_SPEC_ANY)
        {
            char buf[TI_NAME_MAX + 9];
            size_t n;
            const char *s = ti_spec_type_str(
                    nested_spec, collection, buf, sizeof(buf), &n);
            return nillable
                ? mp_pack_fmt(pk, "(set<%.*s> | nil)", (int)n, s)
                : mp_pack_fmt(pk, "set<%.*s>", (int)n, s);
        }
        return nillable
            ? mp_pack_str(pk, "(set | nil)")
            : mp_pack_str(pk, "set");
    case TI_SPEC_DICT:
    {
        uint16_t key_spec = field->condition.key->spec;
        if (nested_spec == TI_SPEC_ANY && key_spec == TI_SPEC_ANY)
            return nillable
                ? mp_pack_str(pk, "(dict | nil)")
                : mp_pack_str(pk, "dict");
        {
            char kbuf[TI_NAME_MAX + 9];
            char vbuf[TI_NAME_MAX + 9];
            size_t kn, vn;
            const char *ks = ti_spec_type_str(
                    key_spec, collection, kbuf, sizeof(kbuf), &kn);
            const char *vs = ti_spec_type_str(
                    nested_spec, collection, vbuf, sizeof(vbuf), &vn);
            return nillable
                ? mp_pack_fmt(pk, "(dict<%.*s:%.*s> | nil)", (int)kn, ks, (int)vn, vs)
                : mp_pack_fmt(pk, "dict<%.*s:%.*s>", (int)kn, ks, (int)vn, vs);
        }
    }
    case TI_SPEC_DATETIME:      return nillable
                                    ? mp_pack_str(pk, "(datetime | nil)")
                                    : mp_pack_str(pk, "datetime");
    case TI_SPEC_TIMEVAL:       return nillable
                                    ? mp_pack_str(pk, "(timeval | nil)")
                                    : mp_pack_str(pk, "timeval");
    case TI_SPEC_REGEX:         return nillable
                                    ? mp_pack_str(pk, "(regex | nil)")
                                    : mp_pack_str(pk, "regex");
    case TI_SPEC_CLOSURE:       return nillable
                                    ? mp_pack_str(pk, "(closure | nil)")
                                    : mp_pack_str(pk, "closure");
    case TI_SPEC_ERROR:         return nillable
                                    ? mp_pack_str(pk, "(error | nil)")
                                    : mp_pack_str(pk, "error");
    case TI_SPEC_ROOM:          return nillable
                                    ? mp_pack_str(pk, "(room | nil)")
                                    : mp_pack_str(pk, "room");
    case TI_SPEC_TASK:          return nillable
                                    ? mp_pack_str(pk, "(task | nil)")
                                    : mp_pack_str(pk, "task");
    case TI_SPEC_ENUM:          return nillable
                                    ? mp_pack_str(pk, "(enum | nil)")
                                    : mp_pack_str(pk, "enum");
    case TI_SPEC_TYPE:          return mp_pack_str(pk, "(thing | nil)");
    case TI_SPEC_ARR_TYPE:      return mp_pack_str(pk, "(list | nil)");
    }

    ti_enum_t *enu = ti_enums_by_id(collection->enums, spec & TI_ENUM_ID_MASK);
    if (!enu)
        return mp_pack_str(pk, "any");
    ti_raw_t *enuname = enu->rname;
    if (nillable)
        return mp_pack_fmt(pk, "%.*s | nil",
            (int)enuname->n, (const char *)enuname->data);

    return mp_pack_strn(pk, enuname->data, enuname->n);
}
