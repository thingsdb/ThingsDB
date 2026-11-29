/*
 * ti/mod/confhint.c
 */
#include <ti/fn/fn.h>
#include <ti/mod/confhint.h>
#include <ti/val.inline.h>
#include <ti/vp.t.h>
#include <tiinc.h>
#include <util/logger.h>
#include <util/mpack.h>


int ti_mod_confhint_info_to_vp(
        const char *key,
        size_t n,
        ti_mod_confhint_t *confhint,
        ti_vp_t *vp)
{
    msgpack_packer *pk = &vp->pk;
    size_t sz = (
            !!(confhint->doc && *confhint->doc) +
            !!(confhint->tp && *confhint->tp) +
            !!(confhint->def && confhint->def_n) +
            !!confhint->hidden);

    if (mp_pack_strn(pk, key, n) ||
        msgpack_pack_map(pk, sz))
        return -1;
    LOGC("%.*s", (int)n, key);

    if (confhint->doc && *confhint->doc && (
        mp_pack_str(pk, "doc") ||
        mp_pack_str(pk, confhint->doc)))
        return -1;

    if (confhint->tp && *confhint->tp && (
        mp_pack_str(pk, "type") ||
        mp_pack_str(pk, confhint->tp)))
        return -1;

    if (confhint->def && confhint->def_n && (
        mp_pack_str(pk, "default") ||
        mp_pack_append(pk, confhint->def, confhint->def_n)))
        return -1;

    if (confhint->hidden && (
        mp_pack_str(pk, "hidden") ||
        msgpack_pack_true(pk)))
        return -1;

    return 0;
}

void ti_mod_confhint_destroy(ti_mod_confhint_t *confhint)
{
    free(confhint->doc);
    free(confhint->tp);
    free(confhint->def);
    free(confhint);
}