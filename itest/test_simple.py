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
        self.assertEqual(root, {'kind': 'thing', 'type': '(int | nil)'})

        res = await q("""//ti
            set_type('T', {});
            .restrict('T?');
            interfaces({include_root: true});
        """)
        root = res.pop('root')
        self.assertEqual(root, {'kind': 'thing', 'type': '(T | nil)'})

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
        self.assertEqual(types, {
            'T': {
                'fields': {'name': '(str | nil)'},
                'kind': 'type',
                'methods': {
                    'to_upper': {
                        'kind': 'method',
                        'name': 'to_upper',
                        'owner': 'T',
                        'params': [{'name': 'this', 'type': 'T'}],
                        'returns': 'str',
                        'wse': False
                    }
                },
                'name': 'T'
            }
        })

    async def test_interfaces_procedrues(self, client: Client):
        q = client.query
        res = await q("""//ti
            new_procedure('add_one', |x: int| -> (int) x+1);
            interfaces({include_procedures: true});
        """)
        procedures = res.pop('procedures')
        self.assertEqual(procedures, {
            'add_one': {
                'kind': 'procedure',
                'name': 'add_one',
                'params': [{'name': 'x', 'type': 'int'}],
                'returns': 'int',
                'wse': False
            }
        })

    async def test_interfaces_builtins(self, client: Client):
        q = client.query
        res = await q("""//ti
            interfaces({include_builtins: true});
        """)
        builtins = res.pop('builtins')
        functions = builtins['functions']
        bool_fn = functions['bool']
        types = builtins['types']
        list_t = types['list']
        self.assertEqual(bool_fn, {
            'kind': 'builtin_function',
            'name': 'bool',
            'params': [{'name': 'value', 'optional': True, 'type': 'any'}],
            'returns': 'bool',
            'wse': False
        })
        self.assertEqual(list_t, {
            'kind': 'builtin_type',
            'methods': {'map_id': {'kind': 'method',
                                   'name': 'map_id',
                                   'owner': 'list',
                                   'params': [],
                                   'returns': 'list<int>',
                                   'wse': False}},
            'name': 'list'})

    async def test_interfaces_enums(self, client: Client):
        q = client.query
        res = await q("""//ti
            set_enum('E', {
                RED: {},
                set_color: |m, c: int| -> (nil) {
                    m.value().color = c;
                    nil;
                }
            });
            interfaces({include_enums: true});
        """)
        enums = res['enums']
        self.assertEqual(enums, {
            'E': {
                'default': 'RED',
                'kind': 'enum',
                'members': {'RED': {'#': 2}},
                'methods': {'set_color': {
                    'kind': 'method',
                    'name': 'set_color',
                    'owner': 'E',
                    'params': [{'name': 'm', 'type': 'E'},
                                {'name': 'c', 'type': 'int'}],
                    'returns': 'nil',
                    'wse': True
                }},
                'name': 'E',
                'type': 'thing'
            }
        })


if __name__ == '__main__':
    run_test(TestSimple())
