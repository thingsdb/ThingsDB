#include <msgpack.h>
#include <stddef.h>
#include <stdint.h>
#include <ti/scope.h>
#include <ti/builtins.h>
#include <util/mpack.h>
#include <util/logger.h>

#define TI_BUILTIN_SCOPE_THINGSDB   (1u << 0)
#define TI_BUILTIN_SCOPE_NODE       (1u << 1)
#define TI_BUILTIN_SCOPE_COLLECTION (1u << 2)
#define TI_BUILTIN_SCOPE_ALL        (TI_BUILTIN_SCOPE_THINGSDB | \
                                     TI_BUILTIN_SCOPE_NODE | \
                                     TI_BUILTIN_SCOPE_COLLECTION)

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

typedef struct
{
    const char *f_name;
    const char *returns;
    const param_t *params;
    size_t nparams;
    _Bool wse;
    uint8_t scopes;
} fn_t;

/*
 * Hash for Built-in Functions
 *
 *  pcre2grep -o1 '\.f_name\s\=\s\"(\w+)' builtins.c | gperf -E -k '*,1,$' -m 800 --constants-prefix F_
 */
enum
{
    F_TOTAL_KEYWORDS = 2,
    F_MIN_WORD_LENGTH = 3,
    F_MAX_WORD_LENGTH = 4,
    F_MIN_HASH_VALUE = 3,
    F_MAX_HASH_VALUE = 4
};

static const fn_t *builtins__f_map[F_MAX_HASH_VALUE+1];

static inline unsigned int builtins__f_hash(
        register const char *s,
        register size_t n)
{
    static unsigned short asso_values[] =
    {
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 0, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 0, 5,
        5, 0, 5, 5, 0, 0, 0, 5, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
        5, 5, 5, 5, 5, 5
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

/*
 * Hash for Built-in Types
 *
 *  pcre2grep -o1 '\.t_name\s\=\s\"(\w+)' builtins.c | gperf -E -k '*,1,$' -m 800 --constants-prefix T_
 */
enum
{
    T_TOTAL_KEYWORDS = 3,
    T_MIN_WORD_LENGTH = 3,
    T_MAX_WORD_LENGTH = 4,
    T_MIN_HASH_VALUE = 3,
    T_MAX_HASH_VALUE = 5
};

static const type_t *builtins__t_map[T_MAX_HASH_VALUE+1];

static inline unsigned int builtins__t_hash(
        register const char *s,
        register size_t n)
{
    static unsigned short asso_values[] =
    {
        6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
        6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
        6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
        6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
        6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
        6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
        6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
        6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
        6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
        6, 6, 6, 6, 6, 6, 6, 6, 1, 6,
        6, 6, 6, 6, 6, 0, 6, 6, 0, 6,
        0, 0, 6, 6, 6, 0, 0, 6, 6, 6,
        6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
        6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
        6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
        6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
        6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
        6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
        6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
        6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
        6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
        6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
        6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
        6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
        6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
        6, 6, 6, 6, 6, 6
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
 * Bool methods
 * ------------------------------------------------------------------------- */
static const method_t bool_methods[] = { };

/* -------------------------------------------------------------------------
 * Int methods
 * ------------------------------------------------------------------------- */
static const method_t int_methods[] = { };

/* -------------------------------------------------------------------------
 * List methods
 * ------------------------------------------------------------------------- */
static const param_t list_map_id_params[] = { };
static const param_t list_push_params[] = {
    { "item", "any", .optional=0, .variadic=1 },
};
static const method_t list_methods[] = {
    {
        .name = "map_id",
        .returns = "list<int>",
        .params = list_map_id_params,
        .nparams = 0,
        .wse = 0,
    },
    {
        .name = "push",
        .returns = "int",
        .params = list_push_params,
        .nparams = 1,
        .wse = 1,
    },
};

/* -------------------------------------------------------------------------
 * Str methods
 * ------------------------------------------------------------------------- */

static const param_t str_upper_params[] = { };

static const method_t str_methods[] = {
    {
        .name = "upper",
        .returns = "str",
        .params = str_upper_params,
        .nparams = 0,
        .wse = 0,
    },
};


/* -------------------------------------------------------------------------
 * Built-in types
 * ------------------------------------------------------------------------- */
static const type_t builtin_types[] = {
    {
        .t_name = "bool",
        .methods = bool_methods,
        .nmethods = sizeof(bool_methods) / sizeof(bool_methods[0]),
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
        .t_name = "str",
        .methods = str_methods,
        .nmethods = sizeof(str_methods) / sizeof(str_methods[0]),
    },
};

/* -------------------------------------------------------------------------
 * Built-in functions
 * ------------------------------------------------------------------------- */
static const param_t fn_bool_params[] = {
    { "value", "any", .optional=1, .variadic=0 },
};
static const param_t fn_has_var_params[] = {
    { "var", "str", .optional=0, .variadic=0 },
};
static const param_t fn_str_params[] = {
    { "value", "any", .optional=1, .variadic=0 },
};

static const fn_t builtin_fns[] = {
    {
        .f_name = "bool",
        .returns = "bool",
        .params = fn_bool_params,
        .nparams = 1,
        .wse = 0,
        .scopes = TI_BUILTIN_SCOPE_ALL,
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
        .f_name = "str",
        .returns = "str",
        .params = fn_str_params,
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
        msgpack_pack_map(pk, 5) ||
        mp_pack_str(pk, "kind") || mp_pack_str(pk, "builtin_function") ||
        mp_pack_str(pk, "name") || mp_pack_str(pk, fn->f_name) ||
        builtins__pack_params(fn->params, fn->nparams, pk) ||
        mp_pack_str(pk, "returns") || mp_pack_str(pk, fn->returns) ||
        mp_pack_str(pk, "wse") || mp_pack_bool(pk, fn->wse)
    );
}

static inline int builtins__pack_method(
        const method_t *m,
        const type_t *t,
        msgpack_packer *pk)
{
    return -(
        msgpack_pack_map(pk, 6) ||
        mp_pack_str(pk, "kind") || mp_pack_str(pk, "method") ||
        mp_pack_str(pk, "name") || mp_pack_str(pk, m->name) ||
        mp_pack_str(pk, "owner") || mp_pack_str(pk, t->t_name) ||
        builtins__pack_params(m->params, m->nparams, pk) ||
        mp_pack_str(pk, "returns") || mp_pack_str(pk, m->returns) ||
        mp_pack_str(pk, "wse") || mp_pack_bool(pk, m->wse)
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

int ti_builtins_pack_types(msgpack_packer *pk)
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

int ti_builtins_pack_functions(uint8_t scope_flag, msgpack_packer *pk)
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

void ti_builtins_init(void)
{
    for (size_t i = 0, n = F_TOTAL_KEYWORDS; i < n; ++i)
    {
        const fn_t *fn = &builtin_fns[i];
        uint32_t key = builtins__f_hash(fn->f_name, strlen(fn->f_name));
        assert(builtins__f_map[key] == NULL);
        assert(key <= F_MAX_HASH_VALUE);
        builtins__f_map[key] = fn;
    }
    for (size_t i = 0, n = T_TOTAL_KEYWORDS; i < n; ++i)
    {
        const type_t *t = &builtin_types[i];
        uint32_t key = builtins__t_hash(t->t_name, strlen(t->t_name));
        assert(builtins__t_map[key] == NULL);
        assert(key <= T_MAX_HASH_VALUE);
        builtins__t_map[key] = t;
    }
}