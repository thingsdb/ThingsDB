#!/usr/bin/env python
import asyncio
from lib import run_test
from lib import default_test_setup
from lib.testbase import TestBase
from lib.client import get_client
from thingsdb.client import Client
from thingsdb.room import Room
from thingsdb.exceptions import AssertionError
from thingsdb.exceptions import LookupError
from thingsdb.exceptions import MaxQuotaError
from thingsdb.exceptions import NumArgumentsError
from thingsdb.exceptions import OperationError
from thingsdb.exceptions import OverflowError
from thingsdb.exceptions import SyntaxError
from thingsdb.exceptions import TypeError
from thingsdb.exceptions import ValueError


class TestAdvanced(TestBase):

    title = 'Test advanced, single node'

    @default_test_setup(num_nodes=1, seed=1, threshold_full_storage=10)
    async def async_run(self):

        self.node0.version()

        await self.node0.init_and_run()

        client = await get_client(self.node0)
        client.set_default_scope('//stuff')

        await self.run_tests(client)

        client.close()
        await client.wait_closed()

    async def test_qcache_recursion(self, client):
        with self.assertRaisesRegex(
                SyntaxError,
                'query syntax has reached the maximum recursion depth of 500'):
            await client.query(r"""//ti
                arr =
                    [[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[
                    [[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[
                    [[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[
                    [[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[
                    [[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[
                    [[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[
                    [[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[
                    [[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[
                    [[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[
                    [[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[
                    ]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]
                    ]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]
                    ]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]
                    ]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]
                    ]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]
                    ]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]
                    ]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]
                    ]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]
                    ]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]
                    ]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]];
            """)

        # The code below requires libcleri >=0.12.2, prior to this version,
        # libcleri woulld return with a recursion depth exception because the
        # depth was not decremented as should.
        res = await client.query(r"""//ti
            arr = [
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1];
        """)
        self.assertEqual(len(res), 532)

    async def test_extend_restrict(self, client):
        _res = await client.query(r"""//ti
            set_type('A', {arr: '[str]'});
        """)
        with self.assertRaisesRegex(
                TypeError,
                r'type `int` is not allowed in restricted array'):
            await client.query(r"""//ti
                a = A{};
                a.arr.extend(range(3));
            """)

    async def test_closure_scope(self, client):
        res = await client.query(r'''
            a = 1;
            (|| a = 2).call();
            a;  // should be 1, not 2 as the closure should have it's own scope
        ''')
        self.assertEqual(res, 1)

        with self.assertRaisesRegex(
                LookupError,
                r'variable `a` is undefined'):
            await client.query(r'''
                (|| a = 2).call();
                a;  // should be undefined
            ''')

    async def test_block_cleanup(self, client):
        with self.assertRaisesRegex(
                LookupError,
                r'variable `x` is undefined'):
            await client.query(r'''
                try((|| {
                    x = {};
                    x.x = x;
                    1 / 0;
                }).call());
                x;  // should error, x is defined outside this scope
            ''')

    async def test_scope_new(self, client):
        res = await client.query(r'''
            a = 1;
            {
                a = 2;
            };
            a;
        ''')
        self.assertEqual(res, 2)
        res = await client.query(r'''
            a = 1;
            (|| {
                a = 2;
            }).call();
            a;
        ''')
        self.assertEqual(res, 1)

    async def test_combined(self, client):
        self.assertIs(await client.query(r'''
            range(1).each(|i|
                (i || a = 1) &&
                (a += i)
            );
        '''), None)

        with self.assertRaisesRegex(
                LookupError,
                r'variable `a` is undefined'):
            await client.query(r'''
                range(2).each(|i|
                    (i || a = 1) &&
                    (a += i)
                );
            ''')

    async def test_unpack(self, client):
        res = await client.query(r'''
            set_type('T', {
                name: 'str',
                age: 'int',
            });

            .t = T{name: 'test', age: 7};
        ''')

        with self.assertRaisesRegex(
                ValueError,
                r'property `#` is reserved;'):
            await client.query(r'''
                val;
            ''', val=res)

    async def test_set_assign(self, client):
        res = await client.query(r'''
            t = {
                s: set({}, {})
            };

            s = t.s;
            s;
        ''')
        self.assertEqual(res, [{}, {}])

    async def test_adv_rename(self, client):
        await client.query(r'''
            set_type('A', {name: 'str'});
            set_enum('C', {RED: 'F00'});
            set_type('Prev', {
                a: 'A',
                b: 'A?',
                c: '[A]',
                d: '[A?]',
                e: '[A?]?',
                f: '{A}',
                g: '{A}?(ro)',
                h: 'C',
                i: 'C?',
                j: '[C]',
                k: '[C?]',
                l: '[C?]?',
                m: 'Prev?',
            });
        ''')

        await client.query(r'''
            rename_type('A', 'Name');
            rename_type('Prev', 'New');
            rename_enum('C', 'Color');
        ''')

        res = await client.query(r'''
            type_info('New');
        ''')

        self.assertEqual(res['fields'], [
            ['a', 'Name'],
            ['b', 'Name?'],
            ['c', '[Name]'],
            ['d', '[Name?]'],
            ['e', '[Name?]?'],
            ['f', '{Name}'],
            ['g', '{Name}?(ro)'],
            ['h', 'Color'],
            ['i', 'Color?'],
            ['j', '[Color]'],
            ['k', '[Color?]'],
            ['l', '[Color?]?'],
            ['m', 'New?']])

    async def test_set_type_create(self, client):
        with self.assertRaisesRegex(
                OperationError,
                r'function `set_type` can only be used on a type without '
                r'active instances; 1 active instance '
                r'of type `AA` has been found;'):
            await client.query(r'''
                new_type('AA');

                set_type('AA', {
                    a: 'int',
                }, {
                    .aa = AA{};
                    false
                });
            ''')

        with self.assertRaisesRegex(
                OperationError,
                r'invalid declaration for `a` on type `B`; '
                r'cannot assign type `A` while the type is in use;'):
            await client.query(r'''
                set_type('A', {
                    x: 'int',
                }, {
                    set_type('B', {
                        a: 'A'
                    }, true);
                    true;
                });
            ''')

        res = await client.query(r'''
            .del('aa');
            set_type('AA', {
                a: 'int',
            }, (||{
                aa = AA{};
                false
            }).call());
            AA{};
        ''')
        self.assertEqual(res, {'a': 0})

    async def test_filter_things(self, client):
        res = await client.query(r'''
            set_type('X', {b: 'int'});
            a = [X{b:1}, X{b:2}, X{b:3}];
            a = a.filter( |x| x.b > 1 );
            type_count('X');
        ''')
        self.assertEqual(res, 4)

    async def test_wpo(self, client):
        await client.query(r'''
            set_type('Person', {
                name: 'str',
                age: 'int',
            }, false);
            set_type('_Name', {
                name: 'str'
            }, true);
        ''')

        with self.assertRaisesRegex(
                TypeError,
                r'invalid declaration for `wrap` on type `Foo`; '
                r'when depending on a type in wrap-only mode, both types '
                r'must have wrap-only mode enabled; either add a `\?` to '
                r'make the dependency nillable or make `Foo` a wrap-only '
                r'type as well;'):
            await client.query(r'''
                set_type('Foo', {
                    wrap: '_Name',
                });
            ''')

        await client.query(r'''
            set_type('_Foo1', {
                wrap: '_Name',
            }, true);
        ''')

        await client.query(r'''
            set_type('_Foo2', {
                wrap: '_Name?',
            }, false);
        ''')

        with self.assertRaisesRegex(
                OperationError,
                r'type `_Foo1` is dependent on type `_Name` by field `wrap` '
                r'with `wrap-only` mode enabled'):
            await client.query(r'''
                mod_type('_Foo1', 'wpo', false);
            ''')

        with self.assertRaisesRegex(
                OperationError,
                r'type `_Foo2` is required by at least one other type '
                r'without having `wrap-only` mode enabled'):
            await client.query(r'''
                set_type('_Tmp2', {foo2: '_Foo2'});
                mod_type('_Foo2', 'wpo', true);
            ''')

        with self.assertRaisesRegex(
                TypeError,
                r'invalid declaration for `wrap` on type `_Foo2`; '
                r'when depending on a type in wrap-only mode, both types '
                r'must have wrap-only mode enabled; either add a `\?` to '
                r'make the dependency nillable or make `_Foo2` a wrap-only '
                r'type as well;'):
            await client.query(r'''
                mod_type('_Foo2', 'mod', 'wrap', '_Name', ||nil);
            ''')

        with self.assertRaisesRegex(
                TypeError,
                r'type `_Name` has wrap-only mode enabled'):
            await client.query(r''' n = _Name(); ''')

        with self.assertRaisesRegex(
                TypeError,
                r'type `_Name` has wrap-only mode enabled'):
            await client.query(r''' n = _Name{}; ''')

        with self.assertRaisesRegex(
                TypeError,
                r'type `_Name` has wrap-only mode enabled'):
            await client.query(r''' n = new('_Name'); ''')

        with self.assertRaisesRegex(
                OperationError,
                r'a type can only be changed to `wrap-only` mode without '
                r'having active instances; 1 active instance of '
                r'type `X` has been found;'):
            await client.query(r'''
                new_type('X');
                x = X{};
                mod_type('X', 'wpo', true);
            ''')

        with self.assertRaisesRegex(
                NumArgumentsError,
                r'function `mod_type` with task `add` takes at most 4 '
                r'arguments when used on a type with wrap-only mode enabled'):
            await client.query(r'''
                mod_type('_Foo1', 'add', 'x', 'int', ||1);
            ''')

        with self.assertRaisesRegex(
                NumArgumentsError,
                r'function `mod_type` with task `mod` takes at most 4 '
                r'arguments when used on a type with wrap-only mode enabled'):
            await client.query(r'''
                mod_type('_Foo1', 'mod', 'wrap', 'int', ||1);
            ''')

        await client.query(r'''
            set_type('_Foo3', {
                wrap: '_Foo3',
            }, true);
        ''')

        with self.assertRaisesRegex(
                OperationError,
                r'type `_Foo3` is dependent on self on field `wrap`; '
                r'make this field definition nillable before removing '
                r'wrap-only mode'):
            await client.query(r'''
                mod_type('_Foo3', 'wpo', false);
            ''')

    async def test_conditions(self, client):
        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `a` on type `Foo`; '
                r'expecting a `<` character after `int`'):
            await client.query(r'''
                set_type('Foo', {a: 'int>'});
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `a` on type `Foo`; '
                r'expecting a `<` character after `float`'):
            await client.query(r'''
                set_type('Foo', {a: 'float>'});
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `a` on type `Foo`; '
                r'additional info <..> can be applied to '
                r'`int`, `float`, `str`, `email`, `url` and `tel`;'):
            await client.query(r'''
                set_type('Foo', {a: 'uint<0:10>'});
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `a` on type `Foo`; '
                r'expecting a colon \(:\) after the minimum value '
                r'of the range;'):
            await client.query(r'''
                set_type('Foo', {a: 'float<>'});
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `a` on type `Foo`; '
                r'the minimum value for a string range must not be negative'):
            await client.query(r'''
                set_type('Foo', {a: 'str<-1:5>'});
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `a` on type `Foo`; '
                r'the minimum value for a string range must not be negative'):
            await client.query(r'''
                set_type('Foo', {a: 'utf8<-1:5>'});
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `a` on type `Foo`; '
                r'expecting the maximum value to be greater '
                r'than or equal to the minimum value;'):
            await client.query(r'''
                set_type('Foo', {a: 'int<-1: -5>'});
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `a` on type `Foo`; '
                r'expecting a colon \(:\) after the minimum value '
                r'of the range'):
            await client.query(r'''
                set_type('Foo', {a: 'int<1>'});
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `a` on type `Foo`; '
                r'expecting character `>` after `str<0:5`'):
            await client.query(r'''
                set_type('Foo', {a: 'str<0:5a>'});
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `a` on type `Foo`; '
                r'expecting character `>` after `str<0:5`'):
            await client.query(r'''
                set_type('Foo', {a: 'str<0:5a>'});
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `a` on type `Foo`; '
                r'not-a-number \(nan\) values are not allowed to '
                r'specify a range'):
            await client.query(r'''
                set_type('Foo', {a: 'float<nan:10>'});
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `a` on type `Foo`; '
                r'expecting the maximum value to be greater than or '
                r'equal to the minimum value'):
            await client.query(r'''
                set_type('Foo', {a: 'float<inf:-inf>'});
            ''')

        with self.assertRaisesRegex(
                OverflowError,
                r'integer overflow'):
            await client.query(r'''
                set_type('Foo', {a: 'int<0:9223372036854775808>'});
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `a` on type `Foo`; '
                r'the provided default value does not match the condition;'):
            await client.query(r'''
                set_type('Foo', {a: 'int<0:10:-5>'});
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `a` on type `Foo`; '
                r'the provided default value does not match the condition;'):
            await client.query(r'''
                set_type('Foo', {a: 'str<1:10:>'});
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `a` on type `Foo`; '
                r'the provided default value does not match the condition;'):
            await client.query(r'''
                set_type('Foo', {a: 'float<1.5:2.5:0>'});
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `a` on type `Foo`; '
                r'a non-nillable pattern requires a valid default value;'):
            await client.query(r'''
                set_type('Foo', {a: '/abc/'});
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `a` on type `Foo`; '
                r'a non-nillable pattern requires a valid default value;'):
            await client.query(r'''
                set_type('Foo', {a: '/abc/<def>'});
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r"cannot compile regular expression '/a\(bc/', "
                r"missing closing parenthesis"):
            await client.query(r'''
                set_type('Foo', {a: '/a(bc/'});
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `a` on type `Foo`; '
                r'nested pattern conditions are not allowed;'):
            await client.query(r'''
                set_type('Foo', {a: '[/abc/]'});
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `a` on type `Foo`; '
                r'pattern condition syntax is invalid;'):
            await client.query(r'''
                set_type('Foo', {a: '/abc'});
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `a` on type `Foo`; '
                r'pattern condition syntax is invalid;'):
            await client.query(r'''
                set_type('Foo', {a: '/abc/<'});
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `a` on type `Foo`; '
                r'pattern condition syntax is invalid;'):
            await client.query(r'''
                set_type('Foo', {a: '/abc/>'});
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `a` on type `Foo`; '
                r'nested value restrictions are not allowed;'):
            await client.query(r'''
                set_type('Foo', {a: '[int<0:10>]'});
            ''')

        with self.assertRaisesRegex(
                TypeError,
                r'invalid declaration for `a` on type `Foo`; '
                r'unknown type ` ` in declaration'):
            await client.query(r'''
                set_type('Foo', {a: '[ ]'});
            ''')

        res = await client.query(r'''
            set_type('Foo', {
                int_a: 'int<0:10>',
                int_b: 'int<1:10>',
                int_c: 'int<-5:-3>',
                int_d: 'int<-5:5>',
                int_e: 'int<0:10:5>',
                int_f: 'int<0:10:5>?',
                int_g: 'int<0:10>?',
                float_a: 'float<-1:1>',
                float_b: 'float<0.5:1.5>',
                float_c: 'float<0:1:0.5>',
                float_d: 'float<0:inf>',
                float_e: 'float<-5:5:0>?',
                float_f: 'float<-5:5>?',
                str_a: 'str<0:1>',
                str_b: 'str<1:1>',
                str_c: 'str<3:10>',
                str_d: 'str<0:10:unknown>',
                str_e: '/^(e|h|i|l|o)*$/',
                str_f: '/^(e|h|i|l|o)+$/?',
                str_g: '/^(e|h|i|l|o)+$/i?',
                str_h: '/^(e|h|i|l|o)+$/i<Hello>',
                str_i: '/^(e|h|i|l|o){2}$/i<Hi>',
                str_j: 'str<5:10:empty>?',
                str_k: 'str<5:5>?',
                utf8_a: 'utf8<0:1>',
                utf8_b: 'utf8<1:1>',
                utf8_c: 'utf8<3:10>',
                utf8_d: 'utf8<0:10:unknown>',
            });

            Foo();
        ''')

        self.assertEqual(res, {
            "int_a": 0,
            "int_b": 1,
            "int_c": -3,
            "int_d": 0,
            "int_e": 5,
            "int_f": 5,
            "int_g": None,
            "float_a": 0.0,
            "float_b": 0.5,
            "float_c": 0.5,
            "float_d": 0,
            "float_e": 0,
            "float_f": None,
            "str_a": "",
            "str_b": "-",
            "str_c": "---",
            "str_d": "unknown",
            "str_e": "",
            "str_f": None,
            "str_g": None,
            "str_h": "Hello",
            "str_i": "Hi",
            "str_j": "empty",
            "str_k": None,
            "utf8_a": "",
            "utf8_b": "-",
            "utf8_c": "---",
            "utf8_d": "unknown",
        })

        self.assertEqual(await client.query(r'''
                Foo{int_a: 0};
                Foo{int_a: 10};
                Foo{int_d: -5};
                Foo{int_d: 5};
                Foo{int_f: 5};
                Foo{int_f: nil};
                Foo{float_d: 3.14};
                Foo{float_d: inf };
                Foo{float_d: 42.0};
                Foo{float_e: -2.5};
                Foo{float_e: nil};
                Foo{str_a: ""};
                Foo{str_a: "a"};
                Foo{str_b: "b"};
                Foo{str_c: "abc"};
                Foo{str_c: "abcdefghij"};
                Foo{str_e: ""};
                Foo{str_e: "hello"};
                Foo{str_e: "hi"};
                Foo{str_f: nil};
                Foo{str_g: "HeLLo"};
                Foo{str_i: "He"};
                Foo{str_k: nil};
                Foo{str_k: "found"};
                42;  // reached the end
        '''), 42)

        with self.assertRaisesRegex(
                ValueError,
                r'mismatch in type `Foo`; '
                r'property `int_a` requires an integer value between '
                r'0 and 10 \(both inclusive\)'):
            await client.query(r'''
                Foo{int_a: -1};
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'mismatch in type `Foo`; '
                r'property `int_a` requires an integer value between '
                r'0 and 10 \(both inclusive\)'):
            await client.query(r'''
                Foo{int_a: 11};
            ''')

        with self.assertRaisesRegex(
                TypeError,
                r'mismatch in type `Foo`; '
                r'type `float` is invalid for property `int_a` with '
                r'definition `int<0:10>'):
            await client.query(r'''
                Foo{int_a: 5.5};
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'mismatch in type `Foo`; '
                r'property `float_d` requires a float value between '
                r'0.000000 and inf \(both inclusive\)'):
            await client.query(r'''
                Foo{float_d: -1.0};
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'mismatch in type `Foo`; '
                r'property `float_d` requires a float value between '
                r'0.000000 and inf \(both inclusive\)'):
            await client.query(r'''
                Foo{float_d: -inf };
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'mismatch in type `Foo`; '
                r'property `float_d` requires a float value between '
                r'0.000000 and inf but got nan \(not a number\)'):
            await client.query(r'''
                Foo{float_d: -nan };
            ''')

        with self.assertRaisesRegex(
                TypeError,
                r'mismatch in type `Foo`; '
                r'type `str` is invalid for property `float_d` with '
                r'definition `float<0:inf>'):
            await client.query(r'''
                Foo{float_d: 'pi'};
            ''')

        with self.assertRaisesRegex(
                TypeError,
                r'mismatch in type `Foo`; '
                r'type `nil` is invalid for property `float_d` with '
                r'definition `float<0:inf>'):
            await client.query(r'''
                Foo{float_d: nil};
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'mismatch in type `Foo`; '
                r'property `str_b` requires a string with a length '
                r'of 1'):
            await client.query(r'''
                Foo{str_b: ""};
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'mismatch in type `Foo`; '
                r'property `str_c` requires a string with a length '
                r'between 3 and 10 \(both inclusive\)'):
            await client.query(r'''
                Foo{str_c: "xx"};
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'mismatch in type `Foo`; '
                r'property `str_k` requires a string with a length '
                r'of 5'):
            await client.query(r'''
                Foo{str_k: "ABCDEF"};
            ''')

        with self.assertRaisesRegex(
                TypeError,
                r'type `nil` is invalid for property `str_e` with '
                r'definition `/\(e|h|i|l|o\)\*/`'):
            await client.query(r'''
                Foo{str_e: nil};
            ''')
        with self.assertRaisesRegex(
                ValueError,
                r'property `str_f` has a requirement to match '
                r'pattern /\(e|h|i|l|o\)\+/"'):
            await client.query(r'''
                Foo{str_f: ""};
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'mismatch in type `Foo`; '
                r'property `str_f` has a requirement to match '
                r'pattern /^\(e|h|i|l|o\)\+$'):
            await client.query(r'''
                Foo{str_f: "HDello"};
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'mismatch in type `Foo`; '
                r'property `str_i` has a requirement to match '
                r'pattern /^\(e|h|i|l|o\){2}$/i'):
            await client.query(r'''
                Foo{str_i: ""};
            ''')

        with self.assertRaisesRegex(
                ValueError,
                r'mismatch in type `Foo`; '
                r'property `str_i` has a requirement to match '
                r'pattern /^\(e|h|i|l|o\){2}$/i'):
            await client.query(r'''
                Foo{str_i: "Hello"};
            ''')

        res = await client.query(r'''
            set_type('Int_a1', { int_a: 'int' });
            set_type('Int_a2', { int_a: 'int<0:10>' });
            set_type('Int_a3', { int_a: 'int<-1:11>' });
            set_type('Int_a4', { int_a: 'int<0:9>' });
            set_type('Int_a5', { int_a: 'int<1:10>' });
            set_type('Int_a6', { int_a: 'float<0:10>' });
            f = Foo{};
            [
                f.wrap('Int_a1'),
                f.wrap('Int_a2'),
                f.wrap('Int_a3'),
                f.wrap('Int_a4'),
                f.wrap('Int_a5'),
                f.wrap('Int_a6'),
            ]
        ''')

        self.assertEqual(res, [
            {"int_a": 0},
            {"int_a": 0},
            {"int_a": 0},
            {},
            {},
            {},
        ])

        res = await client.query(r'''
            set_type('Float_a1', { float_a: 'float' });
            set_type('Float_a2', { float_a: 'float<-1:1>' });
            set_type('Float_a3', { float_a: 'float<-2:2>' });
            set_type('Float_a4', { float_a: 'float<-1:0.5>' });
            set_type('Float_a5', { float_a: 'float<-0.5:1>' });
            set_type('Float_a6', { float_a: 'int<0:10>' });
            f = Foo{};
            [
                f.wrap('Float_a1'),
                f.wrap('Float_a2'),
                f.wrap('Float_a3'),
                f.wrap('Float_a4'),
                f.wrap('Float_a5'),
                f.wrap('Float_a6'),
            ]
        ''')

        self.assertEqual(res, [
            {"float_a": 0.0},
            {"float_a": 0.0},
            {"float_a": 0.0},
            {},
            {},
            {},
        ])

        res = await client.query(r'''
            set_type('Str_c1', { str_c: 'str' });
            set_type('Str_c2', { str_c: 'str<3:10>' });
            set_type('Str_c3', { str_c: 'str<0:10>' });
            set_type('Str_c4', { str_c: 'str<4:10>' });
            set_type('Str_c5', { str_c: 'str<3:9>' });
            set_type('Str_c6', { str_c: '/.*/' });
            set_type('Str_h1', { str_h: '/^(e|h|i|l|o)+$/i<Hi>' });
            set_type('Str_h2', { str_h: '/^(e|h|i|l|o)+$/i?' });
            set_type('Str_h3', { str_h: '/^(e|h|i|l|o)+$/<hello>' });
            set_type('Str_h4', { str_h: '/.*/' });
            f = Foo{};
            [
                f.wrap('Str_c1'),
                f.wrap('Str_c2'),
                f.wrap('Str_c3'),
                f.wrap('Str_c4'),
                f.wrap('Str_c5'),
                f.wrap('Str_c6'),
                f.wrap('Str_h1'),
                f.wrap('Str_h2'),
                f.wrap('Str_h3'),
                f.wrap('Str_h4'),
            ]
        ''')

        self.assertEqual(res, [
            {"str_c": "---"},
            {"str_c": "---"},
            {"str_c": "---"},
            {},
            {},
            {},
            {"str_h": "Hello"},
            {"str_h": "Hello"},
            {},
            {},
        ])

    async def test_any_set(self, client):
        self.assertEqual(await client.query(r'''
            set_type('Foo', {a: 'any'});
            f = Foo{a: set()};
            f.a.add({name: 'Iris'});
            42;  // reached the end
        '''), 42)

    async def test_adv_definition(self, client):
        with self.assertRaisesRegex(
                TypeError,
                r'invalid declaration for `s` on type `Foo`; '
                r'type `set` cannot contain a nillable type'):
            await client.query(r'''
                set_type('Foo', {s: '{thing?}'});
            ''')

        with self.assertRaisesRegex(
                TypeError,
                r'invalid declaration for `s` on type `Foo`; '
                r'type `set` cannot contain type `int'):
            await client.query(r'''
                set_type('Foo', {s: '{int}'});
            ''')

        with self.assertRaisesRegex(
                TypeError,
                r'invalid declaration for `s` on type `Foo`; '
                r'type `set` cannot contain a nillable type'):
            await client.query(r'''
                new_type('A');
                set_type('Foo', {s: '{A?}'});
            ''')

        self.assertEqual(await client.query(r'''
            set_type('Foo', {s: '{thing}'});
            f = Foo{};
            f.s.add(Foo{});
            42;
        '''), 42)

    async def test_query_gc(self, client):
        self.assertEqual(await client.query(r'''
            x = {};
            x.x = x;
            x = 5;
        '''), 5)

        self.assertEqual(await client.query(r'''
            x = {};
            x.y = {};
            x.y.y = x.y;
            x.set('y', 5);
        '''), 5)

        self.assertEqual(await client.query(r'''
            x = [{}];
            x[0].x = x[0];
            x.pop();
        '''), {"x": {}})

        self.assertEqual(await client.query(r'''
            {
                x = [{}];
                x[0].x = x[0];
                x.pop();
            };
        '''), {"x": {}})

        self.assertEqual(await client.query(r'''
            {
                x = [{}];
                x[0].x = x[0];
                x.pop();
            };
            5;
        '''), 5)

        self.assertEqual(await client.query(r'''
            {
                {
                    x = [{}];
                    x[0].x = x[0];
                    x.pop();
                };
                5;
            }
        '''), 5)

        self.assertIs(await client.query(r'''
            !!({
                x = [{}];
                bool(x[0].x = x[0]);
                x.pop()
            });
        '''), True)

        self.assertIs(await client.query(r'''
            {
                x = [{}];
                bool(x[0].x = x[0]);
                x.pop()
            } && true;
        '''), True)

        self.assertIs(await client.query(r'''
            ({
                x = [{}];
                bool(x[0].x = x[0]);
                x.pop()
            }).id();
        '''), None)

        self.assertEqual(await client.query(r'''
            x = {
                y: {}
            };
            x.y.x = x;
            x.y.z = {};
            x.y.z.z = x.y.z;
            x.y.z.arr = [x, x.y, x.y.z];
            5;
        '''), 5)

        self.assertEqual(await client.query(r'''
            x = {};
            x.  y = {};
            x.y.y = x.y;
            {x.del('y')};
            5;
        '''), 5)

    async def test_mod_type_mod_advanced2(self, client):
        with self.assertRaisesRegex(
                OperationError,
                r'field `chat` on type `Room` is modified but at least one '
                r'instance got an inappropriate value from the migration '
                r'callback; to be compliant, ThingsDB has used the default '
                r'value for this instance; callback response: mismatch in '
                r'type `Room`; type `int` is invalid for property `chat` with '
                r'definition `Room\?`'):
            await client.query(r'''
                set_type('Chat', {
                    messages: '[str]'
                });

                set_type('Room', {
                    name: 'str',
                    chat: 'str'
                });

                .room_a = Room{name: 'room A'};
                .room_b = Room{name: 'room B'};

                mod_type('Room', 'mod', 'chat', 'Room?', |room| {
                    // Here, we can create "Room" since chat allows "any"
                    // value at this point. However, new rooms must be modified
                    // accordinly afterwards
                    Room{name: `sub{room.name}`, chat: 123};
                });
            ''')

        msg = await client.query('.room_a.chat.name;')
        self.assertEqual(msg, 'subroom A')

        msg = await client.query('.room_b.chat.name;')
        self.assertEqual(msg, 'subroom B')

        self.assertIs(await client.query('.room_a.chat.chat;'), None)
        self.assertIs(await client.query('.room_b.chat.chat;'), None)

    async def test_type_count(self, client):
        res = await client.query(r'''
            new_type("X");
            set_type("X", {other: 'X?'});

            x = X{};
            a = [X{}];
            s = set(X{});
            y = X{};
            y.other = X{};
            t = {
                x: X{},
                a: [X{}]
            };

            .x = X{};
            .a = [X{}];
            .s = set(X{});
            .y = X{};
            .y.other = X{};

            type_count('X');
        ''')
        self.assertEqual(res, 12)

        res = await client.query(r'''
            new_type("Y");
            set_type("Y", {other: 'Y?'});

            y = Y{};
            y.other = y;

            r = {};
            r.r = r;
            x = {
                y: y,
                r: r
            };

            type_count('Y');
        ''')
        self.assertEqual(res, 1)

    async def test_mod_to_any(self, client):
        res = await client.query('''
            set_type('X', {
                arr: '[int]'
            });
            .x = X{};

            mod_type('X', 'mod', 'arr', 'any');

            .x.arr.push('Hello!');
            .x.arr.len();
        ''')
        self.assertEqual(res, 1)

    async def test_mod_del_in_use(self, client):
        with self.assertRaisesRegex(
                OperationError,
                r'cannot change type `X` while one of the '
                r'instances is in use'):
            _res = await client.query('''
                set_type('X', {
                    a: 'int',
                    b: 'int',
                    c: 'int'
                });
                .x = X{};
                i = 0;
                .x.map(|k, v| {
                    if (i == 0) mod_type('X', 'del', 'c');
                    i += 1;
                });
            ''')

    async def test_new(self, client):
        res = await client.query('''
            set_type('Count', {
                arr: '[int]'
            });

            x = {arr: [1, 2, 3]};

            c = new('Count', x);
            c.arr.push(4);
            x.arr;
        ''')
        self.assertEqual(res, [1, 2, 3])

    async def test_reuse_var(self, client):
        res = await client.query('''
            x = true;
            count = refs(true);
            x = false;
            assert (refs(true) < count);
        ''')
        self.assertIs(res, None)

    async def test_array_arg(self, client):
        res = await client.query('''
            new_procedure('add', |arr, v| arr.push(v));
            .arr = range(3);
            run('add', .arr, 3);
            .arr;
        ''')
        self.assertEqual(res, list(range(4)))

        res = await client.query('''
            .arr = range(5);
            (|arr, v| arr.push(v)).call(.arr, 5);
            .arr;
        ''')
        self.assertEqual(res, list(range(6)))

    async def test_type_mod(self, client):
        await client.query('''
            set_type("A", {b: 'str'});
            set_type("B", {a: 'A'});
            set_type("X", {arr: '[str]'});
            .x = X{arr: []};
        ''')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `b` on type `A`; '
                r'missing `\?` after declaration `B`; '
                r'circular dependencies must be nillable at least '
                r'at one point in the chain'):
            await client.query('''
                mod_type('A', 'mod', 'b', 'B');
            ''')

        await client.query('''
            mod_type('A', 'mod', 'b', 'B?', ||nil);
        ''')

        with self.assertRaisesRegex(
                OperationError,
                r'type `B` is used by at least one other type'):
            await client.query('''
                del_type('B');
            ''')

        self.assertEqual(
            await client.query('''
                a = X{arr:[]};
                mod_type('X', 'mod', 'arr', '[str?]');
                a.arr.push(nil);
                a.arr;
            '''),
            [None])

        await client.query('''
            .x.arr.push(nil);
        ''')

    async def test_events(self, client):
        await self.assertChange(client, r'''
            .arr = range(3);
        ''')
        await self.assertChange(client, r'''
            thing(.id()).arr.push(3);
        ''')
        await self.assertChange(client, r'''
            .get('arr').push(4);
        ''')
        await self.assertChange(client, r'''
            thing(.id()).set('a', []);
        ''')

    async def test_no_events(self, client):
        await self.assertNoChange(client, r'''
            arr = range(3);
        ''')
        await self.assertNoChange(client, r'''
            range(3).push(4);
        ''')

    async def test_make(self, client):
        await client.query('''
            new_procedure('create_host', |
                    env_id, name, address, probes,
                    labels, description
                | {
                env = thing(env_id);
                host = {
                    parent: env,
                    name: name,
                    address: address,
                    probes: probes,
                    labels: set(labels.map(|l| thing(l))),
                    description: description,
                };
                env.hosts.add(host);
                labels.map(|l| thing(l)._hosts.add(host));
                host.id();
            });
            new_procedure('add_container', |env_id, name| {
                env = thing(env_id);
                container = {
                    parent: env,
                    name: name,
                    children: set(),
                    users: set(),
                    hosts: set(),
                    labels: set(),
                    conditions: set(),
                };
                env.children.add(container);
                container.id();
            });
            .root = {
                name: 'a',
                parent: nil,
                children: set(),
                users: set(),
                hosts: set(),
                labels: set(),
                conditions: set()
            };
        ''')
        root = await client.query('.root.id()')
        self.assertGreater(root, 0)
        self.assertIsInstance(root, int)
        self.assertNotEqual(root, None)

        a = await client.run('add_container', root, 'a')
        self.assertGreater(a, root)

        b = await client.run('add_container', a, 'b')
        self.assertGreater(b, a)

        host_a = await client.run(
            'create_host',
            root, 'name', '127.0.0.1', [], [], '')
        self.assertGreater(host_a, b)

        host_b = await client.run(
            'create_host',
            root, 'name', '127.0.0.1', [], [], '')
        self.assertGreater(host_b, host_a)

    async def test_issue_90(self, client):
        name = await client.query(r'''
            set_type('P', {name: 'str?'});
            .person = P{name: 'Iris'};

            mod_type('P', 'mod', 'name', 'str<3:25>?', |p| p.name);
            .person.name = 'Cato';
        ''')
        self.assertEqual(name, 'Cato')

        name = await client.query(r'''
            try(mod_type('P', 'mod', 'name', 'str<6:25>?', |p| p.name));
            .person.name;
        ''')
        self.assertIs(name, None)

    async def test_issue_91(self, client):
        res = await client.query(r'''
            set_type('P', {
                name: 'str'
            });

            set_type('A', {
                reports: '{P}'
            });

            .list = [
                A{reports: set()},
                A{reports: set(P{name: 'p1a'}, P{name: 'p1b'})},
                A{reports: set(
                    P{name: 'p2a'},
                    P{name: 'p2b'},
                    P{name: 'p2c'})},
            ];

            try(mod_type('A', 'mod', 'reports', '[]', |x| x.reports));

            .list[0].reports.push(P{name: 'p0a'});
            .list[1].reports.push(P{name: 'p1c'}, P{name: 'p1d'});

            try(mod_type(
                'A',
                'mod',
                'reports',
                '[]',
                |x| x.reports.map(|p|p)));

            .list.map(|a| {
                a.reports.map(|p| p.name);
            });
        ''')
        self.assertEqual(res, [["p0a"], ["p1c", "p1d"], []])
        self.assertEqual(await client.query('type_count("P");'), 3)

    async def test_ref_count_mod(self, client):
        res = await client.query(r'''
            set_type('P', {
                name: 'str'
            });

            set_type('A', {
                reports: '{P}'
            });

            .list = [
                A{reports: set()},
                A{reports: set(P{name: 'p1a'}, P{name: 'p1b'})},
                A{reports: set(
                    P{name: 'p2a'},
                    P{name: 'p2b'},
                    P{name: 'p2c'})},
            ];

            .store = .list[1].reports;

            try(mod_type('A', 'mod', 'reports', '[]', |x| x.reports));

            .list[1].reports.push(P{name: 'p0a'});
            .store.map(|p| p.name).sort();
        ''')
        self.assertEqual(res, ['p1a', 'p1b'])
        self.assertEqual(await client.query('type_count("P");'), 3)

    async def test_order_types(self, client):
        res = await client.query(r'''
            new_type('Bike');
            new_type('Mtb');
            new_type('Banana');
            new_type('Bal');
            new_type('Atb');
            new_type('Bacteria');
            types_info();
        ''')
        names = [t['name'] for t in res]
        self.assertEqual(
            names,
            ['Atb', 'Bacteria', 'Bal', 'Banana', 'Bike', 'Mtb']
        )

    async def test_order_procedures(self, client):
        res = await client.query(r'''
            new_procedure('bike', ||nil);
            new_procedure('mtb', ||nil);
            new_procedure('banana', ||nil);
            new_procedure('bal', ||nil);
            new_procedure('atb', ||nil);
            new_procedure('bacteria', ||nil);
            procedures_info();
        ''')
        names = [p['name'] for p in res]
        self.assertEqual(
            names,
            ['atb', 'bacteria', 'bal', 'banana', 'bike', 'mtb']
        )

    async def test_order_enums(self, client):
        res = await client.query(r'''
            set_enum('Bike', {X:0});
            set_enum('Mtb', {X:0});
            set_enum('Banana', {X:0});
            set_enum('Bal', {X:0});
            set_enum('Atb', {X:0});
            set_enum('Bacteria', {X:0});
            enums_info();
        ''')
        names = [e['name'] for e in res]
        self.assertEqual(
            names,
            ['Atb', 'Bacteria', 'Bal', 'Banana', 'Bike', 'Mtb']
        )

    async def test_copy_set_to_list(self, client):
        res = await client.query(r'''
            set_type('P', {name: 'str'});
            set_type('T', {
                s: '{P}',
                a: '[P]',
            });

            p = P{name: 'Iris'};
            t = T{s: set(p), a: [p]};

            list = list(t.s);
            list.push(123);  // list should not be restricted

            set = set(t.a);
            set.add({});  // set should nog be restricted

            [list.len(), set.len()];
        ''')
        self.assertEqual(res, [2, 2])

        res = await client.query(r'''
            list = [];
            set = set(P{}, P{});
            list.push(set);
            assert( is_tuple(list[0]) );
            list;

        ''')
        self.assertEqual(res, [[{"name": ""}, {"name": ""}]])

    async def test_thing_id_closure(self, client):
        res = await client.query(r'''
            .x = || {
                thing(3);
            };
            assert (is_closure(.x) );
        ''')
        self.assertIs(res, None)

    async def test_assign_in_def(self, client):
        res = await client.query(r'''
            str(|| x+=1);
        ''')
        self.assertEqual(res, '|| x += 1')

        res = await client.query(r'''
            str(|| .x += 1);
        ''')
        self.assertEqual(res, '|| .x += 1')

        res = await client.query(r'''
            || x[0]+=1;
        ''')
        self.assertEqual(res, '|| x[0]+=1')  # unbound closure

        res = await client.query(r'''
            .closure = || x[0]+=1;
            .closure;
        ''')
        self.assertEqual(res, '||x[0]+=1')  # bound closure

        res = await client.query(r'''
            str(.closure);
        ''')
        self.assertEqual(res, '|| x[0] += 1')  # formatted closure

    async def test_export(self, client):
        self.maxDiff = 1900
        script = r"""
try(commit('Source: collection `stuff`'));

new_type('Friend');
new_type('Person');
new_type('Root');
new_type('W', WPO|HID);
new_type('WW', HID);

set_enum('B', {
  A: base64_decode('YUFh'),
  B: base64_decode('YkJi'),
  C: base64_decode('Y0Nj'),
});
set_enum('Colors', {
  RED: '#f00',
  GREEN: '#0f0',
  BLUE: '#00f',
  repr: |this| `{this.name()}={this.value()}`,
});
set_enum('Math', {
  PI: 3.140000,
  E: 2.718000,
});
set_enum('Obj', {
  A: {},
  B: {},
});
set_enum('Str', {
  sq: "Hi 'Iris'!",
  dq: 'Hi "Cato"!',
  bq: 'Hi ''"Tess"''!',
});

set_type('Friend', {
  person: 'Person',
  friend: 'Person',
});
set_type('Person', {
  name: 'str',
  age: 'int',
  upper: |this| this.name..upper(),
  set_name: |this, name| this.set('name', name)!,
});
set_type('Root', {
  id: '#',
  friends: '?&{Friend}?',
});
set_type('W', {
  arr: [{
    w: '?W?(ro)',
  }],
  obj: {
    obj: {
      x: 'int',
    },
    func: |this| {
      this.obj.x + 42;
    },
  },
});



mod_enum('Obj', 'mod', 'A', Person{
  name: 'Iris',
  age: 12,
});
mod_enum('Obj', 'mod', 'B', {
  arr: [
    1,
    2,
  ],
  st: 'my string',
  room: room() /* WARN: not exported */,
  se: set(
    {
      x: 42,
    },
  ),
  c: |a, b| a + b,
  float: 3.140000,
  u: uuid('01a08b43-4abd-7529-82a2-9ae352b2f10f'),
  tpl: template('Hello { name }!'),
  d: dict([
    [uuid('01a08b43-4abd-7529-82a2-9ae352b2f10f'), 0],
    [0, 1],
    ['a', 2],
  ]),
});


new_func('more', |a, b| {
  .answers.push(a * b);
  .answers[-1];
});
new_func('multiply', |a, b| a * b);

new_procedure('more', |a, b| {
  .answers.push(a * b);
  .answers[-1];
});
new_procedure('multiply', |a, b| a * b);


.to_type('Root');

'DONE';
""".lstrip().replace('  ', '\t')
        await client.query(script)
        res = await client.query('export();')
        self.assertEqual(res, script)

    async def test_with_cache_one(self, client):
        await client.query(r'''
            set_type('Check', {
                name: 'str',
            });
            new_procedure('new_check', |name| {
                check = Check{
                    name: name,
                };
                .checks.push(check);
                check.id();
            });
            .checks = [];
            run('new_check', 'test');
        ''')

    async def test_with_cache_two(self, client):
        await client.query(r'''
            set_type('Check', {
                name: 'str',
            });
            new_procedure('new_check', |name| {
                check = Check{
                    name: name,
                };
                .checks.push(check);
                check.id();
            });
            .checks = [];
            run('new_check', 'test');
        ''')

    async def test_type_set(self, client):
        await client.query(r'''
            new_type('A');
            set_type('A', {
                aa: '{A}'
            });
        ''')

        await client.query(r'''
            a1 = A{};
            try(a1.aa |= set({}, {}));
            assert (a1.aa.len() == 0);
        ''')

    async def test_ren_after_mod(self, client):
        res = await client.query(r'''
            set_type('A', {m: ||nil});
            mod_type('A', 'mod', 'm', ||0);
            mod_type('A', 'ren', 'm', 'f');
            type_info('A');
        ''')
        methods = res['methods']
        self.assertIn('f', methods)
        self.assertNotIn('m', methods)
        self.assertEqual(len(methods), 1)

    async def test_mod_with_restric_199(self, client):
        # bug #199
        res = await client.query(r"""//ti
            set_type('Test', {i: 'pint'});
            mod_type('Test', 'mod', 'i', 'int<0:200>', || 0);
            Test{};
        """)
        self.assertEqual(res, {"i": 0})

    async def test_mod_with_restrict_200(self, client):
        # bug #200
        with self.assertRaisesRegex(
                OperationError,
                r'cannot apply type declaration `int<0:200>` to `i` on '
                r'type `Test` without a closure to migrate existing '
                r'instances'):
            await client.query(r"""//ti
                set_type('Test', {i: 'pint'});
                mod_type('Test', 'mod', 'i', 'int<0:200>');
            """)

        res = await client.query(r"""//ti
            Test{};
        """)
        self.assertEqual(res, {"i": 1})
        # The above should not introduce a memory leak.

    async def test_fail_relations(self, client):
        # bug #203
        await client.query(r"""//ti
            new_type("A");
            new_type("B");
            set_type("A", {
                b: 'B?',
                bb: '{B}',
                c: 'B?',
                name: 'str'
            });
            set_type("B", {
                a: 'A?',
                aa: '{A}',
                cc: '{A}',
                name: 'str'
            });
            mod_type('A', 'rel', 'b', 'a');
            mod_type('A', 'rel', 'bb', 'aa');
            mod_type('A', 'rel', 'c', 'cc');
        """)

        res = await client.query(r"""//ti
            a = A{name: 'mr A'};
            try(b = B{
                a: a,
                name: 123
            });
            a.b;
        """)

        self.assertEqual(res, None)

        res = await client.query(r"""//ti
            a = A{name: 'mr A'};
            try(b = B{
                aa: set(a),
                name: 123
            });
            a.bb;
        """)
        self.assertEqual(res, [])

        res = await client.query(r"""//ti
            a = A{name: 'mr A'};
            try(b = B{
                cc: set(a),
                name: 123
            });
            a.c;
        """)
        self.assertEqual(res, None)

        res = await client.query(r"""//ti
            b = B{name: 'mr B'};
            try(a = A{
                c: b,
                name: 123
            });
            b.cc;
        """)
        self.assertEqual(res, [])

        res = await client.query(r"""//ti
            a = A{name: 'mr A'};
            .x = new('B');
            .x.a = a;
            .x.aa = set(a);
            .x.cc = set(a);
            .x.name = 'mr X';

            .b = new('B');
            .b.a = a;
            .b.aa = set(a);
            .b.cc = set(a);
            .b.a = nil;
            .b.aa = set();
            .b.cc = set();

            [a.b, a.bb.len(), a.c, .x.a, .x.aa.len(), .x.cc];
        """)
        self.assertEqual(res, [None, 1, None, None, 1, []])

        with self.assertRaisesRegex(
                TypeError,
                r"mismatch in type `A` on property `b`; "
                r"relations must be created using a property on a "
                r"stored thing \(a thing with an Id\)"):
            res = await client.query(r"""//ti
                b = B{name: 'mr B'};
                x = A({
                    b: b,
                    bb: set(b),
                    c: b,
                    name: 'mr X'
                });
                try(x.assign({
                    name: 'spy',
                    b: nil
                }));
                x.name;
            """)

    async def test_closure_as_type_val(self, client):
        # bug #202
        id = await client.query("""//ti
            set_type('Test', {
                func: 'any'
            });
            .test = Test{func: |x| .x = x};
            .test.id();
        """)

        with self.assertRaisesRegex(
                OperationError,
                r"closures with side effects require a change but none is "
                r"created; use `wse\(...\)` or append `!` to "
                r"enforce a change;"):
            await client.query(f"""//ti
                thing({id}).func(123); // requires a change
            """)

        res = await client.query(f"""//ti
            wse(); thing({id}).func(123);
        """)
        self.assertEqual(res, 123)

        # Alternative wse(..) syntax, issue #463, pr #464
        res = await client.query(f"""//ti
            thing({id}).func(123)!;
        """)
        self.assertEqual(res, 123)

    async def test_future_or_wrap_ano_to_type(self, client):
        await client.query(r"""//ti
            set_type('A', {x: 'any'});
        """)

        with self.assertRaisesRegex(
                TypeError,
                r'mismatch in type `A`; property `x` allows `any` type with '
                r'the exception of the `future` and `module` type'):
            await client.query("""//ti
                A{
                    x: future(||nil)
                };
            """)

    async def test_in_use_on_dict_242(self, client):
        # bug #242
        await client.query(".set('non name key', nil);")
        with self.assertRaisesRegex(
                OperationError,
                r'cannot change or remove property `arr` on `#\d+` while '
                r'the `list` is in use'):
            await client.query(r"""//ti
                .arr = ['a', 'b'];
                .arr.push({
                    .del('arr');
                    'c';
                })
            """)

    async def test_in_use_on_dict_243(self, client):
        # bug #243
        res = await client.query(r"""//ti
            new_type('A');
            t = [A{}.wrap()];
            .list = [];
            .list.push(t);
            // should return an Id
            .list[0][0].unwrap().id();
        """)
        self.assertIsInstance(res, int)

    async def test_index_name(self, client):
        # bug #252
        res = await client.query(r"""//ti
            {xxx: ''}.keys()[0][1];
        """)
        self.assertEqual(res, 'x')
        res = await client.query(r"""//ti
            {abcdefghij: ''}.keys()[0][2:8:2];
        """)
        self.assertEqual(res, 'ceg')

    async def test_slice_bytes(self, client):
        # feature #251
        res = await client.query(r"""//ti
            bytes('abc')[1];
        """)
        self.assertEqual(res, b'b')
        res = await client.query(r"""//ti
            bytes('abcdefghij')[2:8:2];
        """)
        self.assertEqual(res, b'ceg')

    async def test_replace_rev_large(self, client):
        # bug #253
        s = 'x'*17000
        res = await client.query(r"""//ti
            s.replace('z', ||nil, -1);
        """, s=s)
        self.assertEqual(s, res)

    async def test_loop_gc(self, client):
        _res = await client.query(r"""//ti
            for (x in range(10)) {
                x = {};
                x.me = x;
            };
        """)
        # bug #259
        _res = await client.query(r"""//ti
            range(10).sort(|a, b| {
                a = {};  // overwrite the closure argument
                a.me = a;  // create a self reference
                1;
            });
        """)

    async def test_convert_to_thing(self, client):
        # bug #277
        res = await client.query(r"""//ti
            set_type('Root', {
                name: 'str'
            });
            .to_type('Root');
        """)
        res = await client.query(r"""//ti
            del_type('Root');
            .x = 123;  // should work as type Root is removed
                       // thus the collection must be a thing again.
            'OK';
        """)
        self.assertEqual(res, 'OK')

    async def test_self_ref_max(self, client):
        await client.query(r"""//ti
            set_type('A', {});
        """)
        for x in range(255):
            await client.query(r"""//ti
                mod_type('A', 'add', prop, 'A?');
            """, prop=f'p{x}')

        with self.assertRaisesRegex(
                MaxQuotaError,
                r'invalid declaration for `too_much` on type `A`; '
                r'maximum number of self references has been reached'):
            await client.query(r"""//ti
                mod_type('A', 'add', prop, 'A?');
            """, prop='too_much')

    async def test_ren_type_typed(self, client):
        # bug #292 (rename with a restricted type)
        # pr #460 (added dict type)
        await client.query(r"""//ti
            new_type('A', WPO);
            new_type('B');
            new_type('C');
            new_type('D');

            set_type('A', {
                a: 'A?',
                b: 'B',
                da: '&^dict<uuid:A>(ro)',
                db: 'dict<any:B>?',
                dc: 'dict<str:C?>',
                dd: 'dict<int:D?>?',
                ta: 'thing<A>',
                tb: 'thing<B>?',
                tc: 'thing<C?>',
                td: 'thing<D?>?',
                la: '[A]',
                lb: '[B]?',
                lc: '[C?]',
                ld: '[D?]?',
                ra: 'A?(ro)',
                rb: 'A(ro)',
                sa: '{A}',
                sb: '{B}?',
                sc: '{B}(ro)',
                na: [{
                    a: '&+A?(ro)'
                }],
                nt: {
                    t: {
                        a: '&-A?',
                    }
                },
            });
        """)

        aa = await client.query(r"""//ti
            set_type('W', {
                name: 'any',
                fields: '+any'
            });
            rename_type('A', 'AA');
            rename_type('B', 'BB');
            rename_type('C', 'CC');
            rename_type('D', 'DD');
            type_info('AA').load().wrap('W');
        """)
        self.maxDiff = 1000
        self.assertEqual(aa, {
            "fields": [
                [
                    "a",
                    "AA?"
                ],
                [
                    "b",
                    "BB"
                ],
                [
                    "da",
                    "&^dict<uuid:AA>(ro)"
                ],
                [
                    "db",
                    "dict<any:BB>?"
                ],
                [
                    "dc",
                    "dict<str:CC?>"
                ],
                [
                    "dd",
                    "dict<int:DD?>?"
                ],
                [
                    "ta",
                    "thing<AA>"
                ],
                [
                    "tb",
                    "thing<BB>?"
                ],
                [
                    "tc",
                    "thing<CC?>"
                ],
                [
                    "td",
                    "thing<DD?>?"
                ],
                [
                    "la",
                    "[AA]"
                ],
                [
                    "lb",
                    "[BB]?"
                ],
                [
                    "lc",
                    "[CC?]"
                ],
                [
                    "ld",
                    "[DD?]?"
                ],
                [
                    "ra",
                    "AA?(ro)"
                ],
                [
                    "rb",
                    "AA(ro)"
                ],
                [
                    "sa",
                    "{AA}"
                ],
                [
                    "sb",
                    "{BB}?"
                ],
                [
                    "sc",
                    "{BB}(ro)"
                ],
                [
                    "na",
                    [
                        {
                            "a": "&+AA?(ro)"
                        }
                    ]
                ],
                [
                    "nt",
                    {
                        "t": {
                            "a": "&-AA?"
                        }
                    }
                ]
            ],
            "name": "AA"
        })

    async def test_reserved_lower_case(self, client):
        # bug #294, pr #486
        with self.assertRaisesRegex(
                ValueError,
                r'name `enum` must not start with a '
                r'lowercase character \(a-z\)'):
            await client.query('new_type("enum");')

    async def test_loop_set_relation_error(self, client):
        # bug 302
        with self.assertRaises(AssertionError):
            await client.query("""//ti
                new_type('Workspace');
                new_type('Person');
                set_type('Workspace', {
                    people: '{Person}'
                });
                set_type('Person', {
                    workspace: 'Workspace?'
                });
                mod_type('Person', 'rel', 'workspace', 'people');
                .foo = Workspace{};
                .alice = Person{};
                .alice.workspace = .foo;
                .foo.people.some(|| assert(0));
            """)

    async def test_cope_on_wse_relation(self, client):
        await client.query("""//ti
            new_type('A');
            new_type('B');

            set_type('A', {
                b: '{B}'
            });

            set_type('B', {
                a: '{A}'
            });

            mod_type('A', 'rel', 'b', 'a');

            .a = A{};
            .b = B{};
            .b.a.add(.a);
            .clr = || {
                .a.b.clear();
            }
        """)

        res = await client.query("""//ti
            .b.a.each(|| wse(.clr()));
            .b.a.len();  // 0
        """)
        self.assertEqual(res, 0)

        await client.query('.b.a.add(.a);')

        with self.assertRaises(OperationError):
            # see pr #303
            res = await client.query("""//ti
                wse();
                .b.a.each(|| .clr());
            """)

    async def test_type_wrap_change(self, client):
        res = await client.query("""//ti
            set_type('A', {
                name: 'str',
                calc: |this| wse(.change())
            });
            .change = || {
                .a.name = 'mrX';
            };
            .a = A{name: 'msY'};
            return .a.wrap(), 1, NO_IDS;
        """)
        self.assertEqual(res, {
            "name": "msY",
            'calc': 'failed to compute property; method has side effects'
        })

        res = await client.query("""//ti
            set_type('B', {
                name: 'str',
                calc: |this| .change()
            });
            .change = || {
                .name = 'mrX';
            };
            .b = B{name: 'msY'};
            return .b.wrap(), 1, NO_IDS;
        """)
        self.assertEqual(res, {
            "name": "msY",
            'calc': (
                'closures with side effects require a change but '
                'none is created; use '
                '`wse(...)` or append `!` to enforce a change; see '
                'https://docs.thingsdb.io/v1/collection-api/wse')
        })

    async def test_no_declaration_after_flags(self, client):
        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `x` on type `A`; '
                r'missing declaration after flags;'):
            # bug #306
            await client.query(r"""//ti
                set_type("A", {x: "&"});
            """)

    async def test_309(self, client):
        # bug #309
        _res = await client.query("""//ti
            new_type('A');
            new_type('C');
            set_type('A',{
                c: 'C?',
            });
            set_type('C', {
                a: '{A}',
                add: |this, options| {
                    options.a = set();
                    this.assign(options.filter(|o| this.has(o)));
                }
            });
            set_enum('E', {
                C: C{}
            });
            .add = |options| {
                kind = E{C}.value();
                kind.add(options);
            };
            .add({});
            "OK";
        """)

    async def test_filter_assign(self, client):
        res = await client.query("""//ti
            a = {
                arr: [1, 2, 3]
            };
            b = a.filter(||true);
            b.arr.push(4);
            a.arr;
        """)
        self.assertEqual(res, [1, 2, 3])

    async def test_fast_set_update(self, client):
        res = await client.query("""//ti
            .myarr = [
                {name: 'a'},
                {name: 'b'},
                {name: 'c'},
                {name: 'd'},
                {name: 'e'}];
            .myset = set(.myarr[:2]);

            s = .myset;
            s ^= set(.myarr);

            .myset.len();
        """)
        self.assertEqual(res, 3)

    async def test_list_copy_dup(self, client):
        # bug #314
        res = await client.query(r"""//ti
            la = [[[1, 2, 3]]];
            lb = la.copy(1);
            [type(lb[0]), type(lb[0][0])];
        """)
        self.assertEqual(res, ['tuple', 'tuple'])

        res = await client.query(r"""//ti
            la = [[1, 2, 3]];
            lb = la.dup(1);
            type(lb[0]);
        """)
        self.assertEqual(res, 'tuple')

        res = await client.query(r"""//ti
            la = [1, 2, 3, {x: 1}];
            lb = la.copy();
            lb.push(4);
            lb[-2].x = 2;
            la;
        """)
        self.assertEqual(res, [1, 2, 3, {'x': 2}])

        res = await client.query(r"""//ti
            la = [1, 2, 3, {x: 1}];
            lb = la.copy(1);
            lb.push(4);
            lb[-2].x = 2;
            la;
        """)
        self.assertEqual(res, [1, 2, 3, {'x': 1}])

    async def test_general_id_and_map_id(self, client):
        # feature request, issue #327
        res = await client.query(r"""//ti
            new_type('A');
            A{}.wrap().id();   // id() should work on a wrapped type
        """)
        self.assertEqual(res, None)

        wrap_id, thing_id, task_id, room_id = await client.query("""//ti
            .wa = A{}.wrap();
            .ti = {id: || 'test'};  // build-in id() wins from this id()
            .ta = task(datetime().move('seconds', 30), ||'bla');
            .ro = room();
            [.wa.id(), .ti.id(), .ta.id(), .ro.id()];
        """)

        res = await client.query(r"""//ti
            [.wa, .ti, .ta, .ro].map_id();  // map_id() more general
        """)
        self.assertEqual(res, [wrap_id, thing_id, task_id, room_id])

    async def test_wrap_enum_thing(self, client):
        # bug #329
        ida, idb = await client.query("""//ti
            set_type('_P', {
                id: '#',
                name: |this| this.name.upper()
            }, true);
            set_type('_W', {
                e: '&_P'
            }, true);
            set_enum('E', {
                a: {name: 'Alice'},
                b: {name: 'Bob'},
            });
            set_type('T', {
                e: 'E'
            });
            [E{a}.value().id(), E{b}.value().id()];
        """)

        res = await client.query("""//ti
            T{}.wrap();
        """)
        self.assertEqual(res, {"e": {"#": ida}})

        res = await client.query("""//ti
            T{}.wrap('_W');
        """)
        self.assertEqual(res, {"e": {"id": ida, "name": "ALICE"}})

    async def test_deep_computed_props(self, client):
        # bug #331
        res = await client.query("""//ti
            set_type('_C', {
                cc: 'int'
            }, true);
            set_type('_B', {
                bb: 'int',
                c: '&_C'
            }, true);
            set_type('_A', {
                aa: 'int',
                b: |this| this.b.wrap('_B')
            }, true);
            set_type('C', {
                cc: 'int<::3>'
            });
            set_type('B', {
                bb: 'int<::2>',
                c: 'C'
            });
            set_type('A', {
                aa: 'int<::1>',
                b: 'B'
            });
            a = A{};
            a.wrap('_A');
        """)
        self.assertEqual(res, {
            "aa": 1,
            "b": {
                "bb": 2,
                "c": {
                    "cc": 3
                }
            }
        })

    async def test_recustion_wrap_computed(self, client):
        # bug #332
        res = await client.query("""//ti
            set_type('T', {
                r: || T{}.wrap('T')
            });
            T{}.wrap();
        """)
        self.assertIn('r', res)

    async def test_procedure_with_future(self, client):
        # bug #334
        res = await client.query("""//ti
            new_procedure('test', |a| {
                T{a:};
                T{a:a};
            });
            procedure_info('test');
        """)
        self.assertEqual(res['definition'], '|a| {\n\tT{a: };\n\tT{a: a};\n}')

    async def test_multiple_methods(self, client):
        # bug #343
        res = await client.query("""//ti
            set_type('T', {
                a: |this| {this; 1/0;},
                b: |this| {this; 1/0;},
            });
            T{}.wrap();
        """)
        self.assertEqual(res, {
            "a": "division or modulo by zero",
            "b": "division or modulo by zero"
        })

    async def test_enum_membet_to_str(self, client):
        # bug #344
        t, tid = await client.query("""//ti
            set_enum('E', {
                x: {test: 123}
            });
            [str(E()), E().value().id()];  // fails
        """)
        self.assertEqual(t, f'thing:{tid}')

    async def test_array(self, client):
        res = await client.query("""//ti
            set_type('A', {
                j: '[task]',
                e: '[email]',
                u: '[url]',
                t: '[tel]'
            });
            a = A{};
            a.j.push(task());
            a.e.push('info@thingsdb.io');
            a.u.push('https://thingsdb.io');
            a.t.push('112');
            a;
        """)
        self.assertEqual(res, {
            "j": ['task:nil'],
            "e": ['info@thingsdb.io'],
            "u": ['https://thingsdb.io'],
            "t": ['112']
        })

        with self.assertRaisesRegex(
                TypeError,
                r'type `int` is not allowed in restricted array'):
            await client.query(r"""//ti
                A{}.e.push(123);
            """)

        with self.assertRaisesRegex(
                ValueError,
                r'array is restricted to email addresses'):
            await client.query(r"""//ti
                A{}.e.push('test');
            """)

        with self.assertRaisesRegex(
                ValueError,
                r"array is restricted to URL's"):
            await client.query(r"""//ti
                A{}.u.push('test');
            """)

        with self.assertRaisesRegex(
                ValueError,
                r'array is restricted to telephone numbers'):
            await client.query(r"""//ti
                A{}.t.push('test');
            """)

    async def test_enum_wrong_scope(self, client):
        # bug #350
        with self.assertRaisesRegex(
                LookupError,
                r'no enumerators exists in the `@thingsdb` scope; '
                r'you might want to query a `@collection` scope\?'):
            await client.query(r"""//ti
                A{TEST};
            """, scope='/thingsdb')

    async def test_deep_copy_and_dup(self, client):
        # pr #355
        res = await client.query(r"""//ti
            a = {};
            a.a = a;
            b = a.dup(10);
            b == b.a.a.a;
        """)
        self.assertIs(res, True)
        res = await client.query(r"""//ti
            a = {};
            a.a = a;
            b = a.copy(10);
            b == b.a.a.a;
        """)
        self.assertIs(res, True)
        res = await client.query(r"""//ti
            a = {};
            a['for item thing'] = 1;
            a.a = a;
            b = a.copy(10);
            b == b.a.a.a;
        """)
        self.assertIs(res, True)
        res = await client.query(r"""//ti
            a = {};
            a['for item thing'] = 1;
            a.a = a;
            b = a.dup(10);
            b == b.a.a.a;
        """)
        self.assertIs(res, True)
        res = await client.query(r"""//ti
            new_type('T');
            set_type('T', {
                a: 'T?'
            });
            a = T{};
            a.a = a;
            b = a.dup(10);
            b == b.a.a.a;
        """)
        self.assertIs(res, True)
        res = await client.query(r"""//ti
            a = T{};
            a.a = a;
            b = a.copy(10);
            b == b.a.a.a;
        """)
        self.assertIs(res, True)

    async def test_adv_rel(self, client):
        # bug found and fixed in pull request #357
        res = await client.query(r"""//ti
            new_type('R');
            set_type('R', {
                name: 'str',
                parent: '{R}',
                r: 'R?'
            });
            .r = R{name: 'master'};
            .r.r = R{name: 'slave'};
            .r.r.parent.add(.r);
            mod_type('R', 'rel', 'parent', 'r');
        """)
        self.assertIs(res, None)

    async def test_future_name(self, client):
        # bug solved in v1.5.0
        await client.query(r"""//ti
            new_procedure("add_user", || {
                return future(|| {
                    user = thing();
                    .users.add(user);
                    user;
                });
            });
            .users = set();
        """)

        with self.assertRaisesRegex(
                LookupError,
                r'type `future` has no function `id`'):
            await client.query(r"""//ti
                user = add_user(); user.id();
            """)

    async def test_utf8_range(self, client):
        await client.query(r"""//ti
            set_type('A', {
                u: 'utf8'
            });
            set_type('B', {
                u: 'utf8<1:>'
            });
            set_type('C', {
                u: 'utf8<:2>'
            });
            set_type('D', {
                u: 'utf8<1:3>'
            });
            set_type('E', {
                u: 'utf8<2:2>'
            });
        """)
        with self.assertRaisesRegex(
                ValueError,
                r'mismatch in type `B`; property `u` requires a '
                r'string with a length of at least 1'):
            await client.query(r"""//ti
                B{u: ""};
            """)
        with self.assertRaisesRegex(
                ValueError,
                r'mismatch in type `C`; property `u` requires a string '
                r'with a length between 0 and 2 \(both inclusive\)'):
            await client.query(r"""//ti
                C{u: "aaa"};
            """)
        with self.assertRaisesRegex(
                ValueError,
                r'mismatch in type `D`; property `u` requires a string '
                r'with a length between 1 and 3 \(both inclusive\)'):
            await client.query(r"""//ti
                D{u: ""};
            """)
        with self.assertRaisesRegex(
                ValueError,
                r'mismatch in type `E`; property `u` requires a '
                r'string with a length of 2'):
            await client.query(r"""//ti
                E{u: ""};
            """)
        with self.assertRaisesRegex(
                ValueError,
                r'mismatch in type `B`; property `u` only accepts '
                r'valid UTF8 data'):
            await client.query(r"""//ti
                B{u: "😁"[:3]};
            """)

        res = await client.query(r"""//ti
            a = A{u: "A"};
            a.wrap('B')
        """)
        self.assertEqual(res, {})

        res = await client.query(r"""//ti
            b = B{u: "B"};
            b.wrap('A')
        """)
        self.assertEqual(res, {"u": "B"})

        res = await client.query(r"""//ti
            b = B{u: "B"};
            b.wrap('D')
        """)
        self.assertEqual(res, {})

        res = await client.query(r"""//ti
            d = D{u: "D"};
            d.wrap('B')
        """)
        self.assertEqual(res, {"u": "D"})

    async def test_json_load_i(self, client):
        # bug #381
        await client.query("""//ti
            json_load('{"a": [{"b": 123}]}');
        """)

        with self.assertRaisesRegex(
                ValueError,
                r'lexical error: invalid char in json text'):
            await client.query("""//ti
                json_load('[{"a": [{"b": [1, 1], "c": [3, ..]}]}]');
            """)

        # bug #382
        with self.assertRaisesRegex(
                ValueError,
                r'property `\#` is reserved'):
            await client.query("""//ti
                json_load('[{"#": 123}]');
            """)

        self.assertTrue(await client.query("""//ti
            x = json_load('[[]]');
            is_tuple(x.first());
        """))

    async def test_names_loading(self, client):
        await self.node0.shutdown()
        await self.node0.run()

        q = client.query
        # Force a few new keys. (issue #394)
        # Before 1.7.0 ThingsDB did not reload existing names as names, but
        # they were loaded as strings instead. This is not an issue but it is
        # preferred to load them back as names. This checks verifies that
        # names are really restored as cached names, not strings.
        await q("""//ti
            .my_test_key1 = 1;
            .my_test_key2 = 2;
            .arr = .keys();
            .del('my_test_key1');
            .del('my_test_key2');
        """)
        n1 = await q('node_info().load().cached_names;', scope='/n/0')

        await self.node0.shutdown()
        await self.node0.run()
        n2 = await q('node_info().load().cached_names;', scope='/n/0')

        self.assertEqual(n1, n2)
        res = await q('.arr;')
        self.assertEqual(res[0], 'my_test_key1')
        self.assertEqual(res[1], 'my_test_key2')

    async def test_def_bool(self, client):
        # New syntax for boolean with default, see (pr #402)
        q = client.query
        t = await q("""//ti
            set_type('T', {
                t: 'bool<true>',
                f: 'bool<false>',
                o: 'bool?',
                to: 'bool<true>?',
                fo: 'bool<false>?',
            });
            test = T{
                t: false,
                f: false,
                o: nil,
                to: nil,
                fo: nil,
            };
            T{};
        """)
        self.assertEqual(t, {
            't': True,
            'f': False,
            'o': None,
            'to': True,
            'fo': False,
        })
        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `t` on type `F`; '
                r'expecting a `<` character after `bool`;'):
            await client.query("""//ti
                set_type('F', {
                    t: 'bool <true>'
                });
            """)
        with self.assertRaisesRegex(
                ValueError,
                r'invalid declaration for `t` on type `F`; '
                r'the default value must be either true or false;'):
            await client.query("""//ti
                set_type('F', {
                    t: 'bool<t>'
                });
            """)

    async def test_for_each_recurring(self, client):
        q = client.query
        await q("""//ti
            new_type("T");
            set_type("T", {
                set: '{T}',
                arr: '[T]',
                o1: 'T?',
                o2: 'T?',
                o3: 'T?',
            });
            .t = T{
                set: set(
                    T{},
                    T{set: set(T{}, T{})},
                    T{set: set(T{}, T{set: set(T{}, T{})}, T{}, T{})},
                    T{},
                ),
                arr: [
                    T{},
                    T{arr: [T{}, T{}]},
                    T{arr: [T{}, T{arr: [T{}, T{}]}, T{}, T{}]},
                    T{},
                ],
                o1: T{o1: T{o1: T{o1: T{}}}},
                o2: T{o2: T{o2: T{o2: T{}}}},
            }
        """)

        x = await q("""//ti
            x = 0;
            loop = |t| {
                x += 1;
                for (child in t.arr) {
                    loop(child);
                };
            };
            loop(.t);
            x;
        """)
        self.assertEqual(x, 13)

        await q("""//ti
            x = 0;
            loop = |t| {
                x += 1;
                for (child in t.set) {
                    loop(child);
                };
            };
            loop(.t);
            x;
        """)
        self.assertEqual(x, 13)

        x = await q("""//ti
            x = 0;
            loop = |t| {
                x += 1;
                for (k, v in t) {
                    if (is_thing(v)) {
                        loop(v)
                    }
                };
            };
            loop(.t);
            x;
        """)
        self.assertEqual(x, 9)

    async def test_mod_type_unknown_action_msg(self, client):
        # bug #407
        with self.assertRaisesRegex(
                ValueError,
                r'function `mod_type` expects argument 2 to be '
                r'`add`, `all`, `del`, `hid`, `idx`, `mod`, `nro`, '
                r'`rel`, `ren`, `row` or `wpo` '
                r'but got `xxx` instead'):
            await client.query("""//ti
                set_type('T', {x: 'int'});
                mod_type('T', 'xxx', true);
            """)

    async def test_return_no_args(self, client):
        d = await client.query("""//ti
            new_procedure('test', || {
                if (true) {
                    return;
                };
            });
            procedure_info('test').load().definition;
        """)
        self.assertEqual(d, """|| {
\tif (true) {
\t\treturn;
\t};
}""")

    async def test_recursive_enum_export(self, client):
        q = client.query
        await q("""//ti
                t = {};
                set_enum('E', {A: t});
                E{A}.value().t = E{A}.value();
                """)

        script = await q("""//ti
                 export();
                 """)
        self.assertEqual(script, r'''
try(commit('Source: collection `stuff`'));


set_enum('E', {
  A: {},
});




mod_enum('E', 'mod', 'A', {
  t: {
    t: {
      t: {
        t: {} /* WARN: max deep reached */,
      },
    },
  },
});





'DONE';
'''.lstrip().replace('  ', '\t'))
        await q("""//ti
            new_collection('other')
          """, scope='/t')
        res = await q(script, scope='//other')
        self.assertEqual(res, 'DONE')

    async def test_mod_nested(self, client):
        # bug #428 (clear map cache for nested structure)
        res = await client.query(
            """//ti
            set_type('Person', {name: 'str'});
            set_type('Group', {people: '[Person]'});
            set_type('_G', {
                people: [{
                    name: 'str',
                    age: 'int'
                }]
            }, true, true);
            .group = Group{
                people: [
                    Person{name: 'Iris'},
                    Person{name: 'Fenna'},
                ]
            };
            .group.wrap('_G');
            """)
        self.assertEqual(res, {
            "people": [{
                "name": "Iris"
            }, {
                "name": "Fenna"
            }]
        })
        res = await client.query(
            """//ti
            mod_type('Person', 'add', 'age', 'int', 12);
            .group.wrap('_G');
            """)
        self.assertEqual(res, {
            "people": [{
                "name": "Iris",
                "age": 12,
            }, {
                "name": "Fenna",
                "age": 12,
            }]
        })

    async def test_rename_and_join(self, client: Client):
        # bug #450
        await client.query("""//ti
                           new_collection('foo');
                           """, scope='/t')
        room_id = await client.query("""//ti
                                     .room = room();
                                     .room.id();
                                     """, scope='//foo')
        await client.query("""//ti
                           rename_collection('foo', 'bar');
                           """, scope='/t')

        class MyRoom(Room):
            x = 0

            async def on_join(self):
                self.x = 42

        my_room = MyRoom(room_id, scope='//bar')
        await my_room.join(client, wait=5)
        self.assertEqual(my_room.x, 42)

    async def test_rename_type_wrap_str(self, client: Client):
        # bug #451
        await client.query("""//ti
                           new_type('T');
                           .t = T{};
                           .w = .t.wrap();
                           rename_type('T', 'F');
                           """)
        wrap_nm = await client.query("""//ti
                                     type(.w);
                                     """)

        self.assertEqual(wrap_nm, "wrap")

    async def test_optimize_arr_wrap(self, client: Client):
        await client.query("""//ti
            set_type('P', {x: 'int'}, HID);
            set_type('T', {p: '[P]'});
            set_type('_T', {p: '&[P]'}, WPO|HID);
            .t = T{
                p: [P{x: 1}]
            };
            .tt = T{
                p: [P{x: 1}, P{x: 2}]
            };
        """)

        no_opt = await client.query("""//ti
            .t.wrap('_T');  // one or less, no optimized call
        """)
        opt = await client.query("""//ti
            .tt.wrap('_T');  // more than two, optimized call
        """)

        self.assertEqual(no_opt, {"p": [{"x": 1}]})
        self.assertEqual(opt, {"p": [{"x": 1}, {"x": 2}]})

    async def test_nested_arr_opt(self, client: Client):
        ids = await client.query("""//ti
            set_type('P', {name: 'str'});
            set_type('T', {
                arr: '[P]'
            });
            set_type('_P', {
                id: '#',
                name: 'str',
            }, WPO);
            set_type('_T', {
                arr: '&[_P]',
            }, WPO|HID);
            .to_type('T');
            .arr.push(P{name: 'Iris'}, P{name: 'Cato'});
            .arr.map_id();
        """)
        res = await client.query("""//ti
            .wrap('_T');
        """)
        self.assertEqual(res, {
            'arr': [{'id': 2, 'name': 'Iris'}, {'id': 3, 'name': 'Cato'}]})

    async def test_more_wse(self, client: Client):
        q = client.query
        await q("""//ti
            // setters
            new_procedure('set_x', |x| .x = x);
            .set_x = |x| .x = x;
            .x = 0;

            // getters
            .get_x = || .x;
            .wse = || .x;  // fake test;
        """)

        with self.assertRaisesRegex(
                OperationError,
                r"closures with side effects require a change but none is "
                r"created; use `wse\(...\)` or append `!` to "
                r"enforce a change;"):
            await client.query("""//ti
                set_x(123);
            """)

        with self.assertRaisesRegex(
                OperationError,
                r"closures with side effects require a change but none is "
                r"created; use `wse\(...\)` or append `!` to "
                r"enforce a change;"):
            await client.query("""//ti
                .set_x(42);
            """)

        res = await q("""//ti
            .wse();
            change_id();
        """)
        self.assertIs(res, None)

        res = await q("""//ti
            set_x(123)!;
        """)
        self.assertEqual(res, 123)

        res = await q("""//ti
            .set_x(42)!;
        """)
        self.assertEqual(res, 42)

        res = await q("""//ti
            .set_x(42)!.bit_count();
        """)
        self.assertEqual(res, 3)

        with self.assertRaisesRegex(
                SyntaxError,
                r"error at line 1, position 11, unexpected character `!`, "
                r"expecting: ; or end_of_statement"):
            await client.query("""//ti
                .set_x(42)!!;
            """)

    async def test_wse_shortcut_str(self, client: Client):
        res = await client.query(r"""//ti
            x = || .test()!;
            str(x);
        """)
        self.assertEqual(res, "|| .test()!")

        res = await client.query(r"""//ti
            .x = || {
                .t()!;
                .t()!!=42;
                .t()

                !=42;
                .t()==42;
            };
            .x;
        """)
        self.assertEqual(res, "||{.t()!;.t()!!=42;.t() !=42;.t()==42;}")

        res = await client.query("str(closure(c));", c=res)
        self.assertEqual(res, """
|| {
  .t()!;
  .t()! != 42;
  .t() != 42;
  .t() == 42;
}""".lstrip().replace('  ', '\t'))

        res = await client.query("""//ti
            .c = closure('||nse()!=0&&wse()!=0');
            .x = .c;
            .x;
        """)
        self.assertEqual(res, "||nse()!=0&&wse()!=0")

        # pr #468
        with self.assertRaisesRegex(
                SyntaxError,
                r"error at line 1, position 6, ambiguous operator `!=`, "
                r"add a space between `\)` and `!=` to resolve"):
            await client.query('test()!=0;')

    async def test_mpdata_from_future(self, client: Client):
        # pr #480 (test for allocation/package skip for mpdata)
        user_info = await client.query("""//ti
            user_info();
        """)

        check = await client.query("""//ti
            future(|| user_info());
        """)
        self.assertEqual(user_info, check)
        self.assertEqual(user_info["name"], "admin")

    async def test_procedure_wrap_type(self, client: Client):
        # Query and Future calls worked as expected, procedure context
        # before v1.14.1 was broken down before methods were evaluated.
        # issue #497, pr #498
        await client.query("""//ti
            .x = 6;
            new_procedure('wrap_add', |add| {
                .wrap(&{
                    val: |this| this.x + add,
                });
            });
        """)
        res = await client.run('wrap_add', 7)
        self.assertEqual(res, {'val': 13})

        # Test when wrap used in query
        res = await client.query("""//ti
            .wrap(&{
                val: |this| this.x + add,
            });
        """, add=36)
        self.assertEqual(res, {'val': 42})

        # Test when wrap used in future
        res = await client.query("""//ti
            future(|add| {
                .wrap(&{
                    val: || 6 + add,
                });
            });
        """, add=21)
        self.assertEqual(res, {'val': 27})

        # Test when wrap used in procedure + future
        await client.query("""//ti
            new_procedure('wrap_f_add', |add| {
                future(|add| {
                    .wrap(&{
                        val: || 6 + add,
                    });
                });
            });
        """)
        res = await client.run('wrap_f_add', 100)
        self.assertEqual(res, {'val': 106})

    async def test_assignment_with_restriction(self, client: Client):
        # bug #505
        with self.assertRaisesRegex(
                ValueError,
                r"mismatch in type `T`; property `pint` only accepts "
                r"positive integer values"):
            await client.query("""//ti
                set_type('T', {
                    pint: 'pint'
                });
                T{}.pint -= 1;
            """)

        res = await client.query("""//ti
            T{}.pint += 1;
        """)
        self.assertEqual(res, 2)

    async def test_multi_future(self, client: Client):
        # tests for bug #509
        await client.query("""//ti
            set_type('R', {
                id: 'int',
                text: 'str<::request>',
            });
            .store = set();
            .cb = |_, res, req| {
                r = req.unwrap();
                r.text = res;
                .store.add(r);
            };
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

    async def test_vec16_forloop_and_reallocation(self, client: Client):
        # Tests inline vec16 local vars across array, set, dict, and thing
        # for..in loops, including declaring many local vars inside the loop
        # body to force query->va16 reallocations mid-iteration.
        res = await client.query("""//ti
            set_type('Item', {
                id: '#',
                label: 'str',
            });

            .a = a = Item{label: 'a'};
            .b = b = Item{label: 'b'};
            s = set(a, b);
            d = {x: 1, y: 2, z: 3};
            t = {k1: 100, k2: 200};

            arr_sum = 0;
            for (v, idx in [5, 10, 15, 20]) {
                l0 = 1; l1 = 2; l2 = 3; l3 = 4;
                l4 = 5; l5 = 6; l6 = 7; l7 = 8;
                l8 = 9; l9 = 10; l10 = 11; l11 = 12;
                l12 = 13; l13 = 14; l14 = 15;
                arr_sum += v * (idx + 1) + l14;
            };

            set_ids = [];
            for (item, item_id in s) {
                tmp0 = item.label; tmp1 = item.id; tmp2 = 42;
                set_ids.push([item_id, tmp0, tmp1 + tmp2]);
            };
            set_ids = set_ids.sort(|a, b| a[0] <=> b[0]);

            dict_pairs = [];
            for (k, v in d) {
                extra = k + ':' + str(v);
                dict_pairs.push(extra);
            };
            dict_pairs = dict_pairs.sort();

            dict_val_sum = 0;
            for (_, v in d) {
                extra_v = v * 10;
                dict_val_sum += extra_v;
            };

            typed_props = [];
            for (k, v in a) {
                typed_props.push([k, v]);
            };
            typed_props = typed_props.sort(|x, y| x[0] <=> y[0]);

            plain_sum = 0;
            for (k, v in t) {
                plain_sum += v;
            };

            [
                a.id, b.id, arr_sum, set_ids, dict_pairs,
                dict_val_sum, typed_props, plain_sum
            ];
        """)
        id_a, id_b = res[0], res[1]
        self.assertEqual(res[2:], [
            210,  # (5*1 + 10*2 + 15*3 + 20*4) + 4 * 15 = 150 + 60
            [[id_a, 'a', id_a + 42], [id_b, 'b', id_b + 42]],
            ['x:1', 'y:2', 'z:3'],
            60,
            [['id', id_a], ['label', 'a']],
            300,
        ])

    async def test_vec16_recursive_forloop_and_closures(self, client: Client):
        # Tests recursive AST re-entry on the same for..in loop node and
        # recursive closures updating active frames on query->va16.
        res = await client.query("""//ti
            tree = {
                val: 1,
                children: [
                    {val: 2, children: [
                        {val: 4, children: []},
                        {val: 5, children: []}
                    ]},
                    {val: 3, children: [{val: 6, children: []}]},
                ],
            };

            walk = |node, depth| {
                acc = node.val * (depth + 1);
                for (child, idx in node.children) {
                    sub = walk(child, depth + 1);
                    acc += sub + idx + (child.val * 0);
                };
                acc;
            };

            walk(tree, 0);
        """)
        self.assertEqual(res, 58)

    async def test_vec16_closure_call_arg_paths(self, client: Client):
        res = await client.query("""//ti
            f0 = || 42;
            f1 = |a| [a, is_nil(a)];
            f2 = |a, b| [a, b];
            f3 = |a, b, c| [a, b, c];

            direct = [
                f0(),
                f0(99, 100),
                f1(),
                f1(7),
                f1(7,),
                f1(7, 8, 9),
                f2(),
                f2(1),
                f2(1,),
                f2(1, 2),
                f2(1, 2,),
                f2(1, 2, 3),
                f3(10, 20),
            ];

            set_type('Calc', {
                v: 'int',
                zero: || 0,
                one: |this| this.v * 2,
                two: |this, a| this.v + (is_nil(a) ? 10 : a),
                three: |this, a, b| [this.v, a, b],
            });

            c = Calc{v: 7};
            type_calls = [
                c.zero(),
                c.one(),
                c.two(),
                c.two(3),
                c.three(4),
                c.three(4, 5),
            ];

            [direct, type_calls];
        """)
        self.assertEqual(res, [
            [
                42,
                42,
                [None, True],
                [7, False],
                [7, False],
                [7, False],
                [None, None],
                [1, None],
                [1, None],
                [1, 2],
                [1, 2],
                [1, 2],
                [10, 20, None],
            ],
            [
                0,
                14,
                17,
                10,
                [7, 4, None],
                [7, 4, 5],
            ],
        ])


if __name__ == '__main__':
    run_test(TestAdvanced())
