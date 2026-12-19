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
        self.maxDiff = 1000

        await self.node0.init_and_run()

        client = await get_client(self.node0)
        client.set_default_scope('//stuff')

        await self.run_tests(client)

        client.close()
        await client.wait_closed()

    # async def test_hello_world(self, client: Client):
    #     q = client.query
    #     await q('"Hello world!"')

    async def test_simple_with_hints(self, client: Client):
        q = client.query
        res, fstr = await q("""//ti
            f = |x: (int), y:    int| -> ({x: str, y: int}) {`x: {x}, y: {y}`;};
            [f(3, 4), str(f)];
        """)

        self.assertEqual(res, "x: 3, y: 4")
        self.assertEqual(fstr, (
            '|x: (int), y: int| -> ({\n'
            '\tx: str,\n\ty: int,\n}) {\n\t`x: {x}, y: {y}`;\n}'))

    async def test_interfaces_root(self, client: Client):
        q = client.query
        res = await q("""//ti
            .restrict('int?');
            interfaces({include_root: true});
        """)
        root = res.pop('root')
        self.assertEqual(root, {'kind': 'thing', 'type': 'int | nil'})

        res = await q("""//ti
            set_type('T', {});
            .restrict('T?');
            interfaces({include_root: true});
        """)
        root = res.pop('root')
        self.assertEqual(root, {'kind': 'thing', 'type': 'T | nil'})

        res = await q("""//ti
            del_type('T');
            .names = ['Iris'];
            interfaces({include_root: true});
        """)
        root = res.pop('root')
        self.assertEqual(root, {'kind': 'thing', 'keys': {'names': 'list'}})

        res = await q("""//ti
            set_type('T', {names: '[str]'});
            .to_type('T');
            interfaces({include_root: true});
        """)
        root = res.pop('root')
        self.assertEqual(root, {'kind': 'type', 'name': 'T'})

    async def test_interfaces_types(self, client: Client):
        q = client.query
        res = await q("""//ti
            set_type('T', {
                name: 'str?',
                to_upper: |this| -> (str) this.name.upper(),
            });
            interfaces({include_types: true});
        """)
        types = res.pop('types')
        self.assertEqual(types, {})
if __name__ == '__main__':
    run_test(TestSimple())
