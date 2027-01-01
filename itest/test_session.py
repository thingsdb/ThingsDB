#!/usr/bin/env python
import asyncio
import pickle
import time
from lib import run_test
from lib import default_test_setup
from lib.testbase import TestBase
from lib.client import get_client
from thingsdb.client import Client
from thingsdb.exceptions import AssertionError
from thingsdb.exceptions import ForbiddenError
from thingsdb.exceptions import ValueError
from thingsdb.exceptions import TypeError
from thingsdb.exceptions import NumArgumentsError
from thingsdb.exceptions import BadDataError
from thingsdb.exceptions import LookupError
from thingsdb.exceptions import OverflowError
from thingsdb.exceptions import ZeroDivisionError
from thingsdb.exceptions import OperationError


class TestSession(TestBase):

    title = 'Test session'

    @default_test_setup(num_nodes=3, seed=1, threshold_full_storage=10)
    async def async_run(self):
        self.maxDiff = 1000

        await self.node0.init_and_run()

        client: Client = await get_client(
                self.node0,
                sessions_fn='/tmp/ti-test-sessions.mp')

        # await self.node1.join_until_ready(client)

        client.set_default_scope('//stuff')

        with self.assertRaisesRegex(
                OperationError,
                r'session sub-system is not enabled; enable it once in '
                r'the @thingsdb scope using `set_on_session\(nil\);`'):
            await client.query("""//ti
                set_on_session(||nil);
            """)

        with self.assertRaisesRegex(
                OperationError,
                r'no `on_session` closure callback is configured; '
                r'call `set_on_session\(\|\|nil\)` once for a minimal '
                r'callback with a default session;'):
            await client.query("""//ti
                session();
            """)

        await client.query("""//ti
            set_on_session(||nil);

            // create a user with JOIN but all rooms blocked
            new_user('sess');
            set_password('sess', 'pass');
            whitelist_add('sess', 'rooms');
        """, scope='/t')

        await self.run_tests(client)

        client.close()
        await client.wait_closed()

    async def test_session_set(self, client: Client):
        q = client.query
        with self.assertRaisesRegex(
                OperationError,
                r'no `on_session` closure callback is configured; '
                r'call `set_on_session\(\|\|nil\)` once for a minimal '
                r'callback with a default session;'):
            await client.query("""//ti
                session();
            """)
        await q("""//ti
            set_on_session(||nil);
        """)
        with self.assertRaisesRegex(
                NumArgumentsError,
                r'function `session_set` takes 1 argument but 0 were given;'):
            await q("""//ti
                session_set();
            """)
        with self.assertRaisesRegex(
                OperationError,
                r'session rooms are only allowed in a `@collection` scope'):
            await q("""//ti
                session_set({rooms: []});
            """, scope='/t')
        with self.assertRaisesRegex(
                TypeError,
                r'session `rooms` must be of type `list` or `tuple` but got '
                r'type `int` instead;'):
            await q("""//ti
                session_set({rooms: 123});
            """)
        with self.assertRaisesRegex(
                TypeError,
                r'session `rooms` elements must be of type `room`; '
                r'got `int` instead;'):
            await q("""//ti
                session_set({rooms: [123]});
            """)
        with self.assertRaisesRegex(
                ValueError,
                r'unknown session option `rom`;'):
            await q("""//ti
                session_set({rom: 123});
            """)
        with self.assertRaisesRegex(
                TypeError,
                r'session `refresh` must be of type `thing` or `nil` but '
                r'got type `int` instead'):
            await q("""//ti
                session_set({refresh: 0});
            """)

        res = await q("""//ti
            session_set({refresh: nil});
            session_get().refresh;
        """)
        self.assertIsNone(res)
        with self.assertRaisesRegex(
                LookupError,
                r'session `refresh` is missing `threshold`'):
            await q("""//ti
                session_set({refresh: {}});
            """)
        with self.assertRaisesRegex(
                LookupError,
                r'session `refresh` is missing `extend_by`'):
            await q("""//ti
                session_set({refresh: {threshold: 0}});
            """)
        with self.assertRaisesRegex(
                TypeError,
                r'session `refresh.threshold` must be of type `int` but '
                r'got type `nil` instead'):
            await q("""//ti
                session_set({refresh: {threshold: nil, extend_by: 1}});
            """)
        with self.assertRaisesRegex(
                TypeError,
                r'session `refresh.extend_by` must be of type `int` but '
                r'got type `nil` instead;'):
            await q("""//ti
                session_set({refresh: {threshold: 0, extend_by: nil}});
            """)
        with self.assertRaisesRegex(
                ValueError,
                r'session `refresh.threshold` must not be negative'):
            await q("""//ti
                session_set({refresh: {threshold: -1, extend_by: 1}});
            """)
        with self.assertRaisesRegex(
                ValueError,
                r'session `refresh.extend_by` must be greater than 0;'):
            await q("""//ti
                session_set({refresh: {threshold: 0, extend_by: 0}});
            """)
        with self.assertRaisesRegex(
                ValueError,
                r'session `refresh.threshold` exceeds maximum \(2592000s\);'):
            await q("""//ti
                session_set({refresh: {threshold: 2592001, extend_by: 1}});
            """)
        with self.assertRaisesRegex(
                ValueError,
                r'session `refresh.extend_by` exceeds maximum \(2592000s\);'):
            await q("""//ti
                session_set({refresh: {threshold: 0, extend_by: 2592001}});
            """)

        with self.assertRaisesRegex(
                TypeError,
                r'session `expiration` must be of type `datetime` or '
                r'`timeval` but got type `nil` instead;'):
            await q("""//ti
                session_set({expiration: nil});
            """)

        # Both in @thingsdb and @collection scope, we must be able to s
        # et what we gat
        await q("""//ti
            session_set(session_get());
        """, scope='/t')
        await q("""//ti
            session_set(session_get());
        """)

        # allow timeval, but get datetime back
        await q("""//ti
            session_set({expiration: timeval()});
            type_assert(session_get().expiration, 'datetime');
        """)

    async def test_set_on_scope(self, client: Client):
        q = client.query
        with self.assertRaisesRegex(
                NumArgumentsError,
                r'function `set_on_session` takes 1 argument but 0 were '
                r'given;'):
            await q("""//ti
                set_on_session();
            """)
        with self.assertRaisesRegex(
                LookupError,
                r'function `set_on_session` is undefined in the `@node` '
                r'scope; you might want to query the `@thingsdb` or '
                r'a `@collection` scope\?;'):
            await q("""//ti
                set_on_session();
            """, scope='/n')
        with self.assertRaisesRegex(
                TypeError,
                r'function `set_on_session` expects argument 1 to be of '
                r'type `closure` or `nil` but got type `int` instead;'):
            await q("""//ti
                set_on_session(123);
            """)
        with self.assertRaisesRegex(
                ValueError,
                r'`on_session` closure callback must not accept parameters'):
            await q("""//ti
                set_on_session(|x| x);
            """)
        with self.assertRaisesRegex(
                ValueError,
                r'`on_session` closure callback must not have side '
                r'effects \(wse\)'):
            await q("""//ti
                set_on_session(|| wse());
            """)
        res = await q("""//ti
            set_on_session(|| {
                payload = {
                    x: 43,
                };
                session_set({
                    data: pack(payload)
                });
            });
        """)
        self.assertIsNone(res)
        res = await q("""//ti
            session().x;
        """)
        self.assertEqual(res, 43)

    async def _test_restore_after_shutdown(self, client: Client):
        q = client.query
        await q("""//ti
            set_on_session(||nil);
            session_pack('test123');
        """)
        await self.node0.shutdown()
        await self.node0.run()
        res = await q("""//ti
            session();
        """)
        self.assertEqual(res, "test123")

    async def test_rooms(self, client: Client):
        await client.query("""//ti
            grant('@:stuff', 'sess', USER);
        """, scope='/t')
        cl: Client = await get_client(self.node0, auth=['sess', 'pass'])
        cl.set_default_scope('@:stuff')
        room_id = await cl.query("""//ti
            set_on_session(||nil);
            .ev = room();
            .ev.id();
        """)
        with self.assertRaisesRegex(
                ForbiddenError,
                r'no match in whitelist for `room\:\d+`'):
            await cl._join(room_id)
        res = await cl.query("""//ti
            session_set({
                rooms: [.ev]
            });
        """)
        self.assertIsNone(res)

        # whitelisted by session
        await cl._join(room_id)


if __name__ == '__main__':
    run_test(TestSession())
