#ifndef TI_BUILTINS_FUNCTIONS_H_
#define TI_BUILTINS_FUNCTIONS_H_

#include <msgpack.h>
#include <stddef.h>
#include <stdint.h>
#include <util/mpack.h>
#include <ti/raw.t.h>

#define TI_BUILTIN_SCOPE_THINGSDB   (1u << 0)
#define TI_BUILTIN_SCOPE_NODE       (1u << 1)
#define TI_BUILTIN_SCOPE_COLLECTION (1u << 2)
#define TI_BUILTIN_SCOPE_ALL        (TI_BUILTIN_SCOPE_THINGSDB | \
                                     TI_BUILTIN_SCOPE_NODE | \
                                     TI_BUILTIN_SCOPE_COLLECTION)

void ti_builtin_functions_init(void);
ti_raw_t *ti_builtin_functions_get(uint8_t scope_flag, const char *s, size_t n);
int ti_builtin_functions_pack(uint8_t scope_flag, msgpack_packer *pk);

#endif /* TI_BUILTINS_FUNCTIONS_H_ */