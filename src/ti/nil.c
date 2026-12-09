#include <stdlib.h>
#include <ti/nil.h>
#include <ti/val.h>


ti_nil_t nil__val = {
        .ref = 1,
        .tp = TI_VAL_NIL,
        .nil = NULL,
};

ti_nil_t *nil__ptr = &nil__val;
