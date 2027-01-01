/*
 * ti/store/collections.c
 */
#include <stdlib.h>
#include <string.h>
#include <ti.h>
#include <ti/collection.h>
#include <ti/nil.h>
#include <ti/raw.inline.h>
#include <ti/val.inline.h>
#include <ti/store/storecollections.h>
#include <ti/tz.h>
#include <util/fx.h>
#include <util/mpack.h>
#include <util/vec.h>

int ti_store_collections_store(const char *fn)
{
    msgpack_packer pk;
    vec_t *vec = ti.collections->vec;
    FILE *f = fopen(fn, "w");
    if (!f)
    {
        log_errno_file("cannot open file", errno, fn);
        return -1;
    }

    msgpack_packer_init(&pk, f, msgpack_fbuffer_write);

    if (
        msgpack_pack_map(&pk, 1) ||
        mp_pack_str(&pk, "collections") ||
        msgpack_pack_array(&pk, vec->n)
    ) goto fail;

    for (vec_each(vec, ti_collection_t, collection))
    {
        ti_val_t *on_session_cb = collection->on_session_cb
            ? (ti_val_t *)collection->on_session_cb
            : (ti_val_t *)ti_nil_weak_get();
        if (
            msgpack_pack_array(&pk, 8) ||
            mp_pack_strn(&pk, collection->guid.guid, sizeof(guid_t)) ||
            mp_pack_strn(&pk, collection->name->data, collection->name->n) ||
            msgpack_pack_uint64(&pk, collection->created_at) ||
            msgpack_pack_uint64(&pk, collection->id) ||
            msgpack_pack_uint64(&pk, collection->tz->index) ||
            msgpack_pack_uint8(&pk, collection->deep) ||
            mp_pack_bin(&pk, collection->uuid, sizeof(uuid_t)) ||
            ti_val_to_store_pk(on_session_cb, &pk)
        ) goto fail;
    }

    log_debug("stored collections to file: `%s`", fn);
    goto done;

fail:
    log_error("failed to write file: `%s`", fn);
done:
    if (fclose(f))
    {
        log_errno_file("cannot close file", errno, fn);
        return -1;
    }
    (void) sched_yield();
    return 0;
}

int ti_store_collections_restore(const char *fn)
{
    int rc = -1;
    size_t i;
    ssize_t n;
    mp_obj_t obj, mp_guid, mp_name, mp_created, mp_deep, mp_tz, mp_id, mp_uuid;
    mp_unp_t up;
    guid_t guid;
    ti_collection_t *collection;
    ti_tz_t *tz;
    uchar *data = fx_read(fn, &n);
    ti_vup_t vup = {
        .isclient = false,
        .collection = (void *)1,  /* non-NULL sentinel for closure unpack */
        .up = &up,
    };
    if (!data)
        return -1;

    /* must drop existing collections if we want to restore */
    ti_collections_clear();

    mp_unp_init(&up, data, (size_t) n);

    if (
        mp_next(&up, &obj) != MP_MAP || obj.via.sz != 1 ||
        mp_skip(&up) != MP_STR ||
        mp_next(&up, &obj) != MP_ARR
    ) goto fail;

    for (i = obj.via.sz; i--;)
    {
        uuid_t uuid = {0};
        ti_closure_t *on_session_cb = NULL;

        if (
            mp_next(&up, &obj) != MP_ARR || obj.via.sz < 3 ||
            mp_next(&up, &mp_guid) != MP_STR ||
            mp_guid.via.str.n != sizeof(guid_t) ||
            mp_next(&up, &mp_name) != MP_STR ||
            mp_next(&up, &mp_created) != MP_U64
        ) goto fail;

        /* copy and check GUID, must be null terminated */
        memcpy(guid.guid, mp_guid.via.str.data, sizeof(guid_t));
        if (guid.guid[sizeof(guid_t) - 1])
            goto fail;

        switch(obj.via.sz)
        {
        case 8:
            {
                ti_val_t *val;
                if (mp_next(&up, &mp_id) != MP_U64 ||
                    mp_next(&up, &mp_tz) != MP_U64 ||
                    mp_next(&up, &mp_deep) != MP_U64 ||
                    mp_deep.via.u64 > TI_MAX_DEEP ||
                    mp_next(&up, &mp_uuid) != MP_BIN ||
                    sizeof(uuid_t) != mp_uuid.via.bin.n ||
                    !(val = ti_val_from_vup(&vup)))
                    goto fail;
                memcpy(&uuid, mp_uuid.via.bin.data, mp_uuid.via.bin.n);
                tz = ti_tz_from_index(mp_tz.via.u64);
                if (ti_val_is_closure(val))
                    on_session_cb = (ti_closure_t *)val;
                else
                    ti_val_unassign_drop(val);
            }
            break;
        case 6:
            /* TODO: (COMPAT) This check is for compatibility with ThingsDB
             *       versions before v1.17.0
             */
            if (mp_next(&up, &mp_id) != MP_U64 ||
                mp_next(&up, &mp_tz) != MP_U64 ||
                mp_next(&up, &mp_deep) != MP_U64 ||
                mp_deep.via.u64 > TI_MAX_DEEP)
                goto fail;
            tz = ti_tz_from_index(mp_tz.via.u64);
            break;
        case 5:
            /* TODO: (COMPAT) This check is for compatibility with ThingsDB
             *       versions before v1.5.0
             */
            if (mp_next(&up, &mp_tz) != MP_U64 ||
                mp_next(&up, &mp_deep) != MP_U64 ||
                mp_deep.via.u64 > TI_MAX_DEEP)
                goto fail;

            tz = ti_tz_from_index(mp_tz.via.u64);
            mp_id.via.u64 = 0;  /* in previous version of ThingsDB, the root id
                                 * was the collection id, therefore we will set
                                 * this to 0 here and overwrite when reading
                                 * the root Id in ti_store_collection_restore()
                                 */
            break;
        case 4:
            /* TODO: (COMPAT) This check is for compatibility with ThingsDB
             *       versions before v1.1.3
             */
            if (mp_next(&up, &mp_tz) != MP_U64)
                goto fail;

            tz = ti_tz_from_index(mp_tz.via.u64);
            mp_deep.via.u64 = 1;
            mp_id.via.u64 = 0;
            break;
        case 3:
            /* TODO: (COMPAT) This check is for compatibility with ThingsDB
             *       versions before v0.10.0
             */
            tz = ti_tz_utc();
            mp_deep.via.u64 = 1;
            mp_id.via.u64 = 0;
            break;
        default:
            goto fail;
        }

        collection = ti_collection_create(
                mp_id.via.u64,
                1,
                &guid,
                mp_name.via.str.data,
                mp_name.via.str.n,
                mp_created.via.u64,
                tz,
                mp_deep.via.u64);

        if (!collection || vec_push(&ti.collections->vec, collection))
            goto fail;  /* might leak a few bytes for the
                           on_session_cb and time zone */

        memcpy(collection->uuid, uuid, sizeof(uuid_t));
        collection->on_session_cb = on_session_cb;
    }
    goto done;

done:
    rc = 0;
fail:
    if (rc)
        log_critical("failed to restore from file: `%s`", fn);

    free(data);
    return rc;
}
