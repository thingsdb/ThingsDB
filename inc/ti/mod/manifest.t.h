/*
 * ti/mod/manifest.t.h
 */
#ifndef TI_MOD_MANIFEST_T_H_
#define TI_MOD_MANIFEST_T_H_

#define TI_MANIFEST "module.json"

#define TI_MANIFEST_SCHEMA_V1 1
#define TI_MANIFEST_SCHEMA_V2 2
#define TI_MANIFEST_SCHEMA_V3 3
#define TI_MANIFEST_SCHEMA_V4 4
#define TI_MANIFEST_SCHEMA_V5 5

typedef struct ti_mod_manifest_s ti_mod_manifest_t;

#include <ti/raw.t.h>
#include <util/vec.h>
#include <util/smap.h>

struct ti_mod_manifest_s
{
    _Bool is_py;                        /* true/false */
    uint8_t schema;                     /* schema version */
    char *main;                         /* required */
    char *version;                      /* required */
    char *doc;                          /* NULL or string */
    _Bool * load;                       /* NULL or true/false */
    uint8_t *deep;                      /* NULL or 0..127 */
    vec_t *defaults;                    /* ti_item_t */
    vec_t *includes;                    /* char *, only for installation */
    vec_t *requirements;                /* char *, pip requirements */
    smap_t *exposes;                    /* ti_mod_expose_t */
    smap_t *conf_hint;                  /* NULL or prop->ti_mod_confhint_t */
    ti_raw_t *ticode;                   /* mpdata for ticode (schema v4) */
};

#endif  /* TI_MOD_MANIFEST_T_H_ */
