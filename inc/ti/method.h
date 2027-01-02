/*
 * ti/method.h
 */
#ifndef TI_METHOD_H_
#define TI_METHOD_H_

#include <cleri/cleri.h>
#include <ex.h>
#include <ti/closure.t.h>
#include <ti/enum.t.h>
#include <ti/member.t.h>
#include <ti/method.t.h>
#include <ti/name.t.h>
#include <ti/query.t.h>
#include <ti/raw.t.h>
#include <ti/type.t.h>
#include <ti/val.inline.h>

ti_method_t *ti_method_create(ti_name_t *name, ti_closure_t *closure);
void ti_method_destroy(ti_method_t *method);
ti_raw_t *ti_method_doc(ti_method_t *method);
ti_raw_t *ti_method_def(ti_method_t *method);
int ti_method_call(
        ti_method_t *method,
        ti_type_t *type_or_enum,
        ti_query_t *query,
        cleri_node_t *nd,
        ex_t *e);
int ti_method_call_on_member(
        ti_method_t *method,
        ti_member_t *member,
        ti_query_t *query,
        cleri_node_t *nd,
        ex_t *e);
int ti_method_set_name_t(
        ti_method_t *method,
        ti_type_t *type,
        const char *s,
        size_t n,
        ex_t *e);
int ti_method_set_name_e(
        ti_method_t *method,
        ti_enum_t *enum_,
        const char *s,
        size_t n,
        ex_t *e);
void ti_method_set_closure(ti_method_t *method, ti_closure_t *closure);
int ti_method_interface(
        ti_method_t *method,
        ti_raw_t *owner,
        msgpack_packer *pk);
ti_raw_t *ti_method_iface(ti_method_t *method, ti_raw_t *owner);

static inline void ti_method_clear_def(ti_method_t *method)
{
    ti_val_drop((ti_val_t *)method->def);
    method->def = NULL;
}

#endif  /* TI_METHOD_H_ */
