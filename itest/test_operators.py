#!/usr/bin/env python
from lib import run_test, INT_MAX, INT_MIN
from lib import default_test_setup
from lib.testbase import TestBase
from lib.client import get_client
from thingsdb.client import Client
from thingsdb.exceptions import TypeError
from thingsdb.exceptions import SyntaxError
from thingsdb.exceptions import OverflowError


class TestOperators(TestBase):

    title = 'Test operators'

    @default_test_setup(num_nodes=1, seed=1)
    async def async_run(self):

        await self.node0.init_and_run()

        client = await get_client(self.node0)
        client.set_default_scope('//stuff')

        await self.run_tests(client)

        client.close()
        await client.wait_closed()

    async def test_mul(self, client):
        self.assertEqual(await client.query('8 * 0'), 0)

    async def test_within_closure(self, client):
        self.assertIs(await client.query('.a = ||nil; nil;'), None)

    async def test_swap(self, client):
        self.assertEqual(await client.query('2 || 5 - 1'), 2)
        self.assertEqual(await client.query('(2 || 5) - 1'), 1)
        self.assertEqual(await client.query('2 - 2 && 1'), 0)
        self.assertEqual(await client.query('2 - (2 && 1)'), 1)
        self.assertEqual(await client.query('5 - 0 ? 1 : 2;'), 1)
        self.assertEqual(await client.query('2 + 3 * 4 + 1'), 15)
        self.assertEqual(await client.query('2 * 3 + 4 * 2'), 14)
        self.assertTrue(await client.query('2 + 2 * 2 + 2 & 1 == 0 && 2'))
        self.assertTrue(await client.query('2 & 1 == 0 && 2'))
        self.assertTrue(await client.query('2 & 1 == 0'))
        self.assertTrue(await client.query('0 == 2 & 1'))
        self.assertTrue(await client.query('2 && 0 == 2 + 2 * 2 + 2 & 1'))
        self.assertTrue(await client.query('1 && 2 & 2 * 2 + 2 & 1 == 0 && 2'))

        # Ternary operations require handing from right-to-left, whereas the
        # other operations must be handled from left-to-right. # bug #271
        self.assertEqual(await client.query('81 / 9 / 3'), 3)
        self.assertEqual(await client.query('20 - 8 - 5'), 7)
        self.assertEqual(await client.query('20 - 5 - 3 - 1'), 11)

    async def test_ternary(self, client):
        """Make sure we do this better than PHP ;-)"""
        self.assertEqual(await client.query(r'''
           (false) ? 'a' : (false) ? 'b' : 'c';
        '''), 'c')

        self.assertEqual(await client.query(r'''
           (false) ? 'a' : (true) ? 'b' : 'c';
        '''), 'b')

        self.assertEqual(await client.query(r'''
           (true) ? 'a' : (false) ? 'b' : 'c';
        '''), 'a')

        self.assertEqual(await client.query(r'''
           (true) ? 'a' : (true) ? 'b' : 'c';
        '''), 'a')

        self.assertEqual(await client.query(r'''
           initial = 'J';
           name = initial == 'M' ? 'Mike'
            : initial == 'J' ? 'John'
            : initial == 'C' ? 'Catherina'
            : initial == 'T' ? 'Thomas'
            : 'unknown';
        '''), 'John')

    async def test_logical_operators(self, client):
        self.assertTrue(await client.query('(true && true)'))
        self.assertFalse(await client.query('(true && false)'))
        self.assertFalse(await client.query('(false && true)'))
        self.assertFalse(await client.query('(false && false)'))

        self.assertTrue(await client.query('(true || true)'))
        self.assertTrue(await client.query('(true || false)'))
        self.assertTrue(await client.query('(false || true)'))
        self.assertFalse(await client.query('(false || false)'))

        self.assertTrue(await client.query('(1 || 0 && 0)'))
        self.assertFalse(await client.query('((1 || 0) && 0)'))

    async def test_not_operator(self, client):
        self.assertTrue(await client.query('!false'))
        self.assertFalse(await client.query('!true'))

        self.assertFalse(await client.query('!!false'))
        self.assertTrue(await client.query('!!true'))

    async def test_set_operations(self, client):
        await client.query(r'''
            range(0, 200).each(|x| .set('x' + str(x), {n: x}));
        ''')

        res = await client.query(r'''
            (set(.x1, .x2, .x150) | set(.x1, .x150, .x160)).map(|x| x.n);
        ''')
        self.assertEqual(set(res), {1, 2, 150, 160})

        res = await client.query(r'''
            (set(.x1, .x2, .x150) & set(.x1, .x150, .x160)).map(|x| x.n);
        ''')
        self.assertEqual(set(res), {1, 150})

        res = await client.query(r'''
            (set(.x1, .x2, .x150) - set(.x1, .x150, .x160)).map(|x| x.n);
        ''')
        self.assertEqual(set(res), {2})

        res = await client.query(r'''
            (set(.x1, .x2, .x150) ^ set(.x1, .x150, .x160)).map(|x| x.n);
        ''')
        self.assertEqual(set(res), {2, 160})

        res = await client.query(r'''
            a = set(.x1, .x2, .x150);
            b = set(.x1, .x150, .x160);
            res = (a | b).map(|x| x.n);
            assert (a == set(.x1, .x2, .x150));
            assert (b == set(.x1, .x150, .x160));
            res;
        ''')
        self.assertEqual(set(res), {1, 2, 150, 160})

        res = await client.query(r'''
            a = set(.x1, .x2, .x150);
            b = set(.x1, .x150, .x160);
            res = (a & b).map(|x| x.n);
            assert (a == set(.x1, .x2, .x150));
            assert (b == set(.x1, .x150, .x160));
            res;
        ''')
        self.assertEqual(set(res), {1, 150})

        res = await client.query(r'''
            a = set(.x1, .x2, .x150);
            b = set(.x1, .x150, .x160);
            res = (a - b).map(|x| x.n);
            assert (a == set(.x1, .x2, .x150));
            assert (b == set(.x1, .x150, .x160));
            res;
        ''')
        self.assertEqual(set(res), {2})

        res = await client.query(r'''
            a = set(.x1, .x2, .x150);
            b = set(.x1, .x150, .x160);
            res = (a ^ b).map(|x| x.n);
            assert (a == set(.x1, .x2, .x150));
            assert (b == set(.x1, .x150, .x160));
            res;
        ''')
        self.assertEqual(set(res), {2, 160})

        res = await client.query(r'''
            a = set(.x10, .x20, .x30, .x40, .x50);
            a |= set(.x40, .x41, .x42);
            a.map(|x| x.n);
        ''')
        self.assertEqual(set(res), {10, 20, 30, 40, 41, 42, 50})

        res = await client.query(r'''
            a = set(.x10, .x20, .x30, .x40, .x50);
            a &= set(.x40, .x41, .x42);
            a.map(|x| x.n);
        ''')
        self.assertEqual(set(res), {40})

        res = await client.query(r'''
            a = set(.x10, .x20, .x30, .x40, .x50);
            a -= set(.x40, .x41, .x42);
            a.map(|x| x.n);
        ''')
        self.assertEqual(set(res), {10, 20, 30, 50})

        res = await client.query(r'''
            a = set(.x10, .x20, .x30, .x40, .x50);
            a ^= set(.x40, .x41, .x42);
            a.map(|x| x.n);
        ''')
        self.assertEqual(set(res), {10, 20, 30, 41, 42, 50})

        res = await client.query(r'''
            a = set(.x10, .x20, .x30, .x40, .x50);
            b = set(.x40, .x41, .x42);
            a |= b;
            res = a.map(|x| x.n);
            assert (b == set(.x40, .x41, .x42));
            res;
        ''')
        self.assertEqual(set(res), {10, 20, 30, 40, 41, 42, 50})

        res = await client.query(r'''
            a = set(.x10, .x20, .x30, .x40, .x50);
            b = set(.x40, .x41, .x42);
            a &= b;
            res = a.map(|x| x.n);
            assert (b == set(.x40, .x41, .x42));
            res;
        ''')
        self.assertEqual(set(res), {40})

        res = await client.query(r'''
            a = set(.x10, .x20, .x30, .x40, .x50);
            b = set(.x40, .x41, .x42);
            a -= b;
            res = a.map(|x| x.n);
            assert (b == set(.x40, .x41, .x42));
            res;
        ''')
        self.assertEqual(set(res), {10, 20, 30, 50})

        res = await client.query(r'''
            a = set(.x10, .x20, .x30, .x40, .x50);
            b = set(.x40, .x41, .x42);
            a ^= b;
            res = a.map(|x| x.n);
            assert (b == set(.x40, .x41, .x42));
            res;
        ''')
        self.assertEqual(set(res), {10, 20, 30, 41, 42, 50})

        res = await client.query(r"""//ti
            [
                set() < set(),
                set() <= set(),
                set() < set(.x10),
                set(.x10, .x40, .x41) < set(.x10, .x40, .x41),
                set(.x10, .x40, .x41) <= set(.x10, .x40, .x41),
                set(.x10, .x40, .x41) > set(.x10, .x40, .x41),
                set(.x10, .x40, .x41) >= set(.x10, .x40, .x41),
                set(.x10) <= set(),
                set(.x10) < set(),
                set(.x10, .x40, .x41) < set(.x10, .x41, .x42, .x43),
                set(.x10, .x41) <= set(.x10, .x11, .x41, .x42, .x43),
            ];
        """)
        self.assertEqual(res, [
            False,
            True,
            True,
            False,
            True,
            False,
            True,
            False,
            False,
            False,
            True,
        ])

    async def test_preopr(self, client):
        self.assertIs(await client.query(r'''
            !true;
        '''), False)
        self.assertIs(await client.query(r'''
            !!true;
        '''), True)
        self.assertIs(await client.query(r'''
            !! 42;
        '''), True)
        self.assertEqual(await client.query(r'''
            -!! 42;
        '''), -1)
        self.assertEqual(await client.query(r'''
            -!!-! 42;
        '''), 0)
        self.assertEqual(await client.query(r'''
            --3.14;
        '''), 3.14)
        self.assertEqual(await client.query(r'''
            -true;
        '''), -1)
        self.assertEqual(await client.query(r'''
            ++true;
        '''), 1)
        self.assertEqual(await client.query(r'''
            +false;
        '''), 0)
        self.assertEqual(await client.query(r'''
            str(|x| - ! x);
        '''), "|x| -!x")
        self.assertEqual(await client.query(r'''
            str(|| - !! +5);
        '''), "|| -!!+5")

    async def test_bit_operations(self, client):
        res = await client.query(r"""//ti
            [
                ~15,
                ~-15,
                ~~~---88,
                ~!6,
                ~!!-6,
                ~INT_MIN,
                ~INT_MAX,
                ~~INT_MIN,
                ~~INT_MAX,
            ];
        """)
        self.assertEqual(res, [
            ~15,
            ~-15,
            ~~~-88,
            ~0,
            ~1,
            ~INT_MIN,
            ~INT_MAX,
            ~~INT_MIN,
            ~~INT_MAX,
        ])

        with self.assertRaisesRegex(
                OverflowError,
                r'integer overflow'):
            await client.query(r"""//ti
                ~-INT_MIN;
            """)

        with self.assertRaisesRegex(
                TypeError,
                r'`-/\+` not supported by type `str`'):
            await client.query(r"""//ti
                +"test";
            """)

        with self.assertRaisesRegex(
                TypeError,
                r'`~` not supported by type `str`'):
            await client.query(r"""//ti
                ~"test";
            """)

        with self.assertRaisesRegex(
                TypeError,
                r'~` not supported by type `float`'):
            await client.query(r"""//ti
                ~~1.0;
            """)

        with self.assertRaisesRegex(
                SyntaxError,
                r'error at line 1, position 1, unexpected character `~`'):
            await client.query(r"""//ti
                +~1;
            """)

        with self.assertRaisesRegex(
                SyntaxError,
                r'error at line 1, position 1, unexpected character `~`'):
            await client.query(r"""//ti
                !~1;
            """)

    async def test_bitshift(self, client):
        res = await client.query(r"""//ti
            [
                1 << 2,
                2 << 3 / 3,
                3 / 3 << 2,
                6 >> 1,
                10 >> 2 << 2,
            ];
        """)
        self.assertEqual(res, [
            1 << 2,
            2 << 3 // 3,
            3 // 3 << 2,
            6 >> 1,
            10 >> 2 << 2,
        ])

        with self.assertRaisesRegex(
                TypeError,
                r'bitwise `<<` not supported between `float` and `int`'):
            await client.query(r"""//ti
                3.0 << 1;
            """)

    async def test_three_way_comparison_operator(self, client: Client):
        res = await client.query("""//ti
            [
                1 <=> 2,
                2 <=> 2,
                3 <=> 2,
                -10 <=> 10,
                1 <=> 1.0,
                1 <=> 1.5,
                2.5 <=> 2,
                'apple' <=> 'banana',
                'same' <=> 'same',
                'zebra' <=> 'ant',
                bytes('ab') <=> bytes('ac'),
                bytes('ab') <=> bytes('ab'),
                datetime('2025-01-01T00:00:00Z') <=>
                    datetime('2026-01-01T00:00:00Z'),
                datetime('2026-01-01T00:00:00Z') <=>
                    datetime('2026-01-01T00:00:00Z'),
                timeval('2026-01-01T00:00:00Z') <=>
                    timeval('2025-01-01T00:00:00Z'),
                false <=> true,
                true <=> true,
                true <=> false,
            ];
        """)
        self.assertEqual(res, [
            -1, 0, 1, -1,
            0, -1, 1,
            -1, 0, 1,
            -1, 0,
            -1, 0, 1,
            -1, 0, 1,
        ])

        # Precedence, associativity, and multi-key sorting with nil handling
        res = await client.query("""//ti
            items = [
                {name: 'b', score: 10},
                {name: 'a', score: nil},
                {name: 'a', score: 20},
                {name: 'c', score: 10},
                {name: 'd', score: nil},
            ];

            sorted = items.sort(|a, b|
                (is_nil(a.score) <=> is_nil(b.score))
                || (is_nil(a.score) ? 0 : (a.score <=> b.score))
                || (a.name <=> b.name)
            );

            [
                1 + 2 <=> 4 - 1,
                (1 <=> 2) == -1,
                1 <=> 2 == -1,
                2 <=> 2 == 0,
                3 <=> 2 != 0,
                sorted.map(|x| [x.name, x.score]),
            ];
        """)
        self.assertEqual(res, [
            0,
            True,
            True,
            True,
            True,
            [
                ['b', 10],
                ['c', 10],
                ['a', 20],
                ['a', None],
                ['d', None],
            ],
        ])

        # Incompatible types (including nil) raise TypeError
        for expr in (
            "nil <=> nil",
            "nil <=> 1",
            "1 <=> nil",
            "'a' <=> 1",
            "[] <=> []",
            "{} <=> {}",
        ):
            with self.assertRaisesRegex(
                        TypeError,
                        "`<` not supported between `.*` and `.*`"):
                await client.query(expr)

    async def test_comparison_operators(self, client: Client):
        res = await client.query("""//ti
            [
                // Integers and floats
                1 < 2,
                2 < 1,
                2 < 2,
                1 <= 2,
                2 <= 2,
                2 <= 1,
                2 > 1,
                1 > 2,
                2 > 2,
                2 >= 1,
                2 >= 2,
                1 >= 2,
                1 == 1,
                1 == 1.0,
                1 == 2,
                1 != 2,
                1 != 1.0,
                1 != 1,
                -5 < 5,
                1.5 > 1,
                1.5 >= 1.5,

                // Strings
                'apple' < 'banana',
                'banana' <= 'banana',
                'zebra' > 'ant',
                'same' >= 'same',
                'same' == 'same',
                'same' != 'different',

                // Bytes
                bytes('ab') < bytes('ac'),
                bytes('ab') <= bytes('ab'),
                bytes('ac') > bytes('ab'),
                bytes('ab') >= bytes('ab'),
                bytes('ab') == bytes('ab'),
                bytes('ab') != bytes('ac'),

                // Datetime & Timeval
                datetime('2025-01-01T00:00:00Z') <
                    datetime('2026-01-01T00:00:00Z'),
                datetime('2026-01-01T00:00:00Z') <=
                    datetime('2026-01-01T00:00:00Z'),
                timeval('2026-01-01T00:00:00Z') >
                    timeval('2025-01-01T00:00:00Z'),
                timeval('2025-01-01T00:00:00Z') >=
                    timeval('2025-01-01T00:00:00Z'),
                datetime('2026-01-01T00:00:00Z') ==
                    datetime('2026-01-01T00:00:00Z'),
                datetime('2025-01-01T00:00:00Z') !=
                    datetime('2026-01-01T00:00:00Z'),

                // Booleans
                false < true,
                false <= false,
                true > false,
                true >= true,
                true == true,
                true != false,

                // Equality and inequality on non-orderable types
                nil == nil,
                nil != 1,
                'a' == 1,
                'a' != 1,
                [1, 2] == [1, 2],
                [1, 2] != [2, 1],
                {a: 1}.equals({a: 1}),
                {a: 1} != {a: 2},
            ];
        """)
        self.assertEqual(res, [
            # Integers and floats
            True, False, False,
            True, True, False,
            True, False, False,
            True, True, False,
            True, True, False,
            True, False, False,
            True, True, True,

            # Strings
            True, True, True, True, True, True,

            # Bytes
            True, True, True, True, True, True,

            # Datetime & Timeval
            True, True, True, True, True, True,

            # Booleans
            True, True, True, True, True, True,

            # Equality and inequality on non-orderable types
            True, True, False, True,
            True, True, True, True,
        ])

        # Operator precedence with arithmetic and logical operators
        res = await client.query("""//ti
            [
                1 + 2 < 4,
                2 * 3 >= 6,
                10 - 5 == 2 + 3,
                10 - 5 != 6,
                1 < 2 == true,
                2 < 1 == false,
                1 < 2 && 3 > 2,
                1 > 2 || 3 >= 3,
            ];
        """)
        self.assertEqual(res, [
            True, True, True, True,
            True, True, True, True,
        ])

        for expr in (
            "nil < nil",
            "nil <= 1",
            "1 > nil",
            "'a' < 1",
            "1 >= 'a'",
            "[] < []",
            "{} <= {}",
        ):
            with self.assertRaisesRegex(
                TypeError,
                r"`(<|<=|>|>=)` not supported between `.*` and `.*`",
            ):
                await client.query(expr)


if __name__ == '__main__':
    run_test(TestOperators())
