/*
 * ti/prop.h
 */
#ifndef TI_PROP_H_
#define TI_PROP_H_

#include <ti/prop.t.h>
#include <ti/name.h>
#include <ti/val.inline.h>

static inline void ti_prop_unsafe_vdestroy(ti_name_t *name, ti_val_t *UNUSED(val))
{
    ti_name_unsafe_drop(name);
}

static inline void ti_prop_unassign(ti_name_t *name, ti_val_t *val)
{
    ti_name_unsafe_drop(name);
    ti_val_unassign_unsafe_drop(val);
}

static inline void ti_prop_destroy_cb(ti_name_t *name, ti_val_t *val)
{
    if (name)
    {
        ti_name_unsafe_drop(name);
        ti_val_unsafe_gc_drop(val);
    }
}

static inline void ti_prop_destroy(ti_prop_t *prop)
{
    if (prop)
    {
        ti_name_unsafe_drop(prop->name);
        ti_val_unsafe_gc_drop(prop->val);
    }
}

#endif /* TI_PROP_H_ */
