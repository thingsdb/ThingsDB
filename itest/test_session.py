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


        await self.node1.join_until_ready(client)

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
            set_on_session(nil);
        """, scope='/t')

        await self.run_tests(client)

        client.close()
        await client.wait_closed()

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


if __name__ == '__main__':
    run_test(TestSession())
