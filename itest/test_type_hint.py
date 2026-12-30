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


class TestTypeHint(TestBase):

    title = 'Test type hint'

    @default_test_setup(num_nodes=3, seed=1, threshold_full_storage=10)
    async def async_run(self):
        self.maxDiff = 1000

        await self.node0.init_and_run()

        client = await get_client(self.node0)
        client.set_default_scope('//stuff')

        await self.run_tests(client)

        client.close()
        await client.wait_closed()

    async def test_simple_with_hints(self, client: Client):
        q = client.query
        res, fstr = await q("""//ti
            f = |x: (int), y:    int| -> (
                {x: str, y: int}
            ) {`x: {x}, y: {y}`;};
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
                    }
                },
                'name': 'T',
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
                'returns': 'int'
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
            'returns': 'bool'
        })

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
                    'params': [
                        {'name': 'm', 'type': 'E'},
                        {'name': 'c', 'type': 'int'}],
                    'returns': 'nil',
                    'wse': True
                }},
                'name': 'E',
                'type': 'thing'
            }
        })

    async def test_interface_single(self, client: Client):
        q = client.query

        fn_info = await q("interface('str.lower');")
        self.assertEqual(fn_info['kind'], 'method')
        self.assertEqual(fn_info['name'], 'lower')
        self.assertIn('params', fn_info)
        self.assertIn('returns', fn_info)

        set_type_info = await q("interface('set_type');")
        self.assertEqual(set_type_info['name'], 'set_type')
        self.assertEqual(set_type_info['returns'], 'nil')

        await q("new_procedure('ping', || -> (str) 'pong');")
        proc_info = await q("interface('ping');")
        self.assertEqual(proc_info['kind'], 'procedure')
        self.assertEqual(proc_info['returns'], 'str')

        with self.assertRaises(LookupError):
            await q("interface('does_not_exist_xyz');")

    async def test_interfaces_meta_and_optional_sections(self, client: Client):
        q = client.query

        res = await q("interfaces();")
        self.assertIn('version', res)
        self.assertIn('scope', res)

        res = await q("""//ti
            interfaces({
                include_wpo_types: true,
                include_wpo_names: true,
                include_modules: true,
            });
        """)
        for key in ('wpo_types', 'wpo_names', 'modules'):
            self.assertIn(key, res)

    async def test_hint_list_and_thing_forms(self, client: Client):
        q = client.query

        res, fstr = await q("""//ti
            f = |items: list<str>, meta: thing<int>| -> (list<int>) {
                items.map(|s| s.len());
            };
            [f(['a', 'bb'], {count: 2}), str(f)];
        """)
        self.assertEqual(res, [1, 2])
        self.assertIn('list<str>', fstr)
        self.assertIn('thing<int>', fstr)

        mp_res = await q("""//ti
            deep(2);
            p = pack({
                tags: ['x', 'y'],
                counts: {a: 1, b: 2},
            });
            [type(p), p];
        """)
        self.assertEqual(mp_res[0], 'mpdata')
        self.assertEqual(mp_res[1]['tags'], ['x', 'y'])
        self.assertEqual(mp_res[1]['counts'], {'a': 1, 'b': 2})

    async def test_set_interface_valid(self, client: Client):
        q = client.query

        # Procedure interface replacement (keeps body)
        await q("""//ti
            new_procedure('greet', |name| `hi {name}`);
            set_interface('greet', '|name: str| -> (str)');
        """)
        proc_info = await q("interface('greet');")
        self.assertEqual(proc_info['kind'], 'procedure')
        self.assertEqual(proc_info['params'], [
            {'name': 'name', 'type': 'str'}])
        self.assertEqual(proc_info['returns'], 'str')
        self.assertEqual(await q("greet('Iris');"), 'hi Iris')

        # Type method interface replacement (keeps body)
        await q("""//ti
            set_type('Person', {
                name: 'str',
                label: |this| this.name,
            });
            set_interface('Person.label', '|this: Person| -> (str)');
        """)
        type_info = await q("interfaces({include_types: true});")
        label_method = type_info['types']['Person']['methods']['label']
        self.assertEqual(label_method['params'], [
            {'name': 'this', 'type': 'Person'}])
        self.assertEqual(label_method['returns'], 'str')
        self.assertEqual(
            await q("Person{name: 'Iris'}.label();"),
            'Iris',
        )

        # Own enum method interface replacement (keeps body)
        await q("""//ti
            set_enum('Color', {
                RED: {},
                tag: |m| m.name(),
            });
            set_interface('Color.tag', '|m: Color| -> (str)');
        """)
        enum_info = await q("interfaces({include_enums: true});")
        tag_method = enum_info['enums']['Color']['methods']['tag']
        self.assertEqual(tag_method['params'], [
            {'name': 'm', 'type': 'Color'}])
        self.assertEqual(tag_method['returns'], 'str')
        self.assertEqual(await q("Color{RED}.tag();"), 'RED')

    async def test_set_interface_errors(self, client: Client):
        q = client.query

        # Argument count
        with self.assertRaisesRegex(
                NumArgumentsError,
                r'function `set_interface` takes 2 arguments '
                r'but 0 were given;'):
            await q("set_interface();")

        with self.assertRaisesRegex(
                NumArgumentsError,
                r'function `set_interface` takes 2 arguments '
                r'but 1 was given;'):
            await q("set_interface('greet');")

        with self.assertRaisesRegex(
                NumArgumentsError,
                r'function `set_interface` takes 2 arguments '
                r'but 3 were given'):
            await q("set_interface('greet', '|| -> (nil)', 'extra');")

        # Argument types (both must be str)
        for expr in (
            "set_interface(123, '|| -> (nil)');",
            "set_interface('greet', 123);",
            "set_interface(nil, nil);",
            "set_interface({}, '|| -> (nil)');",
        ):
            with self.subTest(expr=expr):
                with self.assertRaisesRegex(
                        TypeError,
                        r'function `set_interface` expects argument \d to '
                        r'be of type `str` but got type `\w+` instead;'):
                    await q(expr)

        # Built-in functions / types / methods are not allowed
        for target in (
            'str.lower',
            'bool',
            'list.map_id',
            'set_type',
        ):
            with self.subTest(target=target):
                with self.assertRaisesRegex(
                        (ValueError, LookupError, OperationError),
                        r'interface `.*` not found'):
                    await q(f"set_interface('{target}', '|| -> (any)');")

        # Unknown targets / malformed names
        for target in (
            'no_such_proc',
            'NoSuchType.method',
            'Person.no_such_method',
            'Color.no_such_method',
        ):
            with self.subTest(target=target):
                with self.assertRaisesRegex(
                        LookupError,
                        r'interface `.*` not found'):
                    await q(f"set_interface('{target}', '|| -> (any)');")

        # Invalid interface signature string
        await q("new_procedure('bad_sig', || nil);")
        with self.assertRaisesRegex(
                BadDataError,
                r'closure is expecting exactly one statement'):
            await q("set_interface('bad_sig', 'not a valid signature');")

    async def test_set_wrap_interface(self, client: Client):
        q = client.query
        res = await q("""//ti
            set_type('Bar', {});
            set_type('Foo', {
                a: || {},
            });

            set_interface('Foo.a', '|this| -> (list<wrap<any:Bar>>)');
            interfaces({include_types: true});
        """)
        self.assertEqual(res['types'], {
            'Bar': {
                'fields': {},
                'kind': 'type',
                'methods': {},
                'name': 'Bar'},
            'Foo': {
                'fields': {},
                'kind': 'type',
                'methods': {'a': {
                    'kind': 'method',
                    'name': 'a',
                    'owner': 'Foo',
                    'params': [{
                        'name': 'this',
                        'type': 'Foo'
                    }],
                    'returns': 'list<wrap<any:Bar>>'
                }},
                'name': 'Foo'
            }
        })

    async def test_wpo_interface(self, client: Client):
        q = client.query
        res = await q("""//ti
        set_type('_Foo', {
            a: [{
                a: 'int',
            }],
        }, WPO);

        interfaces({include_wpo_types: true});
        """)
        self.assertEqual(res['wpo_types'],  {'_Foo': {
            'fields': {'a': '(list | nil)'},
            'kind': 'wpo_type',
            'methods': {},
            'name': '_Foo'}
        })


if __name__ == '__main__':
    run_test(TestTypeHint())
