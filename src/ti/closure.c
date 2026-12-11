/*
 * ti/closure.h
 */
#include <assert.h>
#include <ctype.h>
#include <langdef/langdef.h>
#include <langdef/hasprop.h>
#include <ti/closure.h>
#include <ti/closure.inline.h>
#include <ti/do.h>
#include <ti/fmt.h>
#include <ti/names.h>
#include <ti/ncache.h>
#include <ti/nil.h>
#include <ti/parseres.h>
#include <ti/query.inline.h>
#include <ti/raw.inline.h>
#include <ti/regex.h>
#include <ti/val.inline.h>
#include <ti/vfloat.h>
#include <ti/vint.h>
#include <util/logger.h>
#include <util/strx.h>
#include <cleri/node.h>

#define CLOSURE__QBOUND (TI_CLOSURE_FLAG_BTSCOPE|TI_CLOSURE_FLAG_BCSCOPE)

static inline _Bool closure__is_unbound(ti_closure_t *closure)
{
    return (~closure->flags & CLOSURE__QBOUND) == CLOSURE__QBOUND;
}

static cleri_node_t *closure__node_from_strn(
        ti_qbind_t *syntax,
        const char *str,
        size_t n,
        ex_t *e)
{
    assert(e->nr == 0);
    ti_ncache_t *ncache;
    cleri_parse_t *res;
    cleri_node_t *node, *statement;
    char *query = strndup(str, n);
    if (!query)
    {
        ex_set_mem(e);
        return NULL;
    }

    res = cleri_parse2(ti.langdef, query, TI_CLERI_PARSE_FLAGS);
    if (!res)
    {
        ex_set_mem(e);
        goto fail0;
    }

    if (!res->is_valid)
    {
        /* TODO (COMPAT): For compatibility with < v1.5
         *                This can happen since earlier version were less
         *                strict in handling semicolons. When one is missing,
         *                we can parse using a syntax which in term of object
         *                if completely compatible, but is less strict in terms
         *                of handling missing semicolons.
         */
        cleri_parse_free(res);
        res = cleri_parse2(ti.compat2, query, TI_CLERI_PARSE_FLAGS);
        if (!res)
        {
            ex_set_mem(e);
            goto fail0;
        }
        if (res->is_valid)
        {
            log_warning("compare (!=) direct after function call: %s", query);
        }
        else
        {
            cleri_parse_free(res);
            res = cleri_parse2(ti.compat1, query, TI_CLERI_PARSE_FLAGS);
            if (!res)
            {
                ex_set_mem(e);
                goto fail0;
            }

            if (!res->is_valid)
            {
                /* TODO: improve error message? */
                (void) ti_parseres_syntax_err_closure(res, e);
                goto fail1;
            }
            log_warning("closure with missing semicolons: %s", query);
        }
    }

    node = res->tree->children;             /* Sequence (START) */

    /* we should have exactly one statement */
    if (!node->children || (node->children->next && node->children->next->next))
    {
        ex_set(e, EX_BAD_DATA, "closure is expecting exactly one statement");
        goto fail1;
    }

    node = node                             /* List of statements */
            ->children                      /* Sequence - statement */
            ->children;                     /* closure */

    if (node->cl_obj->gid != CLERI_GID_CLOSURE)
    {
        ex_set(e, EX_LOOKUP_ERROR, "node is not a closure");
        goto fail1;
    }

    /*  closure = Sequence('|', List(name, opt=True), '|', statement)  */
    statement = node->children->next->next->next;
    ti_qbind_probe(syntax, statement);

    ncache = ti_ncache_create(query, syntax->immutable_n);
    if (!ncache)
    {
        ex_set_mem(e);
        goto fail1;
    }
    query = NULL;  /* ownership is moved to ncache */
    node->data = ncache;
    if (ti_ncache_gen_node_data(syntax, ncache->immutable_cache, statement, e))
        goto fail2;

    /* make sure the node gets an extra reference so it will be kept */
    ++node->ref;

    cleri_parse_free(res);
    return node;

fail2:
    ti_ncache_destroy(ncache);
fail1:
    cleri_parse_free(res);
fail0:
    free(query);
    return NULL;
}

static void closure__node_to_buf(cleri_node_t *nd, char *buf, size_t *n)
{
    switch (nd->cl_obj->tp)
    {
    case CLERI_TP_KEYWORD:
        switch (nd->cl_obj->gid)
        {
        case CLERI_GID_K_ELSE:
        case CLERI_GID_K_IN:
            /* the `else` keyword always has "something" before, so if this is
             * white space, we should also add white space to identify the
             * start of `else ...`.
             * the `in` keyword always has white space before, but this rule
             * will also work so don't make an exception for `in`.
             */
            if (isspace(nd->str[-1]))
                buf[(*n)++] = ' ';
            /* fall through */
        case CLERI_GID_K_RETURN:
            /* both return and else have "something" after, so if this is
             * white space, we should also add white space.
             */
            if (isspace(nd->str[nd->len]))
            {
                memcpy(buf + (*n), nd->str, nd->len);
                (*n) += nd->len;
                buf[(*n)++] = ' ';
                return;
            }
        }
        /* fall through */
    case CLERI_TP_REGEX:
        if (nd->cl_obj->gid == CLERI_GID_X_FUNCTION_CLOSE &&
            nd->len == 1 &&
            isspace(nd->str[nd->len]))
        {
            buf[(*n)++] = ')';
            buf[(*n)++] = ' ';
            return;
        }
        /* fall through */
    case CLERI_TP_TOKEN:
    case CLERI_TP_TOKENS:
        memcpy(buf + (*n), nd->str, nd->len);
        (*n) += nd->len;
        return;
    case CLERI_TP_SEQUENCE:
    case CLERI_TP_OPTIONAL:
    case CLERI_TP_CHOICE:
    case CLERI_TP_LIST:
    case CLERI_TP_REPEAT:
    case CLERI_TP_PRIO:
    case CLERI_TP_RULE:
    case CLERI_TP_THIS:
    case CLERI_TP_REF:
    case CLERI_TP_END_OF_STATEMENT:
        break;
    }

    for (cleri_node_t *child = nd->children; child; child = child->next)
        closure__node_to_buf(child, buf, n);
}

static vec_t *closure__create_vars(ti_closure_t *closure)
{
    vec_t *vars;
    size_t n;
    cleri_node_t *child, *first;

    first = closure->node               /* sequence */
            ->children->next            /* list */
            ->children;                 /* first child */

    for(n = 0, child = first;
        child && ++n;
        child = child->next? child->next->next : NULL);

    vars = vec_new(n);
    if (!vars)
        return NULL;

    for (child = first; child; child = child->next->next)
    {
        ti_val_t *val = (ti_val_t *)ti_nil_get();
        ti_name_t *name = ti_names_get(child->str, child->len);
        ti_prop_t *prop;
        if (!name)
            goto failed;

        prop = ti_prop_create(name, val);
        if (!prop)
        {
            ti_name_unsafe_drop(name);
            ti_val_unsafe_drop(val);
            goto failed;
        }

        VEC_push(vars, prop);
        if (!child->next)
            break;
    }

    return vars;

failed:
    vec_destroy(vars, (vec_destroy_cb) ti_prop_destroy);
    return NULL;
}

/*
 * Return a closure which is bound to the query. The node for this closure can
 * only be used for as long as the 'query' exists in memory. If the closure
 * will be stored for later usage, a call to `ti_closure_unbound` must be
 * made.
 */
ti_closure_t *ti_closure_from_node(cleri_node_t *node, uint8_t flags)
{
    ti_closure_t *closure = malloc(sizeof(ti_closure_t));
    if (!closure)
        return NULL;

    closure->ref = 1;
    closure->tp = TI_VAL_CLOSURE;
    closure->flags = flags;
    closure->depth = 0;
    closure->future_count = 0;
    closure->node = node;
    closure->stacked = NULL;
    closure->vars = closure__create_vars(closure);
    if (!closure->vars)
    {
        ti_closure_destroy(closure);
        return NULL;
    }
    return closure;
}

ti_closure_t *ti_closure_from_strn(
        ti_qbind_t *syntax,
        const char *str,
        size_t n,
        ex_t *e)
{
    ti_closure_t *closure = malloc(sizeof(ti_closure_t));
    if (!closure)
        return NULL;

    closure->ref = 1;
    closure->tp = TI_VAL_CLOSURE;
    closure->depth = 0;
    closure->future_count = 0;
    closure->node = closure__node_from_strn(syntax, str, n, e);
    closure->flags = syntax->flags & TI_QBIND_FLAG_WSE
            ? TI_CLOSURE_FLAG_WSE
            : 0;
    closure->stacked = NULL;
    closure->vars = closure->node ? closure__create_vars(closure) : NULL;

    if (!closure->node || !closure->vars)
    {
        ti_closure_destroy(closure);
        return NULL;
    }

    return closure;
}

void ti_closure_destroy(ti_closure_t *closure)
{
    if (!closure)
        return;

    if (closure__is_unbound(closure) && closure->node)
    {
        ti_ncache_destroy((ti_ncache_t *)closure->node->data);
        cleri__node_free(closure->node);
    }

    vec_destroy(closure->vars, (vec_destroy_cb) ti_prop_destroy);
    free(closure->stacked);
    free(closure);
}

int ti_closure_unbound(ti_closure_t *closure, ex_t *e)
{
    cleri_node_t *node;

    if (closure__is_unbound(closure))
        return 0;

    ti_qbind_t syntax = {
            .immutable_n = 0,
            .flags = closure->flags & TI_CLOSURE_FLAG_BTSCOPE
                ? TI_QBIND_FLAG_THINGSDB
                : TI_QBIND_FLAG_COLLECTION,
    };

    node = closure__node_from_strn(
            &syntax,
            closure->node->str,
            closure->node->len, e);
    if (!node)
        return e->nr;

    closure->flags = syntax.flags & TI_QBIND_FLAG_WSE
            ? TI_CLOSURE_FLAG_WSE
            : 0;
    closure->node = node;

    return e->nr;
}

static char *closure__char(ti_closure_t *closure, size_t *n)
{
    char *buf;
    buf = malloc(closure->node->len);
    if (!buf)
        return NULL;

    closure__node_to_buf(closure->node, buf, n);
    return buf;
}

int ti_closure_to_client_pk(ti_closure_t *closure, msgpack_packer *pk)
{
    if (closure__is_unbound(closure))
    {
        int rc;
        char *buf;
        size_t n = 0;
        buf = closure__char(closure, &n);
        if (!buf)
            return -1;

        rc = mp_pack_strn(pk, buf, n);

        free(buf);
        return rc;
    }

    return mp_pack_strn(pk, closure->node->str, closure->node->len);
}

int ti_closure_to_store_pk(ti_closure_t *closure, msgpack_packer *pk)
{
    if (closure__is_unbound(closure))
    {
        int rc;
        char *buf;
        size_t n = 0;
        buf = closure__char(closure, &n);
        if (!buf)
            return -1;

        rc = mp_pack_ext(pk, MPACK_EXT_CLOSURE, buf, n);

        free(buf);
        return rc;
    }

    return mp_pack_ext(
            pk,
            MPACK_EXT_CLOSURE,
            closure->node->str,
            closure->node->len);
}

int ti_closure_inc(ti_closure_t *closure, ti_query_t *query, ex_t *e)
{
    uint32_t n = closure->vars->n;

    switch (closure->depth)
    {
    case TI_CLOSURE_MAX_RECURSION_DEPTH:
        ex_set(e, EX_OPERATION,
                "maximum recursion depth exceeded"DOC_TYPE_CLOSURE);
        return -1;
    case 0:
        if (n && vec_extend(&query->vars, closure->vars->data, n))
            goto err_alloc;
        break;
    default:
        if (n)
        {
            uint32_t pos = closure->stack_pos[closure->depth-1];
            uint32_t to = query->vars->n - n;

            if (vec_make(&closure->stacked, n))
                goto err_alloc;

            for (vec_each(closure->vars, ti_prop_t, p))
            {
                VEC_push(closure->stacked, p->val);
                ti_incref(p->val);
            }
            vec_move(query->vars, pos, n, to);
        }
    }

    closure->stack_pos[closure->depth++] = query->vars->n - n;
    return 0;

err_alloc:
    ex_set_mem(e);
    return -1;
}

/* Unlock use, resets all variable to `nil` */
void ti_closure_dec(ti_closure_t *closure, ti_query_t *query)
{
    uint32_t n = closure->vars->n;

    if (--closure->depth)
    {
        uint32_t pos = closure->stack_pos[closure->depth];
        uint32_t to = closure->stack_pos[closure->depth-1];

        /* All extra props should be removed, note that this also is true
         * for the case where closure depth has reached zero
         */
        assert(query->vars->n == pos+n);

        /* restore property values */
        for (vec_each_rev(closure->vars, ti_prop_t, p))
        {
            ti_val_unsafe_gc_drop(p->val);
            p->val = VEC_pop(closure->stacked);
        }

        /* move the property values to the correct place on the stack */
        vec_move(query->vars, pos, n, to);
    }
    else
    {
        /* restore `old` size so closure keeps ownership of it's own props */
        query->vars->n -= n;

        /* reset props */
        for (vec_each(closure->vars, ti_prop_t, p))
        {
            ti_val_unsafe_gc_drop(p->val);
            p->val = (ti_val_t *)ti_nil_get();
        }
    }
}

void ti_closure_vars_val(ti_closure_t *closure, ti_val_t *val)
{
    ti_prop_t *prop;
    switch(closure->vars->n)
    {
    default:
    case 1:
        prop = VEC_get(closure->vars, 0);
        ti_incref(val);
        ti_val_unsafe_drop(prop->val);
        prop->val = val;
        /* fall through */
    case 0:
        break;
    }
}

void ti_closure_vars_nameval(
        ti_closure_t *closure,
        ti_val_t *name,
        ti_val_t *val)
{
    ti_prop_t *prop;
    switch(closure->vars->n)
    {
    default:
    case 2:
        prop = VEC_get(closure->vars, 1);
        ti_incref(val);
        ti_val_unsafe_drop(prop->val);
        prop->val = val;
        /* fall through */
    case 1:
        prop = VEC_get(closure->vars, 0);
        ti_incref(name);
        ti_val_unsafe_drop(prop->val);
        prop->val = name;
        /* fall through */
    case 0:
        break;
    }
}

int ti_closure_vars_val_idx(ti_closure_t *closure, ti_val_t *v, int64_t i)
{
    ti_prop_t *prop;
    switch(closure->vars->n)
    {
    default:
    case 2:
        prop = VEC_get(closure->vars, 1);
        ti_val_unsafe_drop(prop->val);
        prop->val = (ti_val_t *)ti_vint_create(i);
        if (!prop->val)
            return -1;
        /* fall through */
    case 1:
        prop = VEC_get(closure->vars, 0);
        ti_incref(v);
        ti_val_unsafe_drop(prop->val);
        prop->val = v;
        /* fall through */
    case 0:
        break;
    }
    return 0;
}

int ti_closure_vars_replace_str(
        ti_closure_t *closure,
        size_t pos,
        size_t n,
        ti_raw_t *vstr)
{
    ti_prop_t *prop;
    switch(closure->vars->n)
    {
    default:
    case 3:
        prop = VEC_get(closure->vars, 2);
        ti_val_unsafe_drop(prop->val);
        prop->val = (ti_val_t *)vstr;
        ti_incref(vstr);
        /* fall through */
    case 2:
        prop = VEC_get(closure->vars, 1);
        ti_val_unsafe_drop(prop->val);
        prop->val = (ti_val_t *)ti_vint_create(pos + n);
        if (!prop->val)
            return -1;
        /* fall through */
    case 1:
        prop = VEC_get(closure->vars, 0);
        ti_val_unsafe_drop(prop->val);
        prop->val = (ti_val_t *)ti_vint_create(pos);
        if (!prop->val)
            return -1;
        /* fall through */
    case 0:
        break;
    }
    return 0;
}

int ti_closure_vars_replace_regex(
        ti_closure_t *closure,
        ti_raw_t *vstr,
        PCRE2_SIZE * ovector,
        uint32_t sz)
{
    ti_prop_t *prop;
    uint32_t m = closure->vars->n;
    uint32_t i = 1, j = 0;

    /*
     * First, add the capture groups
     */
    for (; i < sz && j < m; ++i, ++j)
    {
        PCRE2_SPTR pt = vstr->data + ovector[2*i];
        PCRE2_SIZE n =  ovector[2*i+1] - ovector[2*i];

        prop = VEC_get(closure->vars, j);
        ti_val_unsafe_drop(prop->val);
        prop->val = (ti_val_t *)ti_str_create((const char *)pt, n);
        if (!prop->val)
            return -1;
    }
    m -= j;

    switch(m)
    {
    default:
    case 4:
        prop = VEC_get(closure->vars, j+3);
        ti_val_unsafe_drop(prop->val);
        prop->val = (ti_val_t *)vstr;
        ti_incref(vstr);
        /* fall through */
    case 3:
        prop = VEC_get(closure->vars, j+2);
        ti_val_unsafe_drop(prop->val);
        prop->val = (ti_val_t *)ti_vint_create(ovector[1]);
        if (!prop->val)
            return -1;
        /* fall through */
    case 2:
        prop = VEC_get(closure->vars, j+1);
        ti_val_unsafe_drop(prop->val);
        prop->val = (ti_val_t *)ti_vint_create(ovector[0]);
        if (!prop->val)
            return -1;
        /* fall through */
    case 1:
        /*
         * After the capture groups, the complete match will be added
         */
        {
            PCRE2_SPTR pt = vstr->data + ovector[0];
            PCRE2_SIZE n =  ovector[1] - ovector[0];

            prop = VEC_get(closure->vars, j);
            ti_val_unsafe_drop(prop->val);
            prop->val = (ti_val_t *)ti_str_create((const char *)pt, n);
            if (!prop->val)
                return -1;
        }
        /* fall through */
    case 0:
        break;
    }
    return 0;
}


int ti_closure_vars_vset(ti_closure_t *closure, ti_thing_t *t)
{
    ti_prop_t *prop;
    switch(closure->vars->n)
    {
    default:
    case 2:
        prop = VEC_get(closure->vars, 1);
        ti_val_unsafe_drop(prop->val);
        prop->val = ti_thing_get_id(t);
        if (!prop->val)
            return -1;
        /* fall through */
    case 1:
        prop = VEC_get(closure->vars, 0);
        ti_incref(t);
        ti_val_unsafe_drop(prop->val);
        prop->val = (ti_val_t *)t;
        /* fall through */
    case 0:
        break;
    }
    return 0;
}

void ti_closure_vars_dict(ti_closure_t *closure, ti_val_t *k, ti_val_t *v)
{
    ti_prop_t *prop;
    switch(closure->vars->n)
    {
    default:
    case 2:
        prop = VEC_get(closure->vars, 1);
        ti_incref(v);
        ti_val_unsafe_drop(prop->val);
        prop->val = v;
        /* fall through */
    case 1:
        prop = VEC_get(closure->vars, 0);
        ti_incref(k);
        ti_val_unsafe_drop(prop->val);
        prop->val = k;
        /* fall through */
    case 0:
        break;
    }
}

int ti_closure_call(
        ti_closure_t *closure,
        ti_query_t *query,
        vec_t *args,  /* NULL is allowed */
        ex_t *e)
{
    assert(closure);
    assert(closure->vars);
    assert(closure->vars->n == 0 || !args || args->n >= closure->vars->n);

    size_t idx = 0;

    if (ti_closure_try_wse(closure, query, e) ||
        ti_closure_inc(closure, query, e))
        return e->nr;

    for (vec_each(closure->vars, ti_prop_t, prop), ++idx)
    {
        ti_val_unsafe_drop(prop->val);
        prop->val = args ? VEC_get(args, idx) : ti_nil_weak_get();
        ti_incref(prop->val);
    }

    (void) ti_closure_do_statement(closure, query, e);
    ti_closure_dec(closure, query);

    return e->nr;
}

/*
 * In case of a procedure, we want to keep the context alive so we do not call
 * the normal function ti_closure_dec() but duplicate the final props to
 * the query vars.
 */
void ti_closure_call_keep_scope(
        ti_closure_t *closure,
        ti_query_t *query,
        vec_t *args,  /* NULL is allowed */
        ex_t *e)
{
    assert(closure);
    assert(closure->vars);
    assert(closure->vars->n == 0 || !args || args->n >= closure->vars->n);

    size_t idx = 0;

    if (ti_closure_try_wse(closure, query, e) ||
        ti_closure_inc(closure, query, e))
        return;

    for (vec_each(closure->vars, ti_prop_t, prop), ++idx)
    {
        ti_val_unsafe_drop(prop->val);
        prop->val = args ? VEC_get(args, idx) : ti_nil_weak_get();
        ti_incref(prop->val);
    }

    (void) ti_closure_do_statement(closure, query, e);

    /* this is only reached outside, so we must reach depth 0 here */
    assert (closure->depth == 1);

    --closure->depth;

    query->vars->n -= closure->vars->n;

    for (vec_each(closure->vars, ti_prop_t, p))
    {
        ti_prop_t *dup = ti_prop_dup(p);
        if (!dup)
            /* may overwrite e with memory error */
            ex_set_mem(e);
        else
            VEC_push(query->vars, dup);

        ti_val_unsafe_gc_drop(p->val);
        p->val = (ti_val_t *)ti_nil_get();
    }
}

/*
 * When success, a call must be made to ti_closure_dec(closure, query);
 * This is because this function is used by wrap(..) which might be called
 * recursive *after* the closure is called;
 *
 * bug #332
 */
int ti_closure_call_one_arg(
        ti_closure_t *closure,
        ti_query_t *query,
        ti_val_t *arg,
        ex_t *e)
{
    assert(closure);
    assert(closure->vars);

    if (ti_closure_try_wse(closure, query, e) ||
        ti_closure_inc(closure, query, e))
        return e->nr;

    if (closure->vars->n)
    {
        ti_prop_t *prop = VEC_first(closure->vars);
        ti_val_unsafe_drop(prop->val);
        prop->val = arg;
        ti_incref(arg);
    }

    if (ti_closure_do_statement(closure, query, e))
        ti_closure_dec(closure, query);

    return e->nr;
}

ti_raw_t *ti_closure_doc(ti_closure_t *closure)
{
    ti_raw_t *doc = NULL;
    cleri_node_t *node = ti_closure_statement(closure)->children;

    if (node->cl_obj->gid != CLERI_GID_BLOCK)
        goto done;

    node = node->children->next         /* node=block */
            ->children                  /* node=list mi=1 */
            ->children                  /* node=statement */
            ->children                  /* node=expression */
            ->next;                     /* node=the choice */

    if (node->cl_obj->gid != CLERI_GID_T_STRING)
        goto done;

    doc = node->data;
    if (doc)
        /* from query cache; we can not set a new cache as we need some place
         * to register the cached string */
        ti_incref(doc);
    else
        /* create and return a new string */
        doc = ti_str_from_ti_string(node->str, node->len);

done:
    return doc ? doc : (ti_raw_t *)ti_val_empty_str();
}

ti_raw_t *ti_closure_def(ti_closure_t *closure)
{
    ti_raw_t *def;
    ti_fmt_t fmt;
    ti_fmt_init(&fmt, TI_FMT_TAB);

    if (ti_fmt_nd(&fmt, closure->node))
        return NULL;

    def = ti_str_create(fmt.buf.data, fmt.buf.len);
    ti_fmt_clear(&fmt);
    return def;
}

_Bool ti_closure_arg_used(ti_closure_t *closure, size_t n)
{
    cleri_node_t *nd = closure->node               /* sequence */
                        ->children->next            /* list */
                        ->children;                 /* first child */

    if (n >= closure->vars->n)
        return false;

    for (; n; n--)
        nd = nd->next->next;

    return langdef_hasprop(ti_closure_statement(closure), nd->str, nd->len);
}