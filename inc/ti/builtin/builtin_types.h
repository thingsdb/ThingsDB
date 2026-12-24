#ifndef TI_BUILTINS_TYPES_H_
#define TI_BUILTINS_TYPES_H_

#include <msgpack.h>
#include <stddef.h>
#include <stdint.h>
#include <ti/raw.t.h>
#include <util/mpack.h>

void ti_builtin_types_init(void);
ti_raw_t *ti_builtin_types_method_get(
        const char *base, size_t base_n,
        const char *member, size_t member_n);
ti_raw_t *ti_builtin_types_get(const char *s, size_t n);
int ti_builtin_types_pack(msgpack_packer *pk);

#endif /* TI_BUILTINS_TYPES_H_ */


