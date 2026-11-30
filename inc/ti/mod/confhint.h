/*
 * ti/mod/confhint.h
 */
#ifndef TI_MOD_CONFHINT_H_
#define TI_MOD_CONFHINT_H_

#include <string.h>
#include <stddef.h>
#include <stdlib.h>
#include <ti/vp.t.h>

typedef struct ti_mod_confhint_s ti_mod_confhint_t;

struct ti_mod_confhint_s
{
    char *doc;
    char *tp;
    char *def;   /* mpdata */
    size_t def_n;
    int hidden;
};

static inline ti_mod_confhint_t *ti_mod_confhint_create(void)
{
    return calloc(1, sizeof(ti_mod_confhint_t));
}
void ti_mod_confhint_destroy(ti_mod_confhint_t *confhint);
int ti_mod_confhint_info_to_vp(
        const char *key,
        size_t n,
        ti_mod_confhint_t *confhint,
        ti_vp_t *vp);

#endif  /* TI_MOD_CONFHINT_H_ */
