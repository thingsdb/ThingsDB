#ifndef TI_BUILTINS_TYPES_H_
#define TI_BUILTINS_TYPES_H_

#include <msgpack.h>
#include <stddef.h>
#include <stdint.h>
#include <util/mpack.h>

void ti_builtin_types_init(void);
int ti_builtin_types_pack(msgpack_packer *pk);

#endif /* TI_BUILTINS_TYPES_H_ */


