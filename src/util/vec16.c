/*
 * util/vec16.c
 */
#include <assert.h>
#include <string.h>
#include <util/vec16.h>

/*
 * Returns a new vector with a given size.
 */
vec16_t *vec16_new(uint32_t sz)
{
    vec16_t *vec = malloc(sizeof(vec16_t) + sz * sizeof(vec16_item_t));
    if (!vec)
        return NULL;
    vec->sz = sz;
    vec->n = 0;
    return vec;
}

/*
 * Destroy a vector with optional callback. If callback is NULL then it is
 * just as safe to simply call free() instead of this function.
 */
void vec16_destroy(vec16_t *vec, vec16_destroy_cb cb)
{
    if (vec && cb)
        for (vec16_each(vec, vec16_item_t, item))
            (*cb)(item->a, item->b);
    free(vec);
}

vec16_item_t vec16_swap_remove(vec16_t *vec, uint32_t i)
{
    assert(i < vec->n);
    vec16_item_t data = vec->data[i];
    vec->data[i] = vec->data[--vec->n];
    return data;
}

/*
 * Returns 0 when successful.
 */
int vec16_push(vec16_t **vaddr, void *a, void *b)
{
    vec16_t *vec = *vaddr;
    if (vec->n == vec->sz)
    {
        uint32_t prev = vec->sz;

        if (prev)
            vec->sz <<= 1;
        else
            vec->sz = 1;  /* the first item */

        vec16_t *tmp = realloc(
                vec,
                sizeof(vec16_t) + (size_t) vec->sz * sizeof(vec16_item_t));

        if (!tmp)
        {
            /* restore original size */
            vec->sz = prev;
            return -1;
        }

        *vaddr = vec = tmp;
    }
    VEC16_push(vec, a, b);
    return 0;
}

/*
 * Returns 0 when successful.
 */
int vec16_extend(vec16_t **vaddr, const vec16_item_t data[], uint32_t n)
{
    vec16_t *vec = *vaddr;
    vec->n += n;
    if (vec->n > vec->sz)
    {
        vec16_t *tmp = realloc(
                vec,
                sizeof(vec16_t) + (size_t) vec->n * sizeof(vec16_item_t));
        if (!tmp)
        {
            /* restore original length */
            vec->n -= n;
            return -1;
        }

        *vaddr = vec = tmp;
        vec->sz = vec->n;
    }
    memcpy(vec->data + (vec->n - n), data, n * sizeof(vec16_item_t));
    return 0;
}