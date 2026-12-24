#include <msgpack.h>
#include <stddef.h>
#include <stdint.h>
#include <ti/builtin/builtin_types.h>
#include <ti/raw.inline.h>
#include <ti/scope.h>
#include <util/mpack.h>
#include <util/logger.h>

typedef struct
{
    const char *name;
    const char *type;
    _Bool optional;
    _Bool variadic;
} param_t;

typedef struct
{
    const char *name;
    const char *returns;
    const param_t *params;
    size_t nparams;
    _Bool wse;
} method_t;

typedef struct
{
    const char *t_name;
    const method_t *methods;
    size_t nmethods;
} type_t;

static const param_t no_params[] = {0};
static const param_t callback_params[] = {
    { "callback", "closure", .optional=0, .variadic=0 },
};
static const param_t optional_deep_params[] = {
    { "deep", "int", .optional=1, .variadic=0 },
};
/*
 * Hash for Built-in Types
 *
 *  pcre2grep -o1 '\.t_name\s\=\s\"(\w+)' builtin_types.c | gperf -E -k '*,1,$' -m 800 --constants-prefix T_
 */
enum
{
    T_TOTAL_KEYWORDS = 26,
    T_MIN_WORD_LENGTH = 3,
    T_MAX_WORD_LENGTH = 9,
    T_MIN_HASH_VALUE = 3,
    T_MAX_HASH_VALUE = 28
};

static const type_t *builtins__t_map[T_MAX_HASH_VALUE+1];

static inline unsigned int builtins__t_hash(
        register const char *s,
        register size_t n)
{
    static unsigned short asso_values[] =
    {
        29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
        29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
        29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
        29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
        29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
        29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
        29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
        29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
        29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
        29, 29, 29, 29, 29, 29, 29,  0, 11,  9,
        4,  0,  8,  8, 14,  0, 29, 15,  1,  1,
        0,  2,  0, 29,  5,  4,  0,  0, 12,  9,
        7,  6, 29, 29, 29, 29, 29, 29, 29, 29,
        29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
        29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
        29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
        29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
        29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
        29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
        29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
        29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
        29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
        29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
        29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
        29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
        29, 29, 29, 29, 29, 29
    };

    register unsigned int hval = n;

    switch (hval)
    {
        default:
            hval += asso_values[(unsigned char)s[16]];
            /*fall through*/
        case 9:
            hval += asso_values[(unsigned char)s[8]];
            /*fall through*/
        case 8:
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

/* -------------------------------------------------------------------------
 * Anonymous methods
 * ------------------------------------------------------------------------- */
static const method_t anonymous_methods[] = { };

/* -------------------------------------------------------------------------
 * Bool methods
 * ------------------------------------------------------------------------- */
static const method_t bool_methods[] = { };

/* -------------------------------------------------------------------------
 * Bytes methods
 * ------------------------------------------------------------------------- */
static const param_t bytes_decrypt_params[] = {
    { "key", "(str | bytes)", .optional=0, .variadic=0 },
};
static const param_t bytes_encrypt_params[] = {
    { "key", "(str | bytes)", .optional=0, .variadic=0 },
};

static const method_t bytes_methods[] = {
    {
        .name = "decrypt",
        .returns = "bytes",
        .params = bytes_decrypt_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "encrypt",
        .returns = "bytes",
        .params = bytes_encrypt_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "len",
        .returns = "int",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
 };

 /* -------------------------------------------------------------------------
 * Closure methods
 * ------------------------------------------------------------------------- */
static const param_t closure_call_params[] = {
    { "arg", "any", .optional=1, .variadic=1 },
};

static const method_t closure_methods[] = {
    {
        .name = "call",
        .returns = "any",
        .params = closure_call_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "doc",
        .returns = "str",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
};

/* -------------------------------------------------------------------------
 * Datetime methods
 * ------------------------------------------------------------------------- */
static const param_t datetime_extract_params[] = {
    { "key", "str", .optional=1, .variadic=0 },
};
static const param_t datetime_format_params[] = {
    { "fmt", "str", .optional=0, .variadic=0 },
};
static const param_t datetime_move_params[] = {
    { "unit", "('years' | 'months' | 'weeks' | 'days' | 'hours' | 'minutes' | 'seconds')", .optional=0, .variadic=0 },
    { "num", "int", .optional=0, .variadic=0 },
};

static const param_t datetime_replace_params[] = {
    { "values", "{year?: int, month?: int, day?: int, hour?: int, minute?: int, second?: int}", .optional=0, .variadic=0 },
};
static const param_t datetime_to_params[] = {
    { "zone", "str", .optional=0, .variadic=0 },
};

static const method_t datetime_methods[] = {
    {
        .name = "extract",
        .returns = "(int | {day: int, gmt_offset: int, hour: int, minute: int, month: int, second: int, year: int})",
        .params = datetime_extract_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "format",
        .returns = "str",
        .params = datetime_format_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "move",
        .returns = "datetime",
        .params = datetime_move_params,
        .nparams = 2,
        .wse = 0,
    },
    {
        .name = "replace",
        .returns = "datetime",
        .params = datetime_replace_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "to",
        .returns = "datetime",
        .params = datetime_to_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "week",
        .returns = "int",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "weekday",
        .returns = "int",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "yday",
        .returns = "int",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "zone",
        .returns = "(str | nil)",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
};

/* -------------------------------------------------------------------------
 * Dict methods
 * ------------------------------------------------------------------------- */
static const param_t dict_del_params[] = {
    { "key", "(int | str | uuid)", .optional=0, .variadic=0 },
};
static const param_t dict_get_params[] = {
    { "key", "(int | str | uuid)", .optional=0, .variadic=0 },
    { "alt", "any", .optional=1, .variadic=0 },
};
static const param_t dict_has_params[] = {
    { "key", "(int | str | uuid)", .optional=0, .variadic=0 },
};
static const param_t dict_set_params[] = {
    { "key", "(int | str | uuid)", .optional=0, .variadic=0 },
    { "value", "any", .optional=0, .variadic=0 },
};

static const method_t dict_methods[] = {
    {
        .name = "clear",
        .returns = "nil",
        .params = no_params,
        .nparams = 0,
        .wse = 1,
    },
    {
        .name = "copy",
        .returns = "dict<K:V>",
        .params = optional_deep_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "del",
        .returns = "V",
        .params = dict_del_params,
        .nparams = 1,
        .wse = 1,
    },
    {
        .name = "dup",
        .returns = "dict<K:V>",
        .params = optional_deep_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "each",
        .returns = "nil",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "filter",
        .returns = "dict<K:V>",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "get",
        .returns = "(V | any)",
        .params = dict_get_params,
        .nparams = 2,
        .wse = 0,
    },
    {
        .name = "has",
        .returns = "bool",
        .params = dict_has_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "keys",
        .returns = "list<K>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "len",
        .returns = "int",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "map",
        .returns = "list",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "restriction",
        .returns = "[str, str]",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "set",
        .returns = "V",
        .params = dict_set_params,
        .nparams = 2,
        .wse = 1,
    },
    {
        .name = "values",
        .returns = "list<V>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "vmap",
        .returns = "dict<K:any>",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
};

/* -------------------------------------------------------------------------
 * Enum methods
 * ------------------------------------------------------------------------- */

static const method_t enum_methods[] = {
    {
        .name = "name",
        .returns = "str",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "value",
        .returns = "(int | float | str | bytes | thing | typed)",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
};

/* -------------------------------------------------------------------------
 * Error methods
 * ------------------------------------------------------------------------- */

static const method_t error_methods[] = {
    {
        .name = "code",
        .returns = "int",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "msg",
        .returns = "str",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
};

/* -------------------------------------------------------------------------
 * Float methods
 * ------------------------------------------------------------------------- */

static const method_t float_methods[] = { };

/* -------------------------------------------------------------------------
 * Future methods
 * ------------------------------------------------------------------------- */

static const method_t future_methods[] = {
    {
        .name = "else",
        .returns = "self",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "then",
        .returns = "self",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
};

/* -------------------------------------------------------------------------
 * Int methods
 * ------------------------------------------------------------------------- */
static const param_t int_of_type_params[] = {
    { "type", "str", .optional=0, .variadic=0 },
};

static const method_t int_methods[] = {
    {
        .name = "bit_count",
        .returns = "int",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "of_type",
        .returns = "typed",
        .params = int_of_type_params,
        .nparams = 1,
        .wse = 0,
    },
};

/* -------------------------------------------------------------------------
 * List methods
 * ------------------------------------------------------------------------- */
static const param_t list_count_params[] = {
    { "item", "any", .optional=0, .variadic=0 },
};
static const param_t list_extend_params[] = {
    { "source", "(list<T> | tuple<T>)", .optional=0, .variadic=0 },
};
static const param_t list_extend_unique_params[] = {
    { "source", "(list<T> | tuple<T>)", .optional=0, .variadic=0 },
};
static const param_t list_fill_params[] = {
    { "item", "T", .optional=0, .variadic=0 },
};
static const param_t list_find_params[] = {
    { "callback", "closure", .optional=0, .variadic=0 },
    { "alt", "any", .optional=1, .variadic=0 },
};
static const param_t list_first_params[] = {
    { "alt", "any", .optional=1, .variadic=0 },
};
static const param_t list_has_params[] = {
    { "item", "any", .optional=0, .variadic=0 },
};
static const param_t list_index_of_params[] = {
    { "item", "any", .optional=0, .variadic=0 },
};
static const param_t list_join_params[] = {
    { "separator", "str", .optional=1, .variadic=0 },
};
static const param_t list_last_params[] = {
    { "alt", "any", .optional=1, .variadic=0 },
};
static const param_t list_map_type_params[] = {
    { "type", "str", .optional=0, .variadic=0 },
    { "ignore_errors", "bool", .optional=1, .variadic=0 },
};
static const param_t list_map_wrap_params[] = {
    { "type", "str", .optional=1, .variadic=0 },
};
static const param_t list_push_params[] = {
    { "item", "T", .optional=0, .variadic=1 },
};
static const param_t list_reduce_params[] = {
    { "callback", "closure", .optional=0, .variadic=0 },
    { "initial", "any", .optional=1, .variadic=0 },
};
static const param_t list_remove_params[] = {
    { "callback", "closure", .optional=0, .variadic=0 },
    { "limit", "int", .optional=1, .variadic=0 },
};
static const param_t list_sort_params[] = {
    { "callback_or_reverse", "(closure | bool)", .optional=1, .variadic=0 },
    { "reverse", "bool", .optional=1, .variadic=0 },
};
static const param_t list_splice_params[] = {
    { "start", "int", .optional=0, .variadic=0 },
    { "delete", "int", .optional=1, .variadic=0 },
    { "item", "T", .optional=1, .variadic=1 },
};
static const param_t list_sum_params[] = {
    { "callback", "closure", .optional=1, .variadic=0 },
};
static const param_t list_unshift_params[] = {
    { "item", "T", .optional=0, .variadic=1 },
};

static const method_t list_methods[] = {
    {
        .name = "choice",
        .returns = "T",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "clear",
        .returns = "nil",
        .params = no_params,
        .nparams = 0,
        .wse = 1,
    },
    {
        .name = "copy",
        .returns = "list<T>",
        .params = optional_deep_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "count",
        .returns = "int",
        .params = list_count_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "dup",
        .returns = "list<T>",
        .params = optional_deep_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "each",
        .returns = "nil",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "every",
        .returns = "bool",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "extend",
        .returns = "int",
        .params = list_extend_params,
        .nparams = 1,
        .wse = 1,
    },
    {
        .name = "extend_unique",
        .returns = "int",
        .params = list_extend_unique_params,
        .nparams = 1,
        .wse = 1,
    },
    {
        .name = "fill",
        .returns = "self",
        .params = list_fill_params,
        .nparams = 1,
        .wse = 1,
    },
    {
        .name = "filter",
        .returns = "list<T>",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "find",
        .returns = "(T | any)",
        .params = list_find_params,
        .nparams = 2,
        .wse = 0,
    },
    {
        .name = "find_index",
        .returns = "(int | nil)",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "first",
        .returns = "(T | any)",
        .params = list_first_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "flat",
        .returns = "list",
        .params = optional_deep_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "has",
        .returns = "bool",
        .params = list_has_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "index_of",
        .returns = "(int | nil)",
        .params = list_index_of_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "is_unique",
        .returns = "bool",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "join",
        .returns = "str",
        .params = list_join_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "last",
        .returns = "(T | any)",
        .params = list_last_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "len",
        .returns = "int",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "map",
        .returns = "list",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "map_id",
        .returns = "list<int>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "map_type",
        .returns = "list<typed>",
        .params = list_map_type_params,
        .nparams = 2,
        .wse = 0,
    },
    {
        .name = "map_wrap",
        .returns = "list<wrap<T:typed>>",
        .params = list_map_wrap_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "max",
        .returns = "T",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "min",
        .returns = "T",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "pop",
        .returns = "T",
        .params = no_params,
        .nparams = 0,
        .wse = 1,
    },
    {
        .name = "push",
        .returns = "int",
        .params = list_push_params,
        .nparams = 1,
        .wse = 1,
    },
    {
        .name = "reduce",
        .returns = "any",
        .params = list_reduce_params,
        .nparams = 2,
        .wse = 0,
    },
    {
        .name = "remove",
        .returns = "list<T>",
        .params = list_remove_params,
        .nparams = 2,
        .wse = 1,
    },
    {
        .name = "restriction",
        .returns = "(str | nil)",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "reverse",
        .returns = "list<T>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "shift",
        .returns = "T",
        .params = no_params,
        .nparams = 0,
        .wse = 1,
    },
    {
        .name = "some",
        .returns = "bool",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "sort",
        .returns = "list<T>",
        .params = list_sort_params,
        .nparams = 2,
        .wse = 0,
    },
    {
        .name = "splice",
        .returns = "list<T>",
        .params = list_splice_params,
        .nparams = 3,
        .wse = 1,
    },
    {
        .name = "sum",
        .returns = "(int | float)",
        .params = list_sum_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "unique",
        .returns = "list<T>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "unshift",
        .returns = "int",
        .params = list_unshift_params,
        .nparams = 1,
        .wse = 1,
    },
};

/* -------------------------------------------------------------------------
 * Mpdata methods
 * ------------------------------------------------------------------------- */

static const method_t mpdata_methods[] = {
    {
        .name = "len",
        .returns = "int",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "load",
        .returns = "(nil | int | bool | float | str | bytes | thing | list)",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
};

/* -------------------------------------------------------------------------
 * Nil methods
 * ------------------------------------------------------------------------- */

static const method_t nil_methods[] = { };

/* -------------------------------------------------------------------------
 * Regex methods
 * ------------------------------------------------------------------------- */

static const param_t regex_match_params[] = {
    { "string", "str", .optional=0, .variadic=0 },
};
static const param_t regex_test_params[] = {
    { "string", "str", .optional=0, .variadic=0 },
};

static const method_t regex_methods[] = {
    {
        .name = "match",
        .returns = "(list<str> | nil)",
        .params = regex_match_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "test",
        .returns = "bool",
        .params = regex_test_params,
        .nparams = 1,
        .wse = 0,
    },
};

/* -------------------------------------------------------------------------
 * Room methods
 * ------------------------------------------------------------------------- */

static const param_t room_emit_params[] = {
    { "event_or_deep", "(str | int)", .optional=0, .variadic=0 },
    { "event_or_flags", "(str | int)", .optional=1, .variadic=0 },
    { "event_or_arg", "(str | any)", .optional=1, .variadic=0 },
    { "arg", "any", .optional=1, .variadic=1 },
};
static const param_t room_set_name_params[] = {
    { "name_or_nil", "(str | nil)", .optional=0, .variadic=0 },
};

static const method_t room_methods[] = {
    {
        .name = "emit",
        .returns = "nil",
        .params = room_emit_params,
        .nparams = 4,
        .wse = 0,
    },
    {
        .name = "id",
        .returns = "(int | nil)",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "name",
        .returns = "(str | nil)",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "set_name",
        .returns = "nil",
        .params = room_set_name_params,
        .nparams = 1,
        .wse = 1,
    },
};

/* -------------------------------------------------------------------------
 * Set methods
 * ------------------------------------------------------------------------- */

static const param_t set_add_params[] = {
    { "thing", "(thing | typed)", .optional=0, .variadic=1 },
};
static const param_t set_find_params[] = {
    { "callback", "closure", .optional=0, .variadic=0 },
    { "alt", "any", .optional=1, .variadic=0 },
};
static const param_t set_has_params[] = {
    { "thing", "(thing | typed)", .optional=0, .variadic=0 },
};
static const param_t set_map_wrap_params[] = {
    { "type", "str", .optional=1, .variadic=0 },
};
static const param_t set_remove_params[] = {
    { "callback_or_thing", "(closure | thing | typed)", .optional=0, .variadic=0 },
    { "things", "(T | thing | typed)", .optional=1, .variadic=1 },
};
static const param_t set_reduce_params[] = {
    { "callback", "closure", .optional=0, .variadic=0 },
    { "initial", "any", .optional=1, .variadic=0 },
};

static const method_t set_methods[] = {
    {
        .name = "add",
        .returns = "int",
        .params = set_add_params,
        .nparams = 1,
        .wse = 1,
    },
    {
        .name = "clear",
        .returns = "nil",
        .params = no_params,
        .nparams = 0,
        .wse = 1,
    },
    {
        .name = "copy",
        .returns = "set<T>",
        .params = optional_deep_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "dup",
        .returns = "set<T>",
        .params = optional_deep_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "each",
        .returns = "nil",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "every",
        .returns = "bool",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "filter",
        .returns = "set<T>",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "find",
        .returns = "(T | any)",
        .params = set_find_params,
        .nparams = 2,
        .wse = 0,
    },
    {
        .name = "has",
        .returns = "bool",
        .params = set_has_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "len",
        .returns = "int",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "map",
        .returns = "list",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "map_id",
        .returns = "list<int>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "map_wrap",
        .returns = "list<wrap<T:typed>>",
        .params = set_map_wrap_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "one",
        .returns = "T",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "reduce",
        .returns = "any",
        .params = set_reduce_params,
        .nparams = 2,
        .wse = 0,
    },
    {
        .name = "remove",
        .returns = "list<T>",
        .params = set_remove_params,
        .nparams = 2,
        .wse = 1,
    },
    {
        .name = "restriction",
        .returns = "(str | nil)",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "some",
        .returns = "bool",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
};

/* -------------------------------------------------------------------------
 * Str methods
 * ------------------------------------------------------------------------- */
static const param_t str_search_params[] = {
    { "search_string", "str", .optional=0, .variadic=0 },
};
static const param_t str_replace_params[] = {
    { "pattern", "(str | regex)", .optional=0, .variadic=0 },
    { "replacement", "(str | closure)", .optional=0, .variadic=0 },
    { "limit", "int", .optional=1, .variadic=0 },
};
static const param_t str_split_params[] = {
    { "separator_or_limit", "(str | regex | int)", .optional=1, .variadic=0 },
    { "limit", "int", .optional=1, .variadic=0 },
};

static const method_t str_methods[] = {
    {
        .name = "contains",
        .returns = "bool",
        .params = str_search_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "ends_with",
        .returns = "bool",
        .params = str_search_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "len",
        .returns = "int",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "lower",
        .returns = "str",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "replace",
        .returns = "str",
        .params = str_replace_params,
        .nparams = 3,
        .wse = 0,
    },
    {
        .name = "split",
        .returns = "list<str>",
        .params = str_split_params,
        .nparams = 2,
        .wse = 0,
    },
    {
        .name = "starts_with",
        .returns = "bool",
        .params = str_search_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "trim",
        .returns = "str",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "trim_left",
        .returns = "str",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "trim_right",
        .returns = "str",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "upper",
        .returns = "str",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
};

/* -------------------------------------------------------------------------
 * Task methods
 * ------------------------------------------------------------------------- */
static const param_t task_again_at_params[] = {
    { "start", "(datetime | timeval)", .optional=0, .variadic=0 },
};
static const param_t task_again_in_params[] = {
    { "unit", "('years' | 'months' | 'weeks' | 'days' | 'hours' | 'minutes' | 'seconds')", .optional=0, .variadic=0 },
    { "num", "int", .optional=0, .variadic=0 },
};
static const param_t task_set_args_params[] = {
    { "args", "list", .optional=0, .variadic=0 },
};
static const param_t task_set_closure_params[] = {
    { "closure", "closure", .optional=0, .variadic=0 },
};
static const param_t task_set_owner_params[] = {
    { "name", "str", .optional=0, .variadic=0 },
};

static const method_t task_methods[] = {
    {
        .name = "again_at",
        .returns = "nil",
        .params = task_again_at_params,
        .nparams = 1,
        .wse = 1,
    },
    {
        .name = "again_in",
        .returns = "nil",
        .params = task_again_in_params,
        .nparams = 2,
        .wse = 1,
    },
    {
        .name = "args",
        .returns = "list",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "at",
        .returns = "(datetime | nil)",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "err",
        .returns = "(error | nil)",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "cancel",
        .returns = "nil",
        .params = no_params,
        .nparams = 0,
        .wse = 1,
    },
    {
        .name = "closure",
        .returns = "closure",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "del",
        .returns = "nil",
        .params = no_params,
        .nparams = 0,
        .wse = 1,
    },
    {
        .name = "id",
        .returns = "(int | nil)",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "owner",
        .returns = "str",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "set_args",
        .returns = "nil",
        .params = task_set_args_params,
        .nparams = 1,
        .wse = 1,
    },
    {
        .name = "set_closure",
        .returns = "nil",
        .params = task_set_closure_params,
        .nparams = 1,
        .wse = 1,
    },
    {
        .name = "set_owner",
        .returns = "nil",
        .params = task_set_owner_params,
        .nparams = 1,
        .wse = 1,
    },
};

/* -------------------------------------------------------------------------
 * Template methods
 * ------------------------------------------------------------------------- */
static const param_t template_render_params[] = {
    { "context", "(thing | typed)", .optional=1, .variadic=0 },
};

static const method_t template_methods[] = {
    {
        .name = "len",
        .returns = "int",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "render",
        .returns = "str",
        .params = template_render_params,
        .nparams = 1,
        .wse = 0,
    },
};

/* -------------------------------------------------------------------------
 * Thing methods
 * ------------------------------------------------------------------------- */
static const param_t thing_assign_params[] = {
    { "source", "(thing | typed)", .optional=0, .variadic=0 },
};
static const param_t thing_del_params[] = {
    { "property", "str", .optional=0, .variadic=0 },
};
static const param_t thing_equals_params[] = {
    { "other", "(thing | typed)", .optional=0, .variadic=0 },
    { "deep", "int", .optional=1, .variadic=0 },
};
static const param_t thing_get_params[] = {
    { "property", "str", .optional=0, .variadic=0 },
    { "alt", "any", .optional=1, .variadic=0 },
};
static const param_t thing_has_params[] = {
    { "property", "str", .optional=0, .variadic=0 },
};
static const param_t thing_remove_params[] = {
    { "callback", "closure", .optional=0, .variadic=0 },
    { "limit", "int", .optional=1, .variadic=0 },
};
static const param_t thing_ren_params[] = {
    { "old", "str", .optional=0, .variadic=0 },
    { "new", "str", .optional=0, .variadic=0 },
};
static const param_t thing_restrict_params[] = {
    { "restriction", "(str | nil)", .optional=0, .variadic=0 },
};
static const param_t thing_search_params[] = {
    { "needle", "(thing | typed)", .optional=0, .variadic=0 },
    { "options", "{deep?: int, limit?: int}", .optional=1, .variadic=0 },
};
static const param_t thing_set_params[] = {
    { "property", "str", .optional=0, .variadic=0 },
    { "value", "any", .optional=0, .variadic=0 },
};
static const param_t thing_to_type_params[] = {
    { "type", "str", .optional=0, .variadic=0 },
};
static const param_t thing_wrap_params[] = {
    { "type", "str", .optional=1, .variadic=0 },
};

static const method_t thing_methods[] = {
    {
        .name = "assign",
        .returns = "self",
        .params = thing_assign_params,
        .nparams = 1,
        .wse = 1,
    },
    {
        .name = "clear",
        .returns = "nil",
        .params = no_params,
        .nparams = 0,
        .wse = 1,
    },
    {
        .name = "copy",
        .returns = "thing",
        .params = optional_deep_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "del",
        .returns = "T",
        .params = thing_del_params,
        .nparams = 1,
        .wse = 1,
    },
    {
        .name = "dup",
        .returns = "thing<V>",
        .params = optional_deep_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "each",
        .returns = "nil",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "equals",
        .returns = "bool",
        .params = thing_equals_params,
        .nparams = 2,
        .wse = 0,
    },
    {
        .name = "filter",
        .returns = "thing<V>",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "get",
        .returns = "(V | any)",
        .params = thing_get_params,
        .nparams = 2,
        .wse = 0,
    },
    {
        .name = "has",
        .returns = "bool",
        .params = thing_has_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "id",
        .returns = "(int | nil)",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "keys",
        .returns = "list<str>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "len",
        .returns = "int",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "map",
        .returns = "list",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "remove",
        .returns = "list<V>",
        .params = thing_remove_params,
        .nparams = 2,
        .wse = 1,
    },
    {
        .name = "ren",
        .returns = "nil",
        .params = thing_ren_params,
        .nparams = 2,
        .wse = 1,
    },
    {
        .name = "restrict",
        .returns = "self",
        .params = thing_restrict_params,
        .nparams = 1,
        .wse = 1,
    },
    {
        .name = "restriction",
        .returns = "(str | nil)",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "search",
        .returns = "list<{parent: (thing | typed), parent_type: str, key: str, key_type: str}>",
        .params = thing_search_params,
        .nparams = 2,
        .wse = 0,
    },
    {
        .name = "set",
        .returns = "any",
        .params = thing_set_params,
        .nparams = 2,
        .wse = 1,
    },
    {
        .name = "to_type",
        .returns = "nil",
        .params = thing_to_type_params,
        .nparams = 1,
        .wse = 1,
    },
    {
        .name = "values",
        .returns = "list<V>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "vmap",
        .returns = "thing",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "wrap",
        .returns = "wrap<self:typed>",
        .params = thing_wrap_params,
        .nparams = 1,
        .wse = 0,
    },
};

/* -------------------------------------------------------------------------
 * Timeval methods (re-use all params from datetime)
 * ------------------------------------------------------------------------- */

static const method_t timeval_methods[] = {
    {
        .name = "extract",
        .returns = "(int | {day: int, gmt_offset: int, hour: int, minute: int, month: int, second: int, year: int})",
        .params = datetime_extract_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "format",
        .returns = "str",
        .params = datetime_format_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "move",
        .returns = "timeval",
        .params = datetime_move_params,
        .nparams = 2,
        .wse = 0,
    },
    {
        .name = "replace",
        .returns = "timeval",
        .params = datetime_replace_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "to",
        .returns = "timeval",
        .params = datetime_to_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "week",
        .returns = "int",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "weekday",
        .returns = "int",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "yday",
        .returns = "int",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "zone",
        .returns = "(str | nil)",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
};

/* -------------------------------------------------------------------------
 * Tuple methods (re-use all params from list)
 * ------------------------------------------------------------------------- */

static const method_t tuple_methods[] = {
    {
        .name = "choice",
        .returns = "T",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "copy",
        .returns = "list<T>",
        .params = optional_deep_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "count",
        .returns = "int",
        .params = list_count_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "dup",
        .returns = "list<T>",
        .params = optional_deep_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "each",
        .returns = "nil",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "every",
        .returns = "bool",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "filter",
        .returns = "list<T>",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "find",
        .returns = "(T | any)",
        .params = list_find_params,
        .nparams = 2,
        .wse = 0,
    },
    {
        .name = "find_index",
        .returns = "(int | nil)",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "first",
        .returns = "(T | any)",
        .params = list_first_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "flat",
        .returns = "list",
        .params = optional_deep_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "has",
        .returns = "bool",
        .params = list_has_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "index_of",
        .returns = "(int | nil)",
        .params = list_index_of_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "is_unique",
        .returns = "bool",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "join",
        .returns = "str",
        .params = list_join_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "last",
        .returns = "(T | any)",
        .params = list_last_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "len",
        .returns = "int",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "map",
        .returns = "list",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "map_id",
        .returns = "list<int>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "map_type",
        .returns = "list<typed>",
        .params = list_map_type_params,
        .nparams = 2,
        .wse = 0,
    },
    {
        .name = "map_wrap",
        .returns = "list<wrap<T:typed>>",
        .params = list_map_wrap_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "max",
        .returns = "T",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "min",
        .returns = "T",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "reduce",
        .returns = "any",
        .params = list_reduce_params,
        .nparams = 2,
        .wse = 0,
    },
    {
        .name = "restriction",
        .returns = "(str | nil)",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "reverse",
        .returns = "list<T>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "some",
        .returns = "bool",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "sort",
        .returns = "list<T>",
        .params = list_sort_params,
        .nparams = 2,
        .wse = 0,
    },
    {
        .name = "sum",
        .returns = "(int | float)",
        .params = list_sum_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "unique",
        .returns = "list<T>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
};

/* -------------------------------------------------------------------------
 * Typed methods  (re-use all params from thing)
 * ------------------------------------------------------------------------- */

static const method_t typed_methods[] = {
    {
        .name = "assign",
        .returns = "self",
        .params = thing_assign_params,
        .nparams = 1,
        .wse = 1,
    },
    {
        .name = "copy",
        .returns = "thing",
        .params = optional_deep_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "dup",
        .returns = "self",
        .params = optional_deep_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "each",
        .returns = "nil",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "equals",
        .returns = "bool",
        .params = thing_equals_params,
        .nparams = 2,
        .wse = 0,
    },
    {
        .name = "filter",
        .returns = "thing",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "get",
        .returns = "any",
        .params = thing_get_params,
        .nparams = 2,
        .wse = 0,
    },
    {
        .name = "has",
        .returns = "bool",
        .params = thing_has_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "id",
        .returns = "(int | nil)",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "keys",
        .returns = "list<str>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "len",
        .returns = "int",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "map",
        .returns = "list",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "search",
        .returns = "list<{parent: (thing | typed), parent_type: str, key: str, key_type: str}>",
        .params = thing_search_params,
        .nparams = 2,
        .wse = 0,
    },
    {
        .name = "set",
        .returns = "any",
        .params = thing_set_params,
        .nparams = 2,
        .wse = 1,
    },
    {
        .name = "to_thing",
        .returns = "nil",
        .params = no_params,
        .nparams = 0,
        .wse = 1,
    },
    {
        .name = "values",
        .returns = "list",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "vmap",
        .returns = "thing",
        .params = callback_params,
        .nparams = 1,
        .wse = 0,
    },
    {
        .name = "wrap",
        .returns = "wrap<self:typed>",
        .params = thing_wrap_params,
        .nparams = 1,
        .wse = 0,
    },
};

/* -------------------------------------------------------------------------
 * Uuid methods
 * ------------------------------------------------------------------------- */

static const method_t uuid_methods[] = { };

/* -------------------------------------------------------------------------
 * Wrap methods
 * ------------------------------------------------------------------------- */

static const method_t wrap_methods[] = {
    {
        .name = "unwrap",
        .returns = "(thing | typed)",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
    },
};

/* -------------------------------------------------------------------------
 * Built-in types
 * ------------------------------------------------------------------------- */
static const type_t builtin_types[] = {
    {
        .t_name = "anonymous",
        .methods = anonymous_methods,
        .nmethods = sizeof(anonymous_methods) / sizeof(anonymous_methods[0]),
    },
    {
        .t_name = "bool",
        .methods = bool_methods,
        .nmethods = sizeof(bool_methods) / sizeof(bool_methods[0]),
    },
    {
        .t_name = "bytes",
        .methods = bytes_methods,
        .nmethods = sizeof(bytes_methods) / sizeof(bytes_methods[0]),
    },
    {
        .t_name = "closure",
        .methods = closure_methods,
        .nmethods = sizeof(closure_methods) / sizeof(closure_methods[0]),
    },
    {
        .t_name = "datetime",
        .methods = datetime_methods,
        .nmethods = sizeof(datetime_methods) / sizeof(datetime_methods[0]),
    },
    {
        .t_name = "dict",
        .methods = dict_methods,
        .nmethods = sizeof(dict_methods) / sizeof(dict_methods[0]),
    },
    {
        .t_name = "enum",
        .methods = enum_methods,
        .nmethods = sizeof(enum_methods) / sizeof(enum_methods[0]),
    },
    {
        .t_name = "error",
        .methods = error_methods,
        .nmethods = sizeof(error_methods) / sizeof(error_methods[0]),
    },
    {
        .t_name = "float",
        .methods = float_methods,
        .nmethods = sizeof(float_methods) / sizeof(float_methods[0]),
    },
    {
        .t_name = "future",
        .methods = future_methods,
        .nmethods = sizeof(future_methods) / sizeof(future_methods[0]),
    },
    {
        .t_name = "int",
        .methods = int_methods,
        .nmethods = sizeof(int_methods) / sizeof(int_methods[0]),
    },
    {
        .t_name = "list",
        .methods = list_methods,
        .nmethods = sizeof(list_methods) / sizeof(list_methods[0]),
    },
    {
        .t_name = "mpdata",
        .methods = mpdata_methods,
        .nmethods = sizeof(mpdata_methods) / sizeof(mpdata_methods[0]),
    },
    {
        .t_name = "nil",
        .methods = nil_methods,
        .nmethods = sizeof(nil_methods) / sizeof(nil_methods[0]),
    },
    {
        .t_name = "regex",
        .methods = regex_methods,
        .nmethods = sizeof(regex_methods) / sizeof(regex_methods[0]),
    },
    {
        .t_name = "room",
        .methods = room_methods,
        .nmethods = sizeof(room_methods) / sizeof(room_methods[0]),
    },
    {
        .t_name = "set",
        .methods = set_methods,
        .nmethods = sizeof(set_methods) / sizeof(set_methods[0]),
    },
    {
        .t_name = "str",
        .methods = str_methods,
        .nmethods = sizeof(str_methods) / sizeof(str_methods[0]),
    },
    {
        .t_name = "task",
        .methods = task_methods,
        .nmethods = sizeof(task_methods) / sizeof(task_methods[0]),
    },
    {
        .t_name = "template",
        .methods = template_methods,
        .nmethods = sizeof(template_methods) / sizeof(template_methods[0]),
    },
    {
        .t_name = "thing",
        .methods = thing_methods,
        .nmethods = sizeof(thing_methods) / sizeof(thing_methods[0]),
    },
    {
        .t_name = "timeval",
        .methods = timeval_methods,
        .nmethods = sizeof(timeval_methods) / sizeof(timeval_methods[0]),
    },
    {
        .t_name = "tuple",
        .methods = tuple_methods,
        .nmethods = sizeof(tuple_methods) / sizeof(tuple_methods[0]),
    },
    {
        .t_name = "typed",
        .methods = typed_methods,
        .nmethods = sizeof(typed_methods) / sizeof(typed_methods[0]),
    },
    {
        .t_name = "uuid",
        .methods = uuid_methods,
        .nmethods = sizeof(uuid_methods) / sizeof(uuid_methods[0]),
    },
    {
        .t_name = "wrap",
        .methods = wrap_methods,
        .nmethods = sizeof(wrap_methods) / sizeof(wrap_methods[0]),
    },
};

/* -------------------------------------------------------------------------
 * Packers
 * ------------------------------------------------------------------------- */
static inline int builtins__pack_params(
        const param_t *params,
        size_t nparams,
        msgpack_packer *pk)
{
    if (mp_pack_str(pk, "params") || msgpack_pack_array(pk, nparams))
        return -1;

    for (size_t i = 0; i < nparams; i++)
    {
        size_t nfields = 2 + !!params[i].optional + !!params[i].variadic;
        if (msgpack_pack_map(pk, nfields) ||
            mp_pack_str(pk, "name") || mp_pack_str(pk, params[i].name) ||
            mp_pack_str(pk, "type") || mp_pack_str(pk, params[i].type))
            return -1;

        if (params[i].optional &&
            (mp_pack_str(pk, "optional") || mp_pack_bool(pk, 1)))
            return -1;
        if (params[i].variadic &&
            (mp_pack_str(pk, "variadic") || mp_pack_bool(pk, 1)))
            return -1;
    }
    return 0;
}

static inline int builtins__pack_method(
        const method_t *m,
        const type_t *t,
        msgpack_packer *pk)
{
    return -(
        msgpack_pack_map(pk, 5 + m->wse) ||
        mp_pack_str(pk, "kind") || mp_pack_str(pk, "method") ||
        mp_pack_str(pk, "name") || mp_pack_str(pk, m->name) ||
        mp_pack_str(pk, "owner") || mp_pack_str(pk, t->t_name) ||
        builtins__pack_params(m->params, m->nparams, pk) ||
        mp_pack_str(pk, "returns") || mp_pack_str(pk, m->returns) ||
        (m->wse && (
            mp_pack_str(pk, "wse") || msgpack_pack_true(pk)
        ))
    );
}

static inline int builtins__pack_type(const type_t *t, msgpack_packer *pk)
{
    if (msgpack_pack_map(pk, 3) ||
        mp_pack_str(pk, "kind") || mp_pack_str(pk, "builtin_type") ||
        mp_pack_str(pk, "name") || mp_pack_str(pk, t->t_name) ||
        mp_pack_str(pk, "methods") || msgpack_pack_map(pk, t->nmethods))
        return -1;

    for (size_t j = 0; j < t->nmethods; j++)
    {
        const method_t *m = &t->methods[j];
        if (mp_pack_str(pk, m->name) || builtins__pack_method(m, t, pk))
            return -1;
    }
    return 0;
}

ti_raw_t *ti_builtin_types_method_get(
        const char *base, size_t base_n,
        const char *member, size_t member_n)
{
    ti_raw_t *raw;
    msgpack_sbuffer buffer;
    msgpack_packer pk;

    unsigned int key = builtins__t_hash(base, base_n);
    const type_t *t = key <= T_MAX_HASH_VALUE
            ? builtins__t_map[key]
            : NULL;
    if (!t || strlen(t->t_name) != base_n || memcmp(t->t_name, base, base_n))
        return NULL;

    for (size_t j = 0; j < t->nmethods; j++)
    {
        const method_t *m = &t->methods[j];
        if (strlen(m->name) == member_n &&
            memcmp(m->name, member, member_n) == 0)
        {
            mp_sbuffer_alloc_init(&buffer, sizeof(ti_raw_t), sizeof(ti_raw_t));
            msgpack_packer_init(&pk, &buffer, msgpack_sbuffer_write);
            if (builtins__pack_method(m, t, &pk))
            {
                msgpack_sbuffer_destroy(&buffer);
                return NULL;  /* handle alloc error as not found */
            }
            raw = (ti_raw_t *)buffer.data;
            ti_raw_init(raw, TI_VAL_MPDATA, buffer.size);
            return raw;
        }
    }
    return NULL;
}

ti_raw_t *ti_builtin_types_get(const char *s, size_t n)
{
    ti_raw_t *raw;
    msgpack_sbuffer buffer;
    msgpack_packer pk;

    unsigned int key = builtins__t_hash(s, n);
    const type_t *t = key <= T_MAX_HASH_VALUE
            ? builtins__t_map[key]
            : NULL;
    if (!t || strlen(t->t_name) != n || memcmp(t->t_name, s, n))
        return NULL;

    mp_sbuffer_alloc_init(&buffer, sizeof(ti_raw_t), sizeof(ti_raw_t));
    msgpack_packer_init(&pk, &buffer, msgpack_sbuffer_write);

    if (builtins__pack_type(t, &pk))
    {
        msgpack_sbuffer_destroy(&buffer);
        return NULL;  /* handle alloc error as not found */
    }

    raw = (ti_raw_t *)buffer.data;
    ti_raw_init(raw, TI_VAL_MPDATA, buffer.size);
    return raw;
}

int ti_builtin_types_pack(msgpack_packer *pk)
{
    size_t ntypes = sizeof(builtin_types) / sizeof(builtin_types[0]);

    if (msgpack_pack_map(pk, ntypes))
        return -1;

    for (size_t i = 0; i < ntypes; i++)
    {
        const type_t *t = &builtin_types[i];
        if (mp_pack_str(pk, t->t_name) || builtins__pack_type(t, pk))
            return -1;
    }
    return 0;
}

void ti_builtin_types_init(void)
{
    for (size_t i = 0, n = T_TOTAL_KEYWORDS; i < n; ++i)
    {
        const type_t *t = &builtin_types[i];
        uint32_t key = builtins__t_hash(t->t_name, strlen(t->t_name));
        assert(builtins__t_map[key] == NULL);
        assert(key <= T_MAX_HASH_VALUE);
        builtins__t_map[key] = t;
    }
}