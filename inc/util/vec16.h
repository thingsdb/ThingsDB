/*
 * util/vec16.h
 */
#ifndef VEC16_H_
#define VEC16_H_

typedef struct vec16_item_s vec16_item_t;
typedef struct vec16_s vec16_t;
typedef void (*vec16_destroy_cb)(void *, void *);

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

struct vec16_item_s
{
    void *a;
    void *b;
};

static inline uint32_t vec16_space(const vec16_t *vec);
static inline vec16_item_t *vec16_get(const vec16_t *vec, uint32_t i);
static inline vec16_item_t *vec16_pop(vec16_t *vec);
static inline void vec16_clear(vec16_t *vec);
static inline void vec16_clear_cb(vec16_t *vec, vec16_destroy_cb cb);
vec16_t *vec16_new(uint32_t sz);
void vec16_destroy(vec16_t *vec, vec16_destroy_cb cb);
void vec16_move(vec16_t *vec, uint32_t pos, uint32_t n, uint32_t to);
vec16_item_t vec16_swap_remove(vec16_t *vec, uint32_t i);
int vec16_push(vec16_t **vaddr, void *a, void *b);
int vec16_extend(vec16_t **vaddr, const vec16_item_t data[], uint32_t n);

static inline vec16_item_t *VEC16_get(const vec16_t *vec, uint32_t i);

/* unsafe macro for vec16_push() which assumes the vector has enough space */
#define VEC16_push(vec__, a__, b__) \
    ((vec__)->data[(vec__)->n++] = (vec16_item_t){ (a__), (b__) })

/* unsafe macro for vec16_pop() which assumes the vector is non-empty */
#define VEC16_pop(vec__) (&(vec__)->data[--(vec__)->n])

#define VEC16_first(vec__) (&(vec__)->data[0])

#define VEC16_last(vec__) (&(vec__)->data[(vec__)->n - 1])

/* use vec16_each in a for loop to go through all items by typed pointer.
 * - do not change the vector while iterating over the values */
#define vec16_each(vec__, dt__, var__) \
    dt__ *var__ = (dt__ *) (vec__)->data, \
         *end__ = var__ + (vec__)->n; \
    var__ < end__; \
    var__++

/* use vec16_each_rev in a for loop to go through all items reversed.
 * - do not change the vector while iterating over the values */
#define vec16_each_rev(vec__, dt__, var__) \
    dt__ *var__, \
         *e__ = (dt__ *) (vec__)->data, \
         *v__ = e__ + (vec__)->n; \
    v__ > e__ && ((var__ = --v__) || 1);

struct vec16_s
{
    uint32_t n;
    uint32_t sz;
    vec16_item_t data[];
};

static inline uint32_t vec16_space(const vec16_t *vec)
{
    return vec->sz - vec->n;
}

static inline vec16_item_t *VEC16_get(const vec16_t *vec, uint32_t i)
{
    return (vec16_item_t *) &vec->data[i];
}

static inline vec16_item_t *vec16_get(const vec16_t *vec, uint32_t i)
{
    return i < vec->n ? (vec16_item_t *) &vec->data[i] : NULL;
}

static inline vec16_item_t *vec16_pop(vec16_t *vec)
{
    return vec->n ? &vec->data[--vec->n] : NULL;
}

static inline void vec16_clear(vec16_t *vec)
{
    vec->n = 0;
}

static inline void vec16_clear_cb(vec16_t *vec, vec16_destroy_cb cb)
{
    for (vec16_each(vec, vec16_item_t, item))
        cb(item->a, item->b);
    vec->n = 0;
}

static inline void vec16_fill_null(vec16_t *vec)
{
    vec->n = vec->sz;
    (void) memset(vec->data, 0, vec->n * sizeof(vec16_item_t));
}

#endif /* VEC16_H_ */