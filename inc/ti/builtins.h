#ifndef TI_BUILTINS_H_
#define TI_BUILTINS_H_

#include <msgpack.h>
#include <stddef.h>
#include <stdint.h>
#include <util/mpack.h>

#define TI_BUILTIN_SCOPE_THINGSDB   (1u << 0)
#define TI_BUILTIN_SCOPE_NODE       (1u << 1)
#define TI_BUILTIN_SCOPE_COLLECTION (1u << 2)
#define TI_BUILTIN_SCOPE_ALL        (TI_BUILTIN_SCOPE_THINGSDB | \
                                     TI_BUILTIN_SCOPE_NODE | \
                                     TI_BUILTIN_SCOPE_COLLECTION)

void ti_builtins_init(void);
int ti_builtins_pack_types(msgpack_packer *pk);
int ti_builtins_pack_functions(uint8_t scope_flag, msgpack_packer *pk);

#endif /* TI_BUILTINS_H_ */