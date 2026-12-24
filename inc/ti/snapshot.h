/*
 * ti/snapshot.h
 */
#ifndef TI_SNAPSHOT_H_
#define TI_SNAPSHOT_H_

typedef struct ti_snapshot_s ti_snapshot_t;

#include <stdint.h>

struct ti_snapshot_s
{
    uint64_t change_id;
    uint64_t collection_id;
    uint64_t created_at;
};

#endif /* TI_SNAPSHOT_H_ */
