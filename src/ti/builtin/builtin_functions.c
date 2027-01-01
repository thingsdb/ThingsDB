#include <msgpack.h>
#include <stddef.h>
#include <stdint.h>
#include <ti/builtin/builtin_functions.h>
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
    const char *f_name;
    const char *returns;
    const param_t *params;
    size_t nparams;
    _Bool wse;
    uint8_t scopes;
} fn_t;

static const param_t no_params[] = {0};
static const param_t is_params[] = {
    { "value", "any", .optional=0, .variadic=0 },
};
static const param_t math_number_params[] = {
    { "number", "(int | float)", .optional=0, .variadic=0 },
};
static const param_t err_params[] = {
    { "error_msg", "str", .optional=1, .variadic=0 },
};

/*
 * Hash for Built-in Functions
 *
 *  pcre2grep -o1 '\.f_name\s\=\s\"(\w+)' builtin_functions.c | gperf -E -k '*,1,$' -m 800 --constants-prefix F_
 */
enum
{
    F_TOTAL_KEYWORDS = 211,
    F_MIN_WORD_LENGTH = 3,
    F_MAX_WORD_LENGTH = 17,
    F_MIN_HASH_VALUE = 31,
    F_MAX_HASH_VALUE = 545
};

static const fn_t *builtins__f_map[F_MAX_HASH_VALUE+1];

static inline unsigned int builtins__f_hash(
        register const char *s,
        register size_t n)
{
    static unsigned short asso_values[] =
    {
        546, 546, 546, 546, 546, 546, 546, 546, 546, 546,
        546, 546, 546, 546, 546, 546, 546, 546, 546, 546,
        546, 546, 546, 546, 546, 546, 546, 546, 546, 546,
        546, 546, 546, 546, 546, 546, 546, 546, 546, 546,
        546, 546, 546, 546, 546, 546, 546, 546,   9,   9,
        11, 546,   9, 546,   9, 546,  10, 546, 546, 546,
        546, 546, 546, 546, 546, 546, 546, 546, 546, 546,
        546, 546, 546, 546, 546, 546, 546, 546, 546, 546,
        546, 546, 546, 546, 546, 546, 546, 546, 546, 546,
        546, 546, 546, 546, 546,   9, 546,  13,  69,  74,
        30,  10,  57, 231, 102,   9,  15,  39,  48,  12,
        13,   9,  69,  11,   9,   9,  11,  14,  51, 194,
        56,  37,  74, 546, 546, 546, 546, 546, 546, 546,
        546, 546, 546, 546, 546, 546, 546, 546, 546, 546,
        546, 546, 546, 546, 546, 546, 546, 546, 546, 546,
        546, 546, 546, 546, 546, 546, 546, 546, 546, 546,
        546, 546, 546, 546, 546, 546, 546, 546, 546, 546,
        546, 546, 546, 546, 546, 546, 546, 546, 546, 546,
        546, 546, 546, 546, 546, 546, 546, 546, 546, 546,
        546, 546, 546, 546, 546, 546, 546, 546, 546, 546,
        546, 546, 546, 546, 546, 546, 546, 546, 546, 546,
        546, 546, 546, 546, 546, 546, 546, 546, 546, 546,
        546, 546, 546, 546, 546, 546, 546, 546, 546, 546,
        546, 546, 546, 546, 546, 546, 546, 546, 546, 546,
        546, 546, 546, 546, 546, 546, 546, 546, 546, 546,
        546, 546, 546, 546, 546, 546
    };

    register unsigned int hval = n;

    switch (hval)
    {
        default:
            hval += asso_values[(unsigned char)s[16]];
            /*fall through*/
        case 16:
            hval += asso_values[(unsigned char)s[15]];
            /*fall through*/
        case 15:
            hval += asso_values[(unsigned char)s[14]];
            /*fall through*/
        case 14:
            hval += asso_values[(unsigned char)s[13]];
            /*fall through*/
        case 13:
            hval += asso_values[(unsigned char)s[12]];
            /*fall through*/
        case 12:
            hval += asso_values[(unsigned char)s[11]];
            /*fall through*/
        case 11:
            hval += asso_values[(unsigned char)s[10]];
            /*fall through*/
        case 10:
            hval += asso_values[(unsigned char)s[9]];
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
 * Built-in functions
 * ------------------------------------------------------------------------- */
static const param_t fn_alt_raise_params[] = {
    { "statement", "any", .optional=0, .variadic=0 },
    { "error_code", "int", .optional=0, .variadic=0 },
    { "error_msg", "str", .optional=1, .variadic=0 },
};
static const param_t fn_ano_params[] = {
    { "value", "(thing | typed)", .optional=0, .variadic=0 },
};
static const param_t fn_assert_params[] = {
    { "statement", "any", .optional=0, .variadic=0 },
    { "error_msg", "str", .optional=1, .variadic=0 },
};
static const param_t fn_base64_decode_params[] = {
    { "encoded", "(str | bytes)", .optional=0, .variadic=0 },
};
static const param_t fn_base64_encode_params[] = {
    { "data", "(str | bytes)", .optional=0, .variadic=0 },
};
static const param_t fn_bool_params[] = {
    { "value", "any", .optional=1, .variadic=0 },
};
static const param_t fn_bytes_params[] = {
    { "value", "(str | bytes | mpdata | uuid | enum)", .optional=1, .variadic=0 },
};
static const param_t fn_closure_params[] = {
    { "value", "str", .optional=1, .variadic=0 },
};
static const param_t fn_commit_params[] = {
    { "message", "str", .optional=0, .variadic=0 },
};
static const param_t fn_datetime_params[] = {
    { "ts_or_str_or_year", "(int | float | str)", .optional=1, .variadic=0 },
    { "fmt_or_month", "(str | int)", .optional=1, .variadic=0 },
    { "day", "int", .optional=1, .variadic=0 },
    { "hour_or_zone", "(int | str)", .optional=1, .variadic=0 },
    { "minute_or_zone", "(int | str)", .optional=1, .variadic=0 },
    { "second_or_zone", "(int | str)", .optional=1, .variadic=0 },
    { "zone", "str", .optional=1, .variadic=0 },
};
static const param_t fn_deep_params[] = {
    { "deep", "int", .optional=1, .variadic=0 },
};
static const param_t fn_del_enum_params[] = {
    { "enum", "str", .optional=0, .variadic=0 },
};
static const param_t fn_del_type_params[] = {
    { "type", "str", .optional=0, .variadic=0 },
};
static const param_t fn_dict_params[] = {
    { "value", "(list<[(int | str | uuid), any]> | tuple<[(int | str | uuid), any]>)", .optional=1, .variadic=0 },
};
static const param_t fn_enum_params[] = {
    { "enum", "str", .optional=0, .variadic=0 },
    { "value", "(int | float | str | bytes | thing | typed)", .optional=1, .variadic=0 },
};
static const param_t fn_enum_info_params[] = {
    { "enum", "str", .optional=0, .variadic=0 },
};
static const param_t fn_enum_map_params[] = {
    { "enum", "str", .optional=0, .variadic=0 },
};
static const param_t fn_err_params[] = {
    { "error_code", "int", .optional=1, .variadic=0 },
    { "error_msg", "str", .optional=1, .variadic=0 },
};
static const param_t fn_export_params[] = {
    { "options", "{dump?: bool}", .optional=1, .variadic=0 },
};
static const param_t fn_float_params[] = {
    { "value", "(int | float | bool | datetime | timeval | str | error | enum)", .optional=1, .variadic=0 },
};
static const param_t fn_fut_params[] = {
    { "callback", "closure", .optional=0, .variadic=0 },
    { "args", "list", .optional=1, .variadic=0 },
};
static const param_t fn_future_params[] = {
    { "request_or_callback", "(thing | typed | nil | closure)", .optional=0, .variadic=0 },
    { "arg", "any", .optional=1, .variadic=1 },
};
static const param_t fn_has_enum_params[] = {
    { "enum", "str", .optional=0, .variadic=0 },
};
static const param_t fn_has_type_params[] = {
    { "type", "str", .optional=0, .variadic=0 },
};
static const param_t fn_has_var_params[] = {
    { "var", "str", .optional=0, .variadic=0 },
};
static const param_t fn_history_enabled_params[] = {
    { "scope", "str", .optional=1, .variadic=0 },
};
static const param_t fn_import_params[] = {
    { "data", "bytes", .optional=0, .variadic=0 },
    { "options", "{import_tasks?: bool}", .optional=1, .variadic=0 },
};
static const param_t fn_int_params[] = {
    { "value", "(int | float | bool | datetime | timeval | str | error | enum)", .optional=1, .variadic=0 },
};
static const param_t fn_interface_params[] = {
    { "interface", "str", .optional=0, .variadic=0 },
};
static const param_t fn_interfaces_params[] = {
    { "options",
      "{"
          "include_builtins?: bool, "
          "include_root?: bool, "
          "include_types?: bool, "
          "include_wpo_types?: bool, "
          "include_wpo_names?: bool, "
          "include_enums?: bool, "
          "include_procedures?: bool, "
          "include_modules?: bool"
      "}",
      .optional=1, .variadic=0
    },
};
static const param_t fn_json_dump_params[] = {
    { "value", "any", .optional=0, .variadic=0 },
    { "options", "{deep?: int, flags?: int, beautify?: bool}", .optional=1, .variadic=0 },
};
static const param_t fn_json_load_params[] = {
    { "string", "str", .optional=0, .variadic=0 },
};

static const param_t fn_list_params[] = {
    { "value", "(list | tuple | set | dict)", .optional=1, .variadic=0 },
};
static const param_t fn_log_params[] = {
    { "value", "any", .optional=0, .variadic=0 },
};
static const param_t fn_math_pow_params[] = {
    { "base", "(int | float)", .optional=0, .variadic=0 },
    { "power", "(int | float)", .optional=0, .variadic=0 },
};
static const param_t fn_math_round_params[] = {
    { "number", "(int | float)", .optional=0, .variadic=0 },
    { "places", "int", .optional=1, .variadic=0 },
};
static const param_t fn_mod_enum_params[] = {
    { "enum", "str", .optional=0, .variadic=0 },
    { "action", "('add' | 'def' | 'del' | 'mod' | 'ren')", .optional=0, .variadic=0 },
    { "name", "str", .optional=0, .variadic=0 },
    { "value", "(int | float | str | bytes | thing | typed | closure)", .optional=1, .variadic=0 },
};
static const param_t fn_mod_type_params[] = {
    { "type", "str", .optional=0, .variadic=0 },
    { "action", "('add' | 'all' | 'del' | 'hid' | 'idx' | 'mod' | 'nro' | 'rel' | 'ren' | 'row' | 'wpo')", .optional=0, .variadic=0 },
    { "arg0", "(str | closure | bool | list<str> | tuple<str> | nil)", .optional=0, .variadic=0 },
    { "arg1", "any", .optional=1, .variadic=0 },
    { "arg2", "any", .optional=1, .variadic=0 },
};
static const param_t fn_new_params[] = {
    { "type", "str", .optional=0, .variadic=0 },
    { "init", "(thing | typed)", .optional=1, .variadic=0 },
};
static const param_t fn_new_type_params[] = {
    { "name", "str", .optional=0, .variadic=0 },
    { "flags", "int", .optional=1, .variadic=0 },
};
static const param_t fn_nse_params[] = {
    { "statement", "any", .optional=1, .variadic=0 },
};
static const param_t fn_pack_params[] = {
    { "value", "any", .optional=0, .variadic=0 },
};
static const param_t fn_raise_params[] = {
    { "err", "(error | str)", .optional=1, .variadic=0 },
};
static const param_t fn_randint_params[] = {
    { "start", "int", .optional=0, .variadic=0 },
    { "end", "int", .optional=0, .variadic=0 },
};
static const param_t fn_randstr_params[] = {
    { "length", "int", .optional=0, .variadic=0 },
    { "character_set", "str", .optional=1, .variadic=0 },
};
static const param_t fn_range_params[] = {
    { "start_or_stop", "int", .optional=0, .variadic=0 },
    { "stop", "int", .optional=1, .variadic=0 },
    { "step", "int", .optional=1, .variadic=0 },
};
static const param_t fn_refs_params[] = {
    { "value", "any", .optional=0, .variadic=0 },
};
static const param_t fn_regex_params[] = {
    { "pattern", "str", .optional=0, .variadic=0 },
    { "flags", "str", .optional=1, .variadic=0 },
};
static const param_t fn_rename_enum_params[] = {
    { "enum", "str", .optional=0, .variadic=0 },
    { "new_name", "str", .optional=0, .variadic=0 },
};
static const param_t fn_rename_type_params[] = {
    { "type", "str", .optional=0, .variadic=0 },
    { "new_name", "str", .optional=0, .variadic=0 },
};
static const param_t fn_room_params[] = {
    { "id_or_name", "(int | str)", .optional=1, .variadic=0 },
};
static const param_t fn_set_params[] = {
    { "list_or_thing", "(list<(thing | typed)> | thing | typed | set)", .optional=1, .variadic=0 },
    { "things", "(thing | typed)", .optional=1, .variadic=1 },
};
static const param_t fn_set_enum_params[] = {
    { "enum", "str", .optional=0, .variadic=0 },
    { "members", "(thing | typed)", .optional=0, .variadic=0 },
};
static const param_t fn_set_interface_params[] = {
    { "interface", "str", .optional=0, .variadic=0 },
    { "signature", "str", .optional=0, .variadic=0 },
};
static const param_t fn_session_pack_params[] = {
    { "data", "any", .optional=0, .variadic=0 },
};
static const param_t fn_session_set_params[] = {
    { "session",
      "{"
          "expiration?: (datetime | timeval), "
          "data?: mpdata, "
          "refresh?: (nil | {"
              "threshold: int, "
              "extend_by: int"
          "}), "
          "rooms?: list<room>"
      "}",
      .optional=0, .variadic=0
    },
};
static const param_t fn_set_on_session_params[] = {
    { "on_session_cb", "(closure | nil)", .optional=0, .variadic=0 },
};
static const param_t fn_set_type_params[] = {
    { "type", "str", .optional=0, .variadic=0 },
    { "fields", "(thing | typed)", .optional=0, .variadic=0 },
    { "flags", "int", .optional=1, .variadic=0 },
};
static const param_t fn_str_params[] = {
    { "value", "any", .optional=1, .variadic=0 },
};
static const param_t fn_task_params[] = {
    { "id_or_start", "(int | datetime | timeval)", .optional=1, .variadic=0 },
    { "closure", "closure", .optional=1, .variadic=0 },
    { "args", "(list | tuple)", .optional=1, .variadic=0 },
};
static const param_t fn_template_params[] = {
    { "string", "str", .optional=0, .variadic=0 },
};
static const param_t fn_thing_params[] = {
    { "id", "int", .optional=1, .variadic=0 },
};
static const param_t fn_timeit_params[] = {
    { "statement", "any", .optional=0, .variadic=0 },
};
static const param_t fn_try_params[] = {
    { "statement", "any", .optional=0, .variadic=0 },
    { "catch", "error", .optional=1, .variadic=1 },
};
static const param_t fn_type_params[] = {
    { "value", "any", .optional=0, .variadic=0 },
};
static const param_t fn_type_all_params[] = {
    { "type", "str", .optional=0, .variadic=0 },
};
static const param_t fn_type_assert_params[] = {
    { "value", "any", .optional=0, .variadic=0 },
    { "types", "(str | list<str>)", .optional=0, .variadic=0 },
    { "error_msg", "str", .optional=1, .variadic=0 },
};
static const param_t fn_type_count_params[] = {
    { "type", "str", .optional=0, .variadic=0 },
};
static const param_t fn_type_info_params[] = {
    { "type", "str", .optional=0, .variadic=0 },
};
static const param_t fn_uuid_params[] = {
    { "value", "(bytes | str)", .optional=1, .variadic=0 },
};
static const param_t fn_wse_params[] = {
    { "statement", "any", .optional=1, .variadic=0 },
};
/* ---------- Func API ---------------------------------------------- */
static const param_t fn_del_func_params[] = {
    { "func", "str", .optional=0, .variadic=0 },
};
static const param_t fn_has_func_params[] = {
    { "func", "str", .optional=0, .variadic=0 },
};
static const param_t fn_mod_func_params[] = {
    { "func", "str", .optional=0, .variadic=0 },
    { "closure", "closure", .optional=0, .variadic=0 },
};
static const param_t fn_new_func_params[] = {
    { "name", "str", .optional=0, .variadic=0 },
    { "closure", "closure", .optional=0, .variadic=0 },
};
static const param_t fn_func_doc_params[] = {
    { "func", "str", .optional=0, .variadic=0 },
};
static const param_t fn_func_info_params[] = {
    { "func", "str", .optional=0, .variadic=0 },
};
static const param_t fn_rename_func_params[] = {
    { "func", "str", .optional=0, .variadic=0 },
    { "new_name", "str", .optional=0, .variadic=0 },
};
/* ---------- Procedures API ---------------------------------------------- */
static const param_t fn_del_procedure_params[] = {
    { "procedure", "str", .optional=0, .variadic=0 },
};
static const param_t fn_has_procedure_params[] = {
    { "procedure", "str", .optional=0, .variadic=0 },
};
static const param_t fn_mod_procedure_params[] = {
    { "procedure", "str", .optional=0, .variadic=0 },
    { "closure", "closure", .optional=0, .variadic=0 },
};
static const param_t fn_new_procedure_params[] = {
    { "name", "str", .optional=0, .variadic=0 },
    { "closure", "closure", .optional=0, .variadic=0 },
};
static const param_t fn_procedure_doc_params[] = {
    { "procedure", "str", .optional=0, .variadic=0 },
};
static const param_t fn_procedure_info_params[] = {
    { "procedure", "str", .optional=0, .variadic=0 },
};
static const param_t fn_rename_procedure_params[] = {
    { "procedure", "str", .optional=0, .variadic=0 },
    { "new_name", "str", .optional=0, .variadic=0 },
};
static const param_t fn_run_params[] = {
    { "procedure", "str", .optional=0, .variadic=0 },
    { "args", "any", .optional=1, .variadic=1 },
};
/* ---------- ThingsDB API ---------------------------------------------- */
static const param_t fn_collection_info_params[] = {
    { "collection", "str", .optional=0, .variadic=0 },
};
static const param_t fn_del_collection_params[] = {
    { "collection", "str", .optional=0, .variadic=0 },
};
static const param_t fn_del_history_params[] = {
    { "options",
      "{"
          "scope?: str, "
          "id?: int, "
          "contains?: str, "
          "match?: regex, "
          "first?: int, "
          "last?: int, "
          "before?: (datetime | timeval), "
          "after?: (datetime | timeval), "
          "has_err?: bool"
      "}",
      .optional=0, .variadic=0
    },
};
static const param_t fn_del_module_params[] = {
    { "module", "str", .optional=0, .variadic=0 },
};
static const param_t fn_del_node_params[] = {
    { "node_id", "int", .optional=0, .variadic=0 },
};
static const param_t fn_del_token_params[] = {
    { "token_key", "str", .optional=0, .variadic=0 },
};
static const param_t fn_del_user_params[] = {
    { "user", "str", .optional=0, .variadic=0 },
};
static const param_t fn_deploy_module_params[] = {
    { "module", "str", .optional=0, .variadic=0 },
    { "source_or_data", "(str | bytes | nil)", .optional=0, .variadic=0 },
};
static const param_t fn_grant_params[] = {
    { "scope", "str", .optional=0, .variadic=0 },
    { "user", "str", .optional=0, .variadic=0 },
    { "auth_flags", "int", .optional=0, .variadic=0 },
};
static const param_t fn_has_collection_params[] = {
    { "collection", "str", .optional=0, .variadic=0 },
};
static const param_t fn_has_module_params[] = {
    { "module", "str", .optional=0, .variadic=0 },
};
static const param_t fn_has_node_params[] = {
    { "node_id", "int", .optional=0, .variadic=0 },
};
static const param_t fn_has_token_params[] = {
    { "token_key", "str", .optional=0, .variadic=0 },
};
static const param_t fn_has_user_params[] = {
    { "user", "str", .optional=0, .variadic=0 },
};
static const param_t fn_history_params[] = {
    { "options",
      "{"
          "scope?: str, "
          "detail?: bool, "
          "id?: int, "
          "contains?: str, "
          "match?: regex, "
          "first?: int, "
          "last?: int, "
          "before?: (datetime | timeval), "
          "after?: (datetime | timeval), "
          "has_err?: bool"
      "}",
      .optional=0, .variadic=0
    },
};
static const param_t fn_module_info_params[] = {
    { "module", "str", .optional=0, .variadic=0 },
};
static const param_t fn_new_collection_params[] = {
    { "name", "str", .optional=0, .variadic=0 },
};
static const param_t fn_new_module_params[] = {
    { "name", "str", .optional=0, .variadic=0 },
    { "source", "str", .optional=0, .variadic=0 },
};
static const param_t fn_new_node_params[] = {
    { "secret", "str", .optional=0, .variadic=0 },
    { "host", "str", .optional=0, .variadic=0 },
    { "port", "int", .optional=1, .variadic=0 },
};
static const param_t fn_new_token_params[] = {
    { "user", "str", .optional=0, .variadic=0 },
    { "expiration_time", "(datetime | nil)", .optional=1, .variadic=0 },
    { "description", "str", .optional=1, .variadic=0 },
};
static const param_t fn_new_user_params[] = {
    { "name", "str", .optional=0, .variadic=0 },
};
static const param_t fn_refresh_module_params[] = {
    { "module", "str", .optional=0, .variadic=0 },
};
static const param_t fn_rename_collection_params[] = {
    { "collection", "str", .optional=0, .variadic=0 },
    { "new_name", "str", .optional=0, .variadic=0 },
};
static const param_t fn_rename_module_params[] = {
    { "module", "str", .optional=0, .variadic=0 },
    { "new_name", "str", .optional=0, .variadic=0 },
};
static const param_t fn_rename_user_params[] = {
    { "user", "str", .optional=0, .variadic=0 },
    { "new_name", "str", .optional=0, .variadic=0 },
};
static const param_t fn_restore_params[] = {
    { "filename", "str", .optional=0, .variadic=0 },
    { "options", "{take_access?: bool, restore_tasks?: bool}", .optional=1, .variadic=0 },
};
static const param_t fn_revoke_params[] = {
    { "scope", "str", .optional=0, .variadic=0 },
    { "user", "str", .optional=0, .variadic=0 },
    { "auth_flags", "int", .optional=0, .variadic=0 },
};
static const param_t fn_set_default_deep_params[] = {
    { "scope", "str", .optional=0, .variadic=0 },
    { "deep", "int", .optional=0, .variadic=0 },
};
static const param_t fn_set_history_params[] = {
    { "scope", "str", .optional=0, .variadic=0 },
    { "state", "bool", .optional=0, .variadic=0 },
};
static const param_t fn_set_module_conf_params[] = {
    { "module", "str", .optional=0, .variadic=0 },
    { "config", "any", .optional=0, .variadic=0 },
};
static const param_t fn_set_module_scope_params[] = {
    { "module", "str", .optional=0, .variadic=0 },
    { "scope", "(str | nil)", .optional=0, .variadic=0 },
};
static const param_t fn_set_password_params[] = {
    { "user", "str", .optional=0, .variadic=0 },
    { "new_password", "(str | nil)", .optional=0, .variadic=0 },
};
static const param_t fn_set_time_zone_params[] = {
    { "scope", "str", .optional=0, .variadic=0 },
    { "zone", "str", .optional=0, .variadic=0 },
};
static const param_t fn_user_info_params[] = {
    { "user", "str", .optional=0, .variadic=0 },
};
static const param_t fn_whitelist_add_params[] = {
    { "user", "str", .optional=0, .variadic=0 },
    { "whitelist", "('procedures' | 'rooms')", .optional=0, .variadic=0 },
    { "rule", "(str | regex)", .optional=1, .variadic=0 },
};
static const param_t fn_whitelist_del_params[] = {
    { "user", "str", .optional=0, .variadic=0 },
    { "whitelist", "('procedures' | 'rooms')", .optional=0, .variadic=0 },
    { "rule", "(str | regex)", .optional=1, .variadic=0 },
};
static const param_t fn_backup_info_params[] = {
    { "backup_id", "int", .optional=0, .variadic=0 },
};
static const param_t fn_del_backup_params[] = {
    { "backup_id", "int", .optional=0, .variadic=0 },
    { "delete_files", "bool", .optional=1, .variadic=0 },
};
static const param_t fn_has_backup_params[] = {
    { "backup_id", "int", .optional=0, .variadic=0 },
};
static const param_t fn_new_backup_params[] = {
    { "file_template", "str", .optional=0, .variadic=0 },
    { "start_ts", "(nil | datetime | timeval)", .optional=1, .variadic=0 },
    { "repeat", "int", .optional=1, .variadic=0 },
    { "max_files", "int", .optional=1, .variadic=0 },
};
static const param_t fn_restart_module_params[] = {
    { "module", "name", .optional=0, .variadic=0 },
};
static const param_t fn_set_log_level_params[] = {
    { "log_level", "int", .optional=0, .variadic=0 },
};

static const fn_t builtin_fns[] = {
    /*----------------------------------------------------------------------
     *  Collection API
     * --------------------------------------------------------------------- */
    {
        .f_name = "alt_raise",
        .returns = "any",
        .params = fn_alt_raise_params,
        .nparams = 3,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "ano",
        .returns = "anonymous",
        .params = fn_ano_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "assert",
        .returns = "nil",
        .params = fn_assert_params,
        .nparams = 2,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "base64_decode",
        .returns = "bytes",
        .params = fn_base64_decode_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "base64_encode",
        .returns = "str",
        .params = fn_base64_encode_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "bool",
        .returns = "bool",
        .params = fn_bool_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "bytes",
        .returns = "bytes",
        .params = fn_bytes_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "change_id",
        .returns = "(int | nil)",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "closure",
        .returns = "closure",
        .params = fn_closure_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "commit",
        .returns = "nil",
        .params = fn_commit_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB | TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "datetime",
        .returns = "datetime",
        .params = fn_datetime_params,
        .nparams = 7,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "deep",
        .returns = "int",
        .params = fn_deep_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "del_enum",
        .returns = "nil",
        .params = fn_del_enum_params,
        .nparams = 1,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "del_type",
        .returns = "nil",
        .params = fn_del_type_params,
        .nparams = 1,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "dict",
        .returns = "dict",
        .params = fn_dict_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "enum",
        .returns = "enum",
        .params = fn_enum_params,
        .nparams = 2,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "enum_info",
        .returns = "mpdata<{"
            "created_at: int, "
            "default: str, "
            "enum_id: int, "
            "members: list<[str, any]>, "
            "methods: thing<{"
                "arguments: list<str>, "
                "definition: str, "
                "doc: str, "
                "with_side_effects: bool"
            "}>, "
            "modified_at: (int | nil), "
            "name: str"
        "}>",
        .params = fn_enum_info_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "enum_map",
        .returns = "thing<(int | float | str | bytes | thing | typed)>",
        .params = fn_enum_map_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "enums_info",
        .returns = "list<mpdata<{"
            "created_at: int, "
            "default: str, "
            "enum_id: int, "
            "members: list<[str, any]>, "
            "methods: thing<{"
                "arguments: list<str>, "
                "definition: str, "
                "doc: str, "
                "with_side_effects: bool"
            "}>, "
            "modified_at: (int | nil), "
            "name: str"
        "}>>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "err",
        .returns = "error",
        .params = fn_err_params,
        .nparams = 2,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "export",
        .returns = "(str | bytes)",
        .params = fn_export_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "float",
        .returns = "float",
        .params = fn_float_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "fut",
        .returns = "future",
        .params = fn_fut_params,
        .nparams = 2,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "future",
        .returns = "future",
        .params = fn_future_params,
        .nparams = 2,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "get_on_session",
        .returns = "(closure | nil)",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB | TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "has_enum",
        .returns = "bool",
        .params = fn_has_enum_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "has_type",
        .returns = "bool",
        .params = fn_has_type_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "has_var",
        .returns = "bool",
        .params = fn_has_var_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "history_enabled",
        .returns = "bool",
        .params = fn_history_enabled_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB | TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "import",
        .returns = "nil",
        .params = fn_import_params,
        .nparams = 2,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "int",
        .returns = "int",
        .params = fn_int_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "interface",
        .returns = "mpdata<{"
            "kind: str, "
            "name: str, "
            "owner?: str, "
            "params: [{"
                "name: str, "
                "type: str, "
                "optional?: bool, "
                "variadic?: bool"
            "}], "
            "returns: str, "
            "wse?: bool"
        "}>",
        .params = fn_interface_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "interfaces",
        .returns = "mpdata<{"
            "schema: int, "
            "version: str, "
            "scope: str, "
            "root?: {"
                "kind: str, "
                "name?: str, "
                "type?: str, "
                "keys?: {str: str}"
            "}, "
            "types?: thing<{"
                "kind: str, "
                "name: str, "
                "fields: {str: str}, "
                "ro_fields?: [str], "
                "id_field?: str, "
                "methods: thing<{"
                    "kind: str, "
                    "name: str, "
                    "owner?: str, "
                    "params: [{"
                        "name: str, "
                        "type: str"
                    "}], "
                    "returns: str, "
                    "wse?: bool"
                "}>"
            "}>, "
            "wpo_types?: thing<{"
                "kind: str, "
                "name: str, "
                "fields: {str: str}, "
                "ro_fields?: [str], "
                "id_field?: str, "
                "methods: thing<{"
                    "kind: str, "
                    "name: str, "
                    "owner?: str, "
                    "params: [{"
                        "name: str, "
                        "type: str"
                    "}], "
                    "returns: str, "
                    "wse?: bool"
                "}>"
            "}>, "
            "wpo_names?: list<str>, "
            "enums?: thing<{"
                "kind: str, "
                "name: str, "
                "type: str, "
                "default: str, "
                "members: thing<(int | str | bytes | float | thing | typed)>, "
                "methods: thing<{"
                    "kind: str, "
                    "name: str, "
                    "owner?: str, "
                    "params: [{"
                        "name: str, "
                        "type: str"
                    "}], "
                    "returns: str, "
                    "wse?: bool"
                "}>"
            "}>, "
            "procedures?: thing<{"
                "kind: str, "
                "name: str, "
                "owner?: str, "
                "params: [{"
                    "name: str, "
                    "type: str"
                "}], "
                "returns: str, "
                "wse?: bool"
            "}>, "
            "modules?: thing<{"
                "kind: str, "
                "name: str, "
                "methods: thing<{"
                    "kind: str, "
                    "name: str, "
                    "owner?: str, "
                    "params: [{"
                        "name: str, "
                        "type: str"
                    "}], "
                    "returns: str, "
                    "wse?: bool"
                "}>"
            "}>, "
            "builtins?: {"
                "types: thing<{"
                    "kind: str, "
                    "name: str, "
                    "methods: thing<{"
                        "kind: str, "
                        "name: str, "
                        "owner?: str, "
                        "params: [{"
                            "name: str, "
                            "type: str, "
                            "optional?: bool, "
                            "variadic?: bool"
                        "}], "
                        "returns: str, "
                        "wse?: bool"
                    "}>"
                "}>, "
                "functions: thing<{"
                    "kind: str, "
                    "name: str, "
                    "owner?: str, "
                    "params: [{"
                        "name: str, "
                        "type: str, "
                        "optional?: bool, "
                        "variadic?: bool"
                    "}], "
                    "returns: str, "
                    "wse?: bool"
                "}>, "
                "constants: {str: str}"
            "}"
        "}>",
        .params = fn_interfaces_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_array",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_ascii",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_bool",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_bytes",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_closure",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_datetime",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_email",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_enum",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_err",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_float",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_future",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_module",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_inf",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_int",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_list",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_mpdata",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_nan",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_nil",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_raw",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_regex",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_room",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_set",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_str",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_task",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_tel",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_template",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_thing",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_time_zone",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_timeval",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_tuple",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_url",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "is_utf8",
        .returns = "bool",
        .params = is_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "json_dump",
        .returns = "str",
        .params = fn_json_dump_params,
        .nparams = 2,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "json_load",
        .returns = "(nil | int | bool | float | str | thing | list)",
        .params = fn_json_load_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "list",
        .returns = "list",
        .params = fn_list_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "log",
        .returns = "nil",
        .params = fn_log_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    /*
     * Math functions
     */
    {
        .f_name = "abs",
        .returns = "(int | float)",
        .params = math_number_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "ceil",
        .returns = "int",
        .params = math_number_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "cos",
        .returns = "float",
        .params = math_number_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "exp",
        .returns = "float",
        .params = math_number_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "floor",
        .returns = "int",
        .params = math_number_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "log10",
        .returns = "float",
        .params = math_number_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "log2",
        .returns = "float",
        .params = math_number_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "loge",
        .returns = "float",
        .params = math_number_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "pow",
        .returns = "float",
        .params = fn_math_pow_params,
        .nparams = 2,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "round",
        .returns = "(int | float)",
        .params = fn_math_round_params,
        .nparams = 2,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "sin",
        .returns = "float",
        .params = math_number_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "sqrt",
        .returns = "float",
        .params = math_number_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "tan",
        .returns = "float",
        .params = math_number_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    /*
     * End Math functions
     */
    {
        .f_name = "mod_enum",
        .returns = "nil",
        .params = fn_mod_enum_params,
        .nparams = 4,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "mod_type",
        .returns = "nil",
        .params = fn_mod_type_params,
        .nparams = 5,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "new",
        .returns = "typed",
        .params = fn_new_params,
        .nparams = 2,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "new_type",
        .returns = "str",
        .params = fn_new_type_params,
        .nparams = 2,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "now",
        .returns = "float",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "nse",
        .returns = "any",
        .params = fn_nse_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "pack",
        .returns = "mpdata",
        .params = fn_pack_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "raise",
        .returns = "error",
        .params = fn_raise_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "rand",
        .returns = "float",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "randint",
        .returns = "int",
        .params = fn_randint_params,
        .nparams = 2,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "randstr",
        .returns = "str",
        .params = fn_randstr_params,
        .nparams = 2,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "range",
        .returns = "list<int>",
        .params = fn_range_params,
        .nparams = 3,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "refs",
        .returns = "int",
        .params = fn_refs_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "regex",
        .returns = "regex",
        .params = fn_regex_params,
        .nparams = 2,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "rename_enum",
        .returns = "nil",
        .params = fn_rename_enum_params,
        .nparams = 2,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "rename_type",
        .returns = "nil",
        .params = fn_rename_type_params,
        .nparams = 2,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "room",
        .returns = "room",
        .params = fn_room_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "root",
        .returns = "(thing | typed | nil)",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "set",
        .returns = "set",
        .params = fn_set_params,
        .nparams = 2,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "set_enum",
        .returns = "nil",
        .params = fn_set_enum_params,
        .nparams = 2,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "set_interface",
        .returns = "nil",
        .params = fn_set_interface_params,
        .nparams = 2,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB | TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "session",
        .returns = "any",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB | TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "session_get",
        .returns = "{"
            "expiration: datetime, "
            "data: mpdata, "
            "refresh: (nil | {"
                "threshold: int, "
                "extend_by: int"
            "}), "
            "rooms: list<room>"
        "}",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB | TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "session_pack",
        .returns = "nil",
        .params = fn_session_pack_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB | TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "session_set",
        .returns = "nil",
        .params = fn_session_set_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB | TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "set_on_session",
        .returns = "nil",
        .params = fn_set_on_session_params,
        .nparams = 1,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB | TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "set_type",
        .returns = "nil",
        .params = fn_set_type_params,
        .nparams = 3,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "str",
        .returns = "str",
        .params = fn_str_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "task",
        .returns = "task",
        .params = fn_task_params,
        .nparams = 3,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB | TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "tasks",
        .returns = "list<task>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB | TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "template",
        .returns = "template",
        .params = fn_template_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "thing",
        .returns = "(thing | typed)",
        .params = fn_thing_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "time_zones_info",
        .returns = "list<str>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "timeit",
        .returns = "{time: float, data: any}",
        .params = fn_timeit_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "timeval",
        .returns = "timeval",
        .params = fn_datetime_params,
        .nparams = 7,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "try",
        .returns = "any",
        .params = fn_try_params,
        .nparams = 2,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "type",
        .returns = "str",
        .params = fn_type_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "type_all",
        .returns = "set<typed>",
        .params = fn_type_all_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "type_assert",
        .returns = "nil",
        .params = fn_type_assert_params,
        .nparams = 3,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "type_count",
        .returns = "int",
        .params = fn_type_count_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "type_info",
        .returns = "mpdata<{"
            "auto_index: bool, "
            "created_at: int, "
            "fields: list<tuple<str, str>>, "
            "hide_id: bool, "
            "methods: thing<{"
                "arguments: list<str>, "
                "definition: str, "
                "doc: str, "
                "with_side_effects: bool"
            "}>, "
            "modified_at: int, "
            "name: str, "
            "relations: thing<{"
                "definition: str, "
                "property: str, "
                "type: str"
            "}>, "
            "type_id: int, "
            "wrap_only: bool"
        "}>",
        .params = fn_type_info_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "types_info",
        .returns = "list<mpdata<{"
            "auto_index: bool, "
            "created_at: int, "
            "fields: list<tuple<str, str>>, "
            "hide_id: bool, "
            "methods: thing<{"
                "arguments: list<str>, "
                "definition: str, "
                "doc: str, "
                "with_side_effects: bool"
            "}>, "
            "modified_at: int, "
            "name: str, "
            "relations: thing<{"
                "definition: str, "
                "property: str, "
                "type: str"
            "}>, "
            "type_id: int, "
            "wrap_only: bool"
        "}>>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "uuid",
        .returns = "uuid",
        .params = fn_uuid_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "wse",
        .returns = "any",
        .params = fn_wse_params,
        .nparams = 1,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    /*----------------------------------------------------------------------
     *  Func API
     * --------------------------------------------------------------------- */
    {
        .f_name = "del_func",
        .returns = "nil",
        .params = fn_del_func_params,
        .nparams = 1,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "has_func",
        .returns = "bool",
        .params = fn_has_func_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "mod_func",
        .returns = "nil",
        .params = fn_mod_func_params,
        .nparams = 2,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "new_func",
        .returns = "str",
        .params = fn_new_func_params,
        .nparams = 2,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "func_doc",
        .returns = "str",
        .params = fn_func_doc_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "func_info",
        .returns = "mpdata<{"
            "arguments: list<str>, "
            "created_at: int, "
            "definition: str, "
            "doc: str, "
            "name: str, "
            "with_side_effects: bool"
        "}>",
        .params = fn_func_info_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "funcs_info",
        .returns = "list<mpdata<{"
            "arguments: list<str>, "
            "created_at: int, "
            "definition: str, "
            "doc: str, "
            "name: str, "
            "with_side_effects: bool"
        "}>>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "rename_func",
        .returns = "nil",
        .params = fn_rename_func_params,
        .nparams = 2,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_COLLECTION,
    },
    /*----------------------------------------------------------------------
     *  Procedures API
     * --------------------------------------------------------------------- */
    {
        .f_name = "del_procedure",
        .returns = "nil",
        .params = fn_del_procedure_params,
        .nparams = 1,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB | TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "has_procedure",
        .returns = "bool",
        .params = fn_has_procedure_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB | TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "mod_procedure",
        .returns = "nil",
        .params = fn_mod_procedure_params,
        .nparams = 2,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB | TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "new_procedure",
        .returns = "str",
        .params = fn_new_procedure_params,
        .nparams = 2,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB | TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "procedure_doc",
        .returns = "str",
        .params = fn_procedure_doc_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB | TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "procedure_info",
        .returns = "mpdata<{"
            "arguments: list<str>, "
            "created_at: int, "
            "definition: str, "
            "doc: str, "
            "name: str, "
            "with_side_effects: bool"
        "}>",
        .params = fn_procedure_info_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB | TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "procedures_info",
        .returns = "list<mpdata<{"
            "arguments: list<str>, "
            "created_at: int, "
            "definition: str, "
            "doc: str, "
            "name: str, "
            "with_side_effects: bool"
        "}>>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB | TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "rename_procedure",
        .returns = "nil",
        .params = fn_rename_procedure_params,
        .nparams = 2,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB | TI_BUILTIN_SCOPE_COLLECTION,
    },
    {
        .f_name = "run",
        .returns = "any",
        .params = fn_run_params,
        .nparams = 2,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB | TI_BUILTIN_SCOPE_COLLECTION,
    },
    /*----------------------------------------------------------------------
     *  ThingsDB API
     * --------------------------------------------------------------------- */
    {
        .f_name = "collection_info",
        .returns = "mpdata<{"
            "collection_id: int, "
            "created_at: int, "
            "commit_history: (str | int), "
            "default_deep: int, "
            "name: str, "
            "next_free_id: int, "
            "things: int, "
            "time_zone: str"
        "}>",
        .params = fn_collection_info_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "collections_info",
        .returns = "list<mpdata<{"
            "collection_id: int, "
            "created_at: int, "
            "commit_history: (str | int), "
            "default_deep: int, "
            "name: str, "
            "next_free_id: int, "
            "things: int, "
            "time_zone: str"
        "}>>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "del_collection",
        .returns = "nil",
        .params = fn_del_collection_params,
        .nparams = 1,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "del_expired",
        .returns = "nil",
        .params = no_params,
        .nparams = 0,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "del_history",
        .returns = "int",
        .params = fn_del_history_params,
        .nparams = 1,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "del_module",
        .returns = "nil",
        .params = fn_del_module_params,
        .nparams = 1,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "del_node",
        .returns = "nil",
        .params = fn_del_node_params,
        .nparams = 1,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "del_token",
        .returns = "nil",
        .params = fn_del_token_params,
        .nparams = 1,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "del_user",
        .returns = "nil",
        .params = fn_del_user_params,
        .nparams = 1,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "deploy_module",
        .returns = "nil",
        .params = fn_deploy_module_params,
        .nparams = 2,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "grant",
        .returns = "nil",
        .params = fn_grant_params,
        .nparams = 3,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "has_collection",
        .returns = "bool",
        .params = fn_has_collection_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "has_module",
        .returns = "bool",
        .params = fn_has_module_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "has_node",
        .returns = "bool",
        .params = fn_has_node_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "has_token",
        .returns = "bool",
        .params = fn_has_token_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "has_user",
        .returns = "bool",
        .params = fn_has_user_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "history",
        .returns = "(nil | mpdata<{"
            "id: int, "
            "by: str, "
            "created_on: str, "
            "message: str, "
            "code: str, "
            "err_msg?: str"
        "}> | list<mpdata<{"
            "id: int, "
            "by: str, "
            "created_on: str, "
            "message: str, "
            "code: str, "
            "err_msg?: str"
        "}>>)",
        .params = fn_history_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "module_info",
        .returns = "mpdata<{"
            "conf?: any, "
            "conf_error?: str, "
            "conf_hint?: thing<{"
                "default?: any, "
                "doc?: str, "
                "hidden?: bool, "
                "type?: str"
            "}>, "
            "created_at: int, "
            "defaults?: thing<any>, "
            "doc?: str, "
            "exposes?: thing<{"
                "argmap?: list<str>, "
                "defaults?: thing<any>, "
                "definition?: str, "
                "doc?: str, "
                "with_side_effects?: bool"
            "}>, "
            "file?: str, "
            "github_owner?: str, "
            "github_ref?: str, "
            "github_repo?: str, "
            "github_with_token?: bool, "
            "name: str, "
            "restarts?: int, "
            "schema: int, "
            "scope: (str | nil), "
            "status: str, "
            "tasks?: int, "
            "ticode?: (thing | nil), "
            "version?: str"
        "}>",
        .params = fn_module_info_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "modules_info",
        .returns = "list<mpdata<{"
            "conf?: any, "
            "conf_error?: str, "
            "conf_hint?: thing<{"
                "default?: any, "
                "doc?: str, "
                "hidden?: bool, "
                "type?: str"
            "}>, "
            "created_at: int, "
            "defaults?: thing<any>, "
            "doc?: str, "
            "exposes?: thing<{"
                "argmap?: list<str>, "
                "defaults?: thing<any>, "
                "definition?: str, "
                "doc?: str, "
                "with_side_effects?: bool"
            "}>, "
            "file?: str, "
            "github_owner?: str, "
            "github_ref?: str, "
            "github_repo?: str, "
            "github_with_token?: bool, "
            "name: str, "
            "restarts?: int, "
            "schema: int, "
            "scope: (str | nil), "
            "status: str, "
            "tasks?: int, "
            "ticode?: (thing | nil), "
            "version?: str"
        "}>>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "new_collection",
        .returns = "str",
        .params = fn_new_collection_params,
        .nparams = 1,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "new_module",
        .returns = "str",
        .params = fn_new_module_params,
        .nparams = 2,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "new_node",
        .returns = "int",
        .params = fn_new_node_params,
        .nparams = 3,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "new_token",
        .returns = "str",
        .params = fn_new_token_params,
        .nparams = 3,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "new_user",
        .returns = "str",
        .params = fn_new_user_params,
        .nparams = 1,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "refresh_module",
        .returns = "nil",
        .params = fn_refresh_module_params,
        .nparams = 1,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "rename_collection",
        .returns = "nil",
        .params = fn_rename_collection_params,
        .nparams = 2,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "rename_module",
        .returns = "nil",
        .params = fn_rename_module_params,
        .nparams = 2,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "rename_user",
        .returns = "nil",
        .params = fn_rename_user_params,
        .nparams = 2,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "restore",
        .returns = "nil",
        .params = fn_restore_params,
        .nparams = 2,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "revoke",
        .returns = "nil",
        .params = fn_revoke_params,
        .nparams = 3,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "set_default_deep",
        .returns = "nil",
        .params = fn_set_default_deep_params,
        .nparams = 2,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "set_history",
        .returns = "nil",
        .params = fn_set_history_params,
        .nparams = 2,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "set_module_conf",
        .returns = "nil",
        .params = fn_set_module_conf_params,
        .nparams = 2,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "set_module_scope",
        .returns = "nil",
        .params = fn_set_module_scope_params,
        .nparams = 2,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "set_password",
        .returns = "nil",
        .params = fn_set_password_params,
        .nparams = 2,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "set_time_zone",
        .returns = "nil",
        .params = fn_set_time_zone_params,
        .nparams = 2,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "user_info",
        .returns = "mpdata<{"
            "access: list<{"
                "privileges: str, "
                "scope: str"
            "}>, "
            "created_at: int, "
            "has_password: bool, "
            "name: str, "
            "tokens: list<{"
                "created_on: str, "
                "description?: str, "
                "expiration_time: str, "
                "key: str, "
                "status: ('OK' | 'EXPIRED')"
            "}>, "
            "user_id: int, "
            "whitelists: {"
                "procedures?: list<str>, "
                "rooms?: list<str>"
            "}"
        "}>",
        .params = fn_user_info_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "users_info",
        .returns = "list<mpdata<{"
            "access: list<{"
                "privileges: str, "
                "scope: str"
            "}>, "
            "created_at: int, "
            "has_password: bool, "
            "name: str, "
            "tokens: list<{"
                "created_on: str, "
                "description?: str, "
                "expiration_time: str, "
                "key: str, "
                "status: ('OK' | 'EXPIRED')"
            "}>, "
            "user_id: int, "
            "whitelists: {"
                "procedures?: list<str>, "
                "rooms?: list<str>"
            "}"
        "}>>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "whitelist_add",
        .returns = "nil",
        .params = fn_whitelist_add_params,
        .nparams = 3,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    {
        .f_name = "whitelist_del",
        .returns = "nil",
        .params = fn_whitelist_del_params,
        .nparams = 3,
        .wse = 1,
        .scopes = TI_BUILTIN_SCOPE_THINGSDB,
    },
    /*----------------------------------------------------------------------
     *  Node API
     * --------------------------------------------------------------------- */
    {
        .f_name = "backup_info",
        .returns = "mpdata<{"
            "created_at: int, "
            "file_template: str, "
            "files: list<str>, "
            "id: int, "
            "max_files?: int, "
            "next_run?: str, "
            "repeat?: int, "
            "result_code?: int, "
            "result_message?: str"
        "}>",
        .params = fn_backup_info_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_NODE,
    },
    {
        .f_name = "backups_info",
        .returns = "list<mpdata<{"
            "created_at: int, "
            "file_template: str, "
            "files: list<str>, "
            "id: int, "
            "max_files?: int, "
            "next_run?: str, "
            "repeat?: int, "
            "result_code?: int, "
            "result_message?: str"
        "}>>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_NODE,
    },
    {
        .f_name = "backups_ok",
        .returns = "bool",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_NODE,
    },
    {
        .f_name = "counters",
        .returns = "mpdata<{"
            "average_change_duration: float, "
            "average_query_duration: float, "
            "changes_committed: int, "
            "changes_failed: int, "
            "changes_killed: int, "
            "changes_skipped: int, "
            "changes_unaligned: int, "
            "changes_with_gap: int, "
            "garbage_collected: int, "
            "largest_result_size: int, "
            "longest_change_duration: float, "
            "longest_query_duration: float, "
            "queries_from_cache: int, "
            "queries_success: int, "
            "queries_with_error: int, "
            "quorum_lost: int, "
            "started_at: int, "
            "tasks_success: int, "
            "tasks_with_error: int, "
            "wasted_cache: int, "
            "watcher_failed: int"
        "}>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_NODE,
    },
    {
        .f_name = "del_backup",
        .returns = "nil",
        .params = fn_del_backup_params,
        .nparams = 2,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_NODE,
    },
    {
        .f_name = "has_backup",
        .returns = "bool",
        .params = fn_has_backup_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_NODE,
    },
    {
        .f_name = "new_backup",
        .returns = "int",
        .params = fn_new_backup_params,
        .nparams = 4,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_NODE,
    },
    {
        .f_name = "node_info",
        .returns = "mpdata<{"
            "ano_cache_size: int, "
            "architecture: str, "
            "archive_files: int, "
            "archived_in_memory: int, "
            "cache_expiration_time: int, "
            "cached_names: int, "
            "cached_queries: int, "
            "changes_in_queue: int, "
            "client_port: int, "
            "commit_history: (int | 'disabled'), "
            "connected_clients: int, "
            "db_stored_change_id: int, "
            "global_committed_change_id: int, "
            "global_stored_change_id: int, "
            "http_api_port: (int | 'disabled'), "
            "http_status_port: (int | 'disabled'), "
            "ip_support: str, "
            "libcleri_version: str, "
            "libpcre2_version: str, "
            "libuv_version: str, "
            "libwebsockets_version: str, "
            "local_committed_change_id: int, "
            "local_stored_change_id: int, "
            "log_level: str, "
            "maxlen_query_cache: int, "
            "modules_path: str, "
            "msgpack_version: str, "
            "next_change_id: int, "
            "next_free_id: int, "
            "node_id: int, "
            "node_name: str, "
            "node_port: int, "
            "platform: str, "
            "python_interpreter: str, "
            "result_size_limit: int, "
            "scheduled_backups: int, "
            "status: str, "
            "storage_path: str, "
            "syntax_version: str, "
            "threshold_query_cache: int, "
            "uptime: float, "
            "version: str, "
            "yajl_version: str, "
            "zone: int"
        "}>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_NODE,
    },
    {
        .f_name = "nodes_info",
        .returns = "list<mpdata<{"
            "committed_change_id: int, "
            "node_id: int, "
            "node_name: str, "
            "port: int, "
            "status: str, "
            "stored_change_id: int, "
            "stream: (str | nil), "
            "syntax_version: str, "
            "zone: int"
        "}>>",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_NODE,
    },
    {
        .f_name = "reset_counters",
        .returns = "nil",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_NODE,
    },
    {
        .f_name = "restart_module",
        .returns = "nil",
        .params = fn_restart_module_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_NODE,
    },
    {
        .f_name = "set_log_level",
        .returns = "nil",
        .params = fn_set_log_level_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_NODE,
    },
    {
        .f_name = "shutdown",
        .returns = "nil",
        .params = no_params,
        .nparams = 0,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_NODE,
    },
    /*----------------------------------------------------------------------
     *  Error API
     * --------------------------------------------------------------------- */
    {
        .f_name = "assert_err",
        .returns = "error",
        .params = err_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "auth_err",
        .returns = "error",
        .params = err_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "bad_data_err",
        .returns = "error",
        .params = err_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "forbidden_err",
        .returns = "error",
        .params = err_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "lookup_err",
        .returns = "error",
        .params = err_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "max_quota_err",
        .returns = "error",
        .params = err_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "node_err",
        .returns = "error",
        .params = err_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "num_arguments_err",
        .returns = "error",
        .params = err_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "operation_err",
        .returns = "error",
        .params = err_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "overflow_err",
        .returns = "error",
        .params = err_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "syntax_err",
        .returns = "error",
        .params = err_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "type_err",
        .returns = "error",
        .params = err_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "value_err",
        .returns = "error",
        .params = err_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "cancelled_err",
        .returns = "error",
        .params = err_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
    },
    {
        .f_name = "zero_div_err",
        .returns = "error",
        .params = err_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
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

static inline int builtins__pack_function(const fn_t *fn, msgpack_packer *pk)
{
    return -(
        msgpack_pack_map(pk, 4 + fn->wse) ||
        mp_pack_str(pk, "kind") || mp_pack_str(pk, "builtin_function") ||
        mp_pack_str(pk, "name") || mp_pack_str(pk, fn->f_name) ||
        builtins__pack_params(fn->params, fn->nparams, pk) ||
        mp_pack_str(pk, "returns") || mp_pack_str(pk, fn->returns) ||
        (fn->wse && (
            mp_pack_str(pk, "wse") || msgpack_pack_true(pk)
        ))
    );
}

ti_raw_t *ti_builtin_functions_get(uint8_t scope_flag, const char *s, size_t n)
{
    ti_raw_t *raw;
    msgpack_sbuffer buffer;
    msgpack_packer pk;

    unsigned int key = builtins__f_hash(s, n);
    const fn_t *fn = key <= F_MAX_HASH_VALUE
            ? builtins__f_map[key]
            : NULL;
    if (!fn ||
        strlen(fn->f_name) != n ||
        memcmp(fn->f_name, s, n) ||
        !(fn->scopes & scope_flag))
        return NULL;

    mp_sbuffer_alloc_init(&buffer, sizeof(ti_raw_t), sizeof(ti_raw_t));
    msgpack_packer_init(&pk, &buffer, msgpack_sbuffer_write);

    if (builtins__pack_function(fn, &pk))
    {
        msgpack_sbuffer_destroy(&buffer);
        return NULL;  /* handle alloc error as not found */
    }

    raw = (ti_raw_t *)buffer.data;
    ti_raw_init(raw, TI_VAL_MPDATA, buffer.size);
    return raw;
}

int ti_builtin_functions_pack(uint8_t scope_flag, msgpack_packer *pk)
{
    size_t nfns = sizeof(builtin_fns) / sizeof(builtin_fns[0]);
    size_t count = 0;

    for (size_t i = 0; i < nfns; i++)
        if (builtin_fns[i].scopes & scope_flag)
            count++;

    if (msgpack_pack_map(pk, count))
        return -1;

    for (size_t i = 0; i < nfns; i++)
    {
        const fn_t *fn = &builtin_fns[i];
        if (!(fn->scopes & scope_flag))
            continue;

        if (mp_pack_str(pk, fn->f_name) || builtins__pack_function(fn, pk))
            return -1;
    }
    return 0;
}

void ti_builtin_functions_init(void)
{
    for (size_t i = 0, n = F_TOTAL_KEYWORDS; i < n; ++i)
    {
        const fn_t *fn = &builtin_fns[i];
        uint32_t key = builtins__f_hash(fn->f_name, strlen(fn->f_name));
        assert(builtins__f_map[key] == NULL);
        assert(key <= F_MAX_HASH_VALUE);
        builtins__f_map[key] = fn;
    }
}