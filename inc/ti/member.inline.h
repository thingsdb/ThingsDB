/*
 * ti/member.inline.h
 */
#ifndef TI_MEMBER_INLINE_H_
#define TI_MEMBER_INLINE_H_

#include <ti/member.h>
#include <ti/raw.inline.h>
#include <ti/thing.inline.h>
#include <ti/val.h>
#include <ti/vfloat.h>
#include <ti/vint.h>
#include <ti/vp.t.h>
#include <tiinc.h>
#include <util/mpack.h>

static inline const char *ti_member_enum_name(ti_member_t *member)
{
    return member->enum_->name;
}

static inline uint16_t ti_member_enum_id(ti_member_t *member)
{
    return member->enum_->enum_id;
}

static inline ti_raw_t *ti_member_enum_get_rname(ti_member_t *member)
{
    ti_raw_t *rname = member->enum_->rname;
    ti_incref(rname);
    return rname;
}

static inline int ti_member_to_pk(ti_member_t *member, msgpack_packer *pk)
{
    ti_val_t *val = member->val;
    switch ((ti_enum_enum) member->enum_->enum_tp)
    {
    case TI_ENUM_INT:       return msgpack_pack_int64(pk, VINT(val));
    case TI_ENUM_STR:       return ti_raw_str_to_pk((ti_raw_t *) val, pk);
    case TI_ENUM_BYTES:     return ti_raw_bytes_to_pk((ti_raw_t *) val, pk);
    case TI_ENUM_FLOAT:     return msgpack_pack_double(pk, VFLOAT(val));
    case TI_ENUM_THING:     return ti_thing_id_to_client_pk((ti_thing_t *) val, pk);
    }
    return -1;
}

#endif  /* TI_MEMBER_INLINE_H_ */
