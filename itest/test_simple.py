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


class TestSimple(TestBase):

    title = 'Test simple run'

    @default_test_setup(num_nodes=3, seed=1, threshold_full_storage=10)
    async def async_run(self):

        await self.node0.init_and_run()

        client = await get_client(self.node0)
        client.set_default_scope('//stuff')

        await self.run_tests(client)

        client.close()
        await client.wait_closed()

    async def test_hello_world(self, client):
        await client.query('"Hello world!"')

    async def test_multi_future(self, client: Client):
        await client.query("""//ti
            set_type('R', {
                id: 'int',
                text: 'str<::request>',
            });
            .store = set();
            .cb = |_, res, req| {r = req.unwrap(); r.text = res; .store.add(r);};
            new_procedure('do_text', |params| {
                r = R{id: params.id}.wrap();
                future(nil, params.text, r).then(.cb);
            });
        """)

        tasks = [
            client.run("do_text", params={
                "id": i,
                "text": f"Test {i}"
            })
            for i in range(25)
        ]
        await asyncio.gather(*tasks)
        res = await client.query("""//ti
            .store.map(|r| r.text).sort();
        """)
        self.assertEqual(res, sorted([
            f"Test {i}"
            for i in range(25)
        ]))


if __name__ == '__main__':
    run_test(TestSimple())
