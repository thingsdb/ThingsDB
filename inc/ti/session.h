/*
 * ti/session.h
 */
#ifndef TI_SESSION_H_
#define TI_SESSION_H_

#include <ex.h>
#include <time.h>
#include <inttypes.h>
#include <ti/session.t.h>
#include <ti/uuid.t.h>

int ti_session_pack(
        ti_session_t *session,
        uuid_t *scope_uuid,
        uuid_t *user_uuid,
        ex_t *e);

#endif /* TI_SESSION_H_ */
