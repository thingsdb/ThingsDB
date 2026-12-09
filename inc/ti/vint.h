/*
 * ti/vint.h
 */
#ifndef TI_VINT_H_
#define TI_VINT_H_

#include <stdlib.h>
#include <inttypes.h>

typedef struct ti_vint_s ti_vint_t;

ti_vint_t *ti_vint_create(int64_t i);
void ti_vint_clean_freelist(void);
void ti_vint_destroy(ti_vint_t *vint);
_Bool ti_vint_no_ref(void);

#define VINT(__x) ((ti_vint_t *)(__x))->int_

struct ti_vint_s
{
    uint32_t ref;
    uint8_t tp;
    int:8;
    int:16;
    int64_t int_;
};

#endif  /* TI_VINT_H_ */
