/*
 * ti/type.c
 */
#include <assert.h>
#include <ctype.h>
#include <stdbool.h>
#include <stdlib.h>
#include <ti/enum.h>
#include <ti/enums.inline.h>
#include <ti/field.h>
#include <ti/member.inline.h>
#include <ti/prop.h>
#include <ti/spec.h>
#include <ti/spec.inline.h>
#include <ti/type.h>
#include <ti/types.inline.h>
#include <ti/val.inline.h>
#include <ti/vint.h>
#include <util/strx.h>

int ti_spec_check_name(register const char *s, register size_t n, ex_t * e)
{
    if (!ti_name_is_valid_strn(s, n))
        ex_sets(e, EX_VALUE_ERROR,
                "name does not follow the naming rules"DOC_NAMES);
    else if (*s >= 'a' && *s <= 'z')
        ex_set(e, EX_VALUE_ERROR,
                "name `%.*s` must not start with a lowercase character (a-z)",
                (int) n, s);
    return e->nr;
}

int ti_spec_from_raw(
        uint16_t *spec,
        ti_raw_t *raw,
        ti_collection_t *collection,
        ex_t *e)
{
    const char *str = (const char *)raw->data;
    size_t n = raw->n;
    ti_field_map_t *fmap;

    *spec = 0;

    if (!n)
        goto empty;

    if (str[n-1] == '?')
    {
        *spec |= TI_SPEC_NILLABLE;
        if (!--n)
            goto empty;
    }

    if (*spec == '/')
    {
        ex_set(e, EX_VALUE_ERROR,
                "restriction must not contain a pattern condition"
                DOC_THING_RESTRICT);
        return e->nr;
    }

    if (str[n-1] == '>')
    {
        ex_set(e, EX_VALUE_ERROR,
                "restriction must not contain a range condition"
                DOC_THING_RESTRICT);
        return e->nr;
    }

    fmap = ti_field_map_by_strn(str, n);

    if (fmap)
    {
        *spec |= fmap->spec;  /* bug #518 */
        return 0;
    }

    if (collection)
    {
        ti_enum_t *enum_;
        ti_type_t *type_ = ti_types_by_strn(collection->types, str, n);
        if (type_)
        {
            if (type_->flags & TI_TYPE_FLAG_LOCK)
            {
                ex_set(e, EX_OPERATION,
                    "failed to set restriction; type `%s` is in use",
                    type_->name);
                return e->nr;
            }

            *spec |= type_->type_id;
            return 0;
        }

        enum_ = ti_enums_by_strn(collection->enums, str, n);
        if (enum_)
        {
            if (enum_->flags & TI_ENUM_FLAG_LOCK)
            {
                ex_set(e, EX_OPERATION,
                    "failed to set restriction; enum type `%s` is in use",
                    enum_->name);
                return e->nr;
            }

            *spec |= enum_->enum_id | TI_ENUM_ID_FLAG;
            return 0;
        }
    }

    if (!strx_is_asciin(str, n))
        ex_set(e, EX_VALUE_ERROR,
                "restriction must only contain valid ASCII characters"
                DOC_THING_RESTRICT);
    else
        ex_set(e, EX_VALUE_ERROR,
                "failed to set restriction; unknown type `%.*s`"
                DOC_THING_RESTRICT,
                (int) n, str);

    return e->nr;

empty:
    ex_set(e, EX_VALUE_ERROR,
            "restriction must not be empty"DOC_THING_RESTRICT);
    return e->nr;
}

ti_raw_t *ti_spec_raw(uint16_t spec, ti_collection_t *collection)
{
    char *typestr;
    char *nillable;
    ti_field_map_t *fmap;

    if (spec == TI_SPEC_ANY)
        return (ti_raw_t *)ti_val_any_str();

    nillable = (spec & TI_SPEC_NILLABLE) ? "?" : "";
    spec &= TI_SPEC_MASK_NILLABLE;

    fmap = ti_field_map_by_spec(spec);

    typestr = fmap
         ? fmap->name
         : spec >= TI_ENUM_ID_FLAG
         ? ti_enums_by_id(collection->enums, spec & TI_ENUM_ID_MASK)->name
         : ti_types_by_id(collection->types, spec)->name;

    return ti_str_from_fmt("%s%s", typestr, nillable);
}

/*
 * Returns 0 if the given value is valid for this field
 */
ti_spec_rval_enum ti__spec_check_nested_val(uint16_t spec, ti_val_t *val)
{
    assert(~spec & TI_SPEC_NILLABLE);
    if (spec < TI_SPEC_ANY)
        /*
        * Just compare the definition with the type since the nillable mask is
        * removed the definition
        */
        return ti_val_is_thing(val) && ((ti_thing_t *)val)->type_id == spec
            ? 0
            : TI_SPEC_RVAL_TYPE_ERROR;

    switch ((ti_spec_enum_t) spec)
    {
    case TI_SPEC_ANY:
        assert(0);
        return 0;
    case TI_SPEC_OBJECT:
        return ti_val_is_thing(val) ? 0 : TI_SPEC_RVAL_TYPE_ERROR;
    case TI_SPEC_RAW:
        return ti_val_is_raw(val) ? 0 : TI_SPEC_RVAL_TYPE_ERROR;
    case TI_SPEC_STR:
        return ti_val_is_str(val) ? 0 : TI_SPEC_RVAL_TYPE_ERROR;
    case TI_SPEC_UTF8:
        return !ti_val_is_str(val)
            ? TI_SPEC_RVAL_TYPE_ERROR
            : strx_is_utf8n(
                (const char *)((ti_raw_t *)val)->data,
                ((ti_raw_t *)val)->n) ? 0 : TI_SPEC_RVAL_UTF8_ERROR;
    case TI_SPEC_BYTES:
        return ti_val_is_bytes(val) ? 0 : TI_SPEC_RVAL_TYPE_ERROR;
    case TI_SPEC_INT:
        return ti_val_is_int(val) ? 0 : TI_SPEC_RVAL_TYPE_ERROR;
    case TI_SPEC_UINT:
        return !ti_val_is_int(val)
            ? TI_SPEC_RVAL_TYPE_ERROR
            : VINT(val) < 0 ? TI_SPEC_RVAL_UINT_ERROR : 0;
    case TI_SPEC_PINT:
        return !ti_val_is_int(val)
            ? TI_SPEC_RVAL_TYPE_ERROR
            : VINT(val) <= 0 ? TI_SPEC_RVAL_PINT_ERROR : 0;
    case TI_SPEC_NINT:
        return !ti_val_is_int(val)
            ? TI_SPEC_RVAL_TYPE_ERROR
            : VINT(val) >= 0 ? TI_SPEC_RVAL_NINT_ERROR : 0;
    case TI_SPEC_FLOAT:
        return ti_val_is_float(val) ? 0 : TI_SPEC_RVAL_TYPE_ERROR;
    case TI_SPEC_NUMBER:
        return ti_val_is_number(val) ? 0 : TI_SPEC_RVAL_TYPE_ERROR;
    case TI_SPEC_BOOL:
        return ti_val_is_bool(val) ? 0 : TI_SPEC_RVAL_TYPE_ERROR;
    case TI_SPEC_UUID:
        return ti_val_is_uuid(val) ? 0 : TI_SPEC_RVAL_TYPE_ERROR;
    case TI_SPEC_TEMPLATE:
        return ti_val_is_template(val) ? 0 : TI_SPEC_RVAL_TYPE_ERROR;
    case TI_SPEC_ARR:
        return ti_val_is_array(val) ? 0 : TI_SPEC_RVAL_TYPE_ERROR;
    case TI_SPEC_SET:
        return ti_val_is_set(val) ? 0 : TI_SPEC_RVAL_TYPE_ERROR;
    case TI_SPEC_DICT:
        return ti_val_is_dict(val) ? 0 : TI_SPEC_RVAL_TYPE_ERROR;
    case TI_SPEC_DATETIME:
        return ti_val_is_datetime_strict(val) ? 0 : TI_SPEC_RVAL_TYPE_ERROR;
    case TI_SPEC_TIMEVAL:
        return ti_val_is_timeval(val) ? 0 : TI_SPEC_RVAL_TYPE_ERROR;
    case TI_SPEC_REGEX:
        return ti_val_is_regex(val) ? 0 : TI_SPEC_RVAL_TYPE_ERROR;
    case TI_SPEC_CLOSURE:
        return ti_val_is_closure(val) ? 0 : TI_SPEC_RVAL_TYPE_ERROR;
    case TI_SPEC_ERROR:
        return ti_val_is_error(val) ? 0 : TI_SPEC_RVAL_TYPE_ERROR;
    case TI_SPEC_ROOM:
        return ti_val_is_room(val) ? 0 : TI_SPEC_RVAL_TYPE_ERROR;
    case TI_SPEC_TASK:
        return ti_val_is_task(val) ? 0 : TI_SPEC_RVAL_TYPE_ERROR;
    case TI_SPEC_EMAIL:
        return !ti_val_is_str(val)
            ? TI_SPEC_RVAL_TYPE_ERROR
            : ti_regex_test_or_empty(
                (ti_regex_t *)ti_val_borrow_re_email(),
                (ti_raw_t *)val) ? 0 : TI_SPEC_RVAL_EMAIL_ERROR;
    case TI_SPEC_URL:
        return !ti_val_is_str(val)
            ? TI_SPEC_RVAL_TYPE_ERROR
            : ti_regex_test_or_empty(
                (ti_regex_t *)ti_val_borrow_re_url(),
                (ti_raw_t *)val) ? 0 : TI_SPEC_RVAL_URL_ERROR;
    case TI_SPEC_TEL:
        return !ti_val_is_str(val)
            ? TI_SPEC_RVAL_TYPE_ERROR
            : ti_regex_test_or_empty(
                (ti_regex_t *)ti_val_borrow_re_tel(),
                (ti_raw_t *)val) ? 0 : TI_SPEC_RVAL_TEL_ERROR;
    case TI_SPEC_ENUM:
        return (ti_val_is_member(val) || ti_val_is_nil(val))
                ? 0
                : TI_SPEC_RVAL_TYPE_ERROR;
    case TI_SPEC_REMATCH:
    case TI_SPEC_INT_RANGE:
    case TI_SPEC_FLOAT_RANGE:
    case TI_SPEC_STR_RANGE:
    case TI_SPEC_UTF8_RANGE:
    case TI_SPEC_TYPE:
    case TI_SPEC_ARR_TYPE:
        assert(0);  /* not supported on nested definition */
        return false;
    }

    assert(spec >= TI_ENUM_ID_FLAG);
    return ti_spec_enum_eq_to_val(spec, val) ? 0 : TI_SPEC_RVAL_TYPE_ERROR;
}

_Bool ti__spec_maps_to_nested_val(ti_field_t *field, ti_val_t *val)
{
    uint16_t spec = field->nested_spec & TI_SPEC_MASK_NILLABLE;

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
        assert(0);
        return true;
    case TI_SPEC_OBJECT:
        return ti_val_is_thing(val);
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
    case TI_SPEC_ARR:
        /* we can map an arr, set and dict to an array */
        return ti_val_has_parent(val);
    case TI_SPEC_SET:
        return ti_val_is_set(val);
    case TI_SPEC_DICT:
        return ti_val_is_dict(val);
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
    case TI_SPEC_REMATCH:
    case TI_SPEC_INT_RANGE:
    case TI_SPEC_FLOAT_RANGE:
    case TI_SPEC_STR_RANGE:
    case TI_SPEC_UTF8_RANGE:
    case TI_SPEC_TYPE:
    case TI_SPEC_ARR_TYPE:
        assert(0);  /* only nested so conditions are not possible */
        return false;
    }

    /* Any *thing* can be mapped. Why? Because for each thing we look at the
     * individual properties of that thing so in general we can always map a
     * thing. */
    return ti_val_is_thing(val);
}

int ti_spec_pack_type(
        uint16_t spec,
        ti_collection_t *collection,
        msgpack_packer *pk)
{
    _Bool nillable = spec & TI_SPEC_NILLABLE;

    spec &= TI_SPEC_MASK_NILLABLE;

    if (spec < TI_SPEC_ANY)
    {
        ti_type_t *type = ti_types_by_id(collection->types, spec);
        if (!type)
            return mp_pack_str(pk, "any");
        ti_raw_t *tpname = type->rname;
        if (nillable)
            return mp_pack_fmt(pk, "%.*s | nil",
                (int)tpname->n, (const char *)tpname->data);
        return mp_pack_strn(pk, tpname->data, tpname->n);
    }
    switch ((ti_spec_enum_t) spec)
    {
    case TI_SPEC_ANY:           return mp_pack_str(pk, "any");
    case TI_SPEC_OBJECT:        return nillable
                                    ? mp_pack_str(pk, "thing | nil")
                                    : mp_pack_str(pk, "thing");
    case TI_SPEC_RAW:           return nillable
                                    ? mp_pack_str(pk, "str | bytes | nil")
                                    : mp_pack_str(pk, "str | bytes");
    case TI_SPEC_EMAIL:
    case TI_SPEC_URL:
    case TI_SPEC_TEL:
    case TI_SPEC_REMATCH:
    case TI_SPEC_STR_RANGE:
    case TI_SPEC_STR:
    case TI_SPEC_UTF8_RANGE:
    case TI_SPEC_UTF8:          return nillable
                                    ? mp_pack_str(pk, "str | nil")
                                    : mp_pack_str(pk, "str");
    case TI_SPEC_BYTES:         return nillable
                                    ? mp_pack_str(pk, "bytes | nil")
                                    : mp_pack_str(pk, "bytes");
    case TI_SPEC_INT_RANGE:
    case TI_SPEC_INT:
    case TI_SPEC_UINT:
    case TI_SPEC_PINT:
    case TI_SPEC_NINT:          return nillable
                                    ? mp_pack_str(pk, "int | nil")
                                    : mp_pack_str(pk, "int");
    case TI_SPEC_FLOAT_RANGE:
    case TI_SPEC_FLOAT:         return nillable
                                    ? mp_pack_str(pk, "float | nil")
                                    : mp_pack_str(pk, "float");
    case TI_SPEC_NUMBER:        return nillable
                                    ? mp_pack_str(pk, "int | float | nil")
                                    : mp_pack_str(pk, "int | float");
    case TI_SPEC_BOOL:          return nillable
                                    ? mp_pack_str(pk, "bool | nil")
                                    : mp_pack_str(pk, "bool");
    case TI_SPEC_UUID:          return nillable
                                    ? mp_pack_str(pk, "uuid | nil")
                                    : mp_pack_str(pk, "uuid");
    case TI_SPEC_TEMPLATE:      return nillable
                                    ? mp_pack_str(pk, "template | nil")
                                    : mp_pack_str(pk, "template");
    case TI_SPEC_ARR:           return nillable
                                    ? mp_pack_str(pk, "list | nil")
                                    : mp_pack_str(pk, "list");
    case TI_SPEC_SET:           return nillable
                                    ? mp_pack_str(pk, "set | nil")
                                    : mp_pack_str(pk, "set");
    case TI_SPEC_DICT:          return nillable
                                    ? mp_pack_str(pk, "dict | nil")
                                    : mp_pack_str(pk, "dict");
    case TI_SPEC_DATETIME:      return nillable
                                    ? mp_pack_str(pk, "datetime | nil")
                                    : mp_pack_str(pk, "datetime");
    case TI_SPEC_TIMEVAL:       return nillable
                                    ? mp_pack_str(pk, "timeval | nil")
                                    : mp_pack_str(pk, "timeval");
    case TI_SPEC_REGEX:         return nillable
                                    ? mp_pack_str(pk, "regex | nil")
                                    : mp_pack_str(pk, "regex");
    case TI_SPEC_CLOSURE:       return nillable
                                    ? mp_pack_str(pk, "closure | nil")
                                    : mp_pack_str(pk, "closure");
    case TI_SPEC_ERROR:         return nillable
                                    ? mp_pack_str(pk, "error | nil")
                                    : mp_pack_str(pk, "error");
    case TI_SPEC_ROOM:          return nillable
                                    ? mp_pack_str(pk, "room | nil")
                                    : mp_pack_str(pk, "room");
    case TI_SPEC_TASK:          return nillable
                                    ? mp_pack_str(pk, "task | nil")
                                    : mp_pack_str(pk, "task");
    case TI_SPEC_ENUM:          return nillable
                                    ? mp_pack_str(pk, "enum | nil")
                                    : mp_pack_str(pk, "enum");
    case TI_SPEC_TYPE:
    case TI_SPEC_ARR_TYPE:
        assert(0);  /* not possible for wrap-only */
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

const char *ti_spec_approx_type_str(uint16_t spec)
{
    spec &= TI_SPEC_MASK_NILLABLE;
    switch ((ti_spec_enum_t) spec)
    {
    case TI_SPEC_ANY:           return "any";
    case TI_SPEC_OBJECT:        return "thing";
    case TI_SPEC_RAW:           return "raw";
    case TI_SPEC_REMATCH:
    case TI_SPEC_STR_RANGE:
    case TI_SPEC_STR:           return "str";
    case TI_SPEC_UTF8_RANGE:
    case TI_SPEC_UTF8:          return "utf8";
    case TI_SPEC_BYTES:         return "bytes";
    case TI_SPEC_INT_RANGE:
    case TI_SPEC_INT:           return "int";
    case TI_SPEC_UINT:          return "uint";
    case TI_SPEC_PINT:          return "pint";
    case TI_SPEC_NINT:          return "nint";
    case TI_SPEC_FLOAT_RANGE:
    case TI_SPEC_FLOAT:         return "float";
    case TI_SPEC_NUMBER:        return "number";
    case TI_SPEC_BOOL:          return "bool";
    case TI_SPEC_UUID:          return "uuid";
    case TI_SPEC_TEMPLATE:      return "template";
    case TI_SPEC_ARR:           return "list";
    case TI_SPEC_SET:           return "set";
    case TI_SPEC_DICT:          return "dict";
    case TI_SPEC_DATETIME:      return "datetime";
    case TI_SPEC_TIMEVAL:       return "timeval";
    case TI_SPEC_REGEX:         return "regex";
    case TI_SPEC_CLOSURE:       return "closure";
    case TI_SPEC_ERROR:         return "error";
    case TI_SPEC_ROOM:          return "room";
    case TI_SPEC_TASK:          return "task";
    case TI_SPEC_EMAIL:         return "email";
    case TI_SPEC_URL:           return "url";
    case TI_SPEC_TEL:           return "tel";
    case TI_SPEC_ENUM:          return "enum";
    case TI_SPEC_TYPE:
    case TI_SPEC_ARR_TYPE:
        assert(0);  /* not possible for wrap-only */
    }
    return spec < TI_SPEC_ANY ? "thing" : "enum";
}

ti_spec_mod_enum ti_spec_check_mod(
        uint16_t ospec,
        uint16_t nspec,
        ti_condition_via_t ocondition,
        ti_condition_via_t ncondition)
{
    if (nspec == TI_SPEC_ANY)
        return TI_SPEC_MOD_SUCCESS;

    if ((ospec & TI_SPEC_NILLABLE) && (~nspec & TI_SPEC_NILLABLE))
        return TI_SPEC_MOD_NILLABLE_ERR;

    ospec &= TI_SPEC_MASK_NILLABLE;
    nspec &= TI_SPEC_MASK_NILLABLE;

    switch ((ti_spec_enum_t) nspec)
    {
    case TI_SPEC_ANY:
        return TI_SPEC_MOD_SUCCESS;
    case TI_SPEC_OBJECT:
        return ospec < TI_SPEC_ANY || ospec == TI_SPEC_OBJECT
                ? TI_SPEC_MOD_NESTED
                : TI_SPEC_MOD_ERR;
    case TI_SPEC_RAW:
        return (
            ospec == TI_SPEC_RAW ||
            ospec == TI_SPEC_STR ||
            ospec == TI_SPEC_UTF8 ||
            ospec == TI_SPEC_BYTES ||
            ospec == TI_SPEC_EMAIL ||
            ospec == TI_SPEC_URL ||
            ospec == TI_SPEC_TEL ||
            ospec == TI_SPEC_REMATCH ||
            ospec == TI_SPEC_STR_RANGE ||
            ospec == TI_SPEC_UTF8_RANGE
        ) ? TI_SPEC_MOD_SUCCESS : TI_SPEC_MOD_ERR;
    case TI_SPEC_STR:
        return (
            ospec == TI_SPEC_STR ||
            ospec == TI_SPEC_UTF8 ||
            ospec == TI_SPEC_EMAIL ||
            ospec == TI_SPEC_URL ||
            ospec == TI_SPEC_TEL ||
            ospec == TI_SPEC_REMATCH ||
            ospec == TI_SPEC_STR_RANGE ||
            ospec == TI_SPEC_UTF8_RANGE
        ) ? TI_SPEC_MOD_SUCCESS : TI_SPEC_MOD_ERR;
    case TI_SPEC_UTF8:
        return (
            ospec == TI_SPEC_UTF8 ||
            ospec == TI_SPEC_UTF8_RANGE
        ) ? TI_SPEC_MOD_SUCCESS : TI_SPEC_MOD_ERR;
    case TI_SPEC_BYTES:
        return ospec == nspec ? TI_SPEC_MOD_SUCCESS : TI_SPEC_MOD_ERR;
    case TI_SPEC_INT:
        return (
            ospec == TI_SPEC_INT ||
            ospec == TI_SPEC_UINT ||
            ospec == TI_SPEC_PINT ||
            ospec == TI_SPEC_NINT ||
            ospec == TI_SPEC_INT_RANGE
        ) ? TI_SPEC_MOD_SUCCESS : TI_SPEC_MOD_ERR;
    case TI_SPEC_UINT:
        return (
            ospec == TI_SPEC_UINT ||
            ospec == TI_SPEC_PINT ||
            (ospec == TI_SPEC_INT_RANGE && ocondition.irange->mi >= 0)
        ) ? TI_SPEC_MOD_SUCCESS : TI_SPEC_MOD_ERR;
    case TI_SPEC_PINT:
        return (
            ospec == TI_SPEC_PINT ||
            (ospec == TI_SPEC_INT_RANGE && ocondition.irange->mi > 0)
        ) ? TI_SPEC_MOD_SUCCESS : TI_SPEC_MOD_ERR;
    case TI_SPEC_NINT:
        return (
            ospec == TI_SPEC_NINT ||
            (ospec == TI_SPEC_INT_RANGE && ocondition.irange->ma < 0)
        ) ? TI_SPEC_MOD_SUCCESS : TI_SPEC_MOD_ERR;
    case TI_SPEC_FLOAT:
        return (
            ospec == TI_SPEC_FLOAT ||
            ospec == TI_SPEC_FLOAT_RANGE
        ) ? TI_SPEC_MOD_SUCCESS : TI_SPEC_MOD_ERR;
    case TI_SPEC_NUMBER:
        return (
            ospec == TI_SPEC_NUMBER ||
            ospec == TI_SPEC_FLOAT ||
            ospec == TI_SPEC_INT ||
            ospec == TI_SPEC_UINT ||
            ospec == TI_SPEC_PINT ||
            ospec == TI_SPEC_NINT ||
            ospec == TI_SPEC_INT_RANGE ||
            ospec == TI_SPEC_FLOAT_RANGE
        ) ? TI_SPEC_MOD_SUCCESS : TI_SPEC_MOD_ERR;
    case TI_SPEC_BOOL:
    case TI_SPEC_UUID:
    case TI_SPEC_TEMPLATE:
        return ospec == nspec ? TI_SPEC_MOD_SUCCESS : TI_SPEC_MOD_ERR;
    case TI_SPEC_ARR:
    case TI_SPEC_SET:
        return ospec == nspec ? TI_SPEC_MOD_NESTED : TI_SPEC_MOD_ERR;
    case TI_SPEC_DICT:
        return (
            ospec == nspec && (
                ncondition.key->spec == TI_SPEC_ANY ||
                ocondition.key->spec == ncondition.key->spec
            )
         ) ? TI_SPEC_MOD_NESTED : TI_SPEC_MOD_ERR;
    case TI_SPEC_DATETIME:
    case TI_SPEC_TIMEVAL:
    case TI_SPEC_REGEX:
    case TI_SPEC_CLOSURE:
    case TI_SPEC_ERROR:
    case TI_SPEC_ROOM:
    case TI_SPEC_TASK:
    case TI_SPEC_EMAIL:
    case TI_SPEC_URL:
    case TI_SPEC_TEL:
        return ospec == nspec ? TI_SPEC_MOD_SUCCESS : TI_SPEC_MOD_ERR;
    case TI_SPEC_ENUM:
        return (
            ospec == TI_SPEC_ENUM ||
            ti_spec_is_enum(ospec)
        ) ? TI_SPEC_MOD_SUCCESS : TI_SPEC_MOD_ERR;
    case TI_SPEC_REMATCH:
        return TI_SPEC_MOD_ERR;
    case TI_SPEC_INT_RANGE:
        return (
            ospec == TI_SPEC_INT_RANGE &&
            ocondition.irange->mi >= ncondition.irange->mi &&
            ocondition.irange->ma <= ncondition.irange->ma
        ) ? TI_SPEC_MOD_SUCCESS : TI_SPEC_MOD_ERR;
    case TI_SPEC_FLOAT_RANGE:
        return (
            ospec == TI_SPEC_FLOAT_RANGE &&
            ocondition.drange->mi >= ncondition.drange->mi &&
            ocondition.drange->ma <= ncondition.drange->ma
        ) ? TI_SPEC_MOD_SUCCESS : TI_SPEC_MOD_ERR;
    case TI_SPEC_STR_RANGE:
        return (
            (ospec == TI_SPEC_STR_RANGE || ospec == TI_SPEC_UTF8_RANGE) &&
            ocondition.srange->mi >= ncondition.srange->mi &&
            ocondition.srange->ma <= ncondition.srange->ma
        ) ? TI_SPEC_MOD_SUCCESS : TI_SPEC_MOD_ERR;
    case TI_SPEC_UTF8_RANGE:
        return (
            ospec == TI_SPEC_UTF8_RANGE &&
            ocondition.srange->mi >= ncondition.srange->mi &&
            ocondition.srange->ma <= ncondition.srange->ma
        ) ? TI_SPEC_MOD_SUCCESS : TI_SPEC_MOD_ERR;
    case TI_SPEC_TYPE:
    case TI_SPEC_ARR_TYPE:
        assert(0);  /* both are only for wrap-only type */
    }

    return ospec == nspec ? TI_SPEC_MOD_SUCCESS : TI_SPEC_MOD_ERR;
}
