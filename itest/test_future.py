#!/usr/bin/env python
from lib import run_test
from lib import default_test_setup
from lib.testbase import TestBase
from lib.client import get_client
from thingsdb.exceptions import TypeError
from thingsdb.exceptions import NumArgumentsError
from thingsdb.exceptions import LookupError
from thingsdb.exceptions import OperationError
from thingsdb.exceptions import ForbiddenError


class TestFuture(TestBase):

    title = 'Test futures'

    @default_test_setup(num_nodes=1, seed=1, threshold_full_storage=10)
    async def async_run(self):

        await self.node0.init_and_run()

        client = await get_client(self.node0)
        client.set_default_scope('//stuff')

        await self.run_tests(client)

        client.close()
        await client.wait_closed()

    async def test_recursion(self, client):
        with self.assertRaisesRegex(
                OperationError,
                r'maximum future count on closure has been reached;'):
            await client.query(r'''
                f = || {
                    future(nil, f).then(|_, f| {
                        f();
                    });
                };
                f();
            ''')

    async def test_future_var(self, client):
        with self.assertRaisesRegex(
                TypeError,
                r'`>` not supported between `future` and `int`'):
            await client.query(r'''
                future(nil) > 1;
            ''')

        res = await client.query(r'''
            type(future(nil));
        ''')
        self.assertEqual(res, "future")

        # pr #483  // used to silently convert
        with self.assertRaisesRegex(
                TypeError,
                r"cannot store a `future` in a `thing`, `dict`, `list` "
                r"or `tuple`; "
                r"use the `then\(..\)` callback to assign the resolved value"):
            res = await client.query(r'''
                f = future(nil);
                .x = f;
            ''')

        res = await client.query(r'''
            f = future(nil);
            x = f;
            type(x);
        ''')
        self.assertEqual(res, "future")

        # pr #483  // used to silently convert
        with self.assertRaisesRegex(
                TypeError,
                r"cannot store a `future` in a `thing`, `dict`, `list` "
                r"or `tuple`; "
                r"use the `then\(..\)` callback to assign the resolved value"):
            res = await client.query(r'''
                f = future(nil);
                x = [f];
            ''')

    async def test_future_mod_type(self, client):
        res = await client.query(r'''
            set_type('T', {
                name: 'str',
            });
            f = future(nil, T{}).then(|_, x| {
                x.age;
            });
            mod_type('T', 'add', 'age', 'int');
            f;
        ''')
        self.assertEqual(res, 0)

        res = await client.query(r'''
            set_type('Y', {
                name: 'str',
            });
            future(nil, Y{});
            type_count('Y');
        ''')
        self.assertEqual(res, 1)

    async def test_future_gc(self, client):
        await client.query(r'''
            y = {};
            y.y = y;
            future(nil, y).then(|_, y| {
               x = {};
               x.x = x;
            });
            y = nil;
            "done";
        ''')

    async def test_append_results(self, client):
        res = await client.query(r'''
            ret = [];
            future(nil, "test1", ret).then(|_, res, ret| {
                ret.push(res);
            });
            future(nil, "test2", ret).then(|_, res, ret| {
                ret.push(res);
            });
            ret;
        ''')
        self.assertEqual(sorted(res), ['test1', 'test2'])

    async def test_procedure_with_future(self, client):
        await client.query(r'''
            new_procedure('test_rx', || {
                future(nil).then(|| {
                    .x;
                });
            });
            new_procedure('test_rw', || {
                future(nil).then(|| {
                    .x = 42;
                });
            });
        ''')

        read_token, write_token = await client.query(r'''
            new_user('read');
            new_user('write');
            grant('//stuff', 'read', RUN);
            grant('//stuff', 'write', RUN|CHANGE);
            [new_token('read'), new_token('write')];
        ''', scope='@t')

        error_msg = 'user .* is missing the required privileges'

        cl_read = await get_client(self.node0, auth=read_token)
        cl_read.set_default_scope('//stuff')

        cl_write = await get_client(self.node0, auth=write_token)
        cl_write.set_default_scope('//stuff')

        with self.assertRaisesRegex(ForbiddenError, error_msg):
            self.assertEqual(await cl_read.run('test_rw'), 42)

        self.assertEqual(await cl_write.run('test_rw'), 42)
        self.assertEqual(await cl_read.run('test_rx'), 42)
        self.assertEqual(await cl_read.run('test_rx'), 42)

    async def test_shortcut_type(self, client):
        await client.query(r'''
            set_type('A', {
                messages: '[]'
            });
            set_type('X', {
                messages: |a| a.messages.len()
            });
        ''')

        res = await client.query(r'''
            a = A{
                messages: [A{}, A{}, A{}]
            };

            res = future(|a| {
                a.wrap('X');
            });

            res;
        ''')

        self.assertEqual(res, {'messages': 3})

    async def test_simple_closure(self, client):
        res = await client.query(r'''
            future(|| 'OK');
        ''')
        self.assertEqual(res, 'OK')

    async def test_nest_future(self, client):
        res = res = await client.query(r"""//ti
            future(|| future(|| future(|| 'OK')));
        """)
        self.assertEqual(res, 'OK')

    async def test_future_arguments(self, client):
        res = await client.query(r"""//ti
            a = 4; b = 5;
            future(|a, b| a + b);
        """)
        self.assertEqual(res, 9)

        res = await client.query(r"""//ti
            future(|a, b| a + b, [5, 6]);
        """)
        self.assertEqual(res, 11)

        with self.assertRaisesRegex(
                NumArgumentsError,
                r'number of future closure arguments must match the '
                r'arguments in the provided list'):
            await client.query(r"""//ti
                future(|a, b| a + b, []);
            """)

        with self.assertRaisesRegex(
                NumArgumentsError,
                r'number of future closure arguments must match the '
                r'arguments in the provided list'):
            await client.query(r"""//ti
                future(|a, b| a + b, [1, 2, 3]);
            """)

        with self.assertRaisesRegex(
                NumArgumentsError,
                r'function `future` expects at most 2 arguments when '
                r'the first argument is of type `closure`'):
            await client.query(r"""//ti
                future(|a, b| a + b, 1, 2);
            """)

        with self.assertRaisesRegex(
                TypeError,
                r'function `future` expects argument 2 to be of '
                r'type `list` or `tuple` but got type `nil` instead'):
            await client.query(r"""//ti
                future(|a, b| a + b, nil);
            """)

        with self.assertRaisesRegex(
                LookupError,
                r'variable `a` is undefined'):
            await client.query(r"""//ti
                future(|a, b| a + b);
            """)

    async def test_no_ids(self, client):
        with self.assertRaisesRegex(
                OperationError,
                'context does not allow arguments which are stored by Id'):
            await client.query("""//ti
                .t = t = {name: 'iris'};
                future(|t| {
                    t.name = 'Iris';
                });
            """)

    async def test_fut_basic_and_type(self, client):
        q = client.query

        self.assertEqual(await q("type(fut(|| 'OK'));"), 'future')
        self.assertEqual(await q("fut(|| 'OK');"), 'OK')
        self.assertEqual(
            await q("fut(|a: int, b: int| a + b, [3, 4]);"),
            7,
        )

    async def test_fut_nested_and_then(self, client):
        q = client.query

        res = await q(r"""//ti
            fut(|| fut(|x: int| x * 2, [21]));
        """)
        self.assertEqual(res, 42)

        res = await q(r"""//ti
            payload = {ret: [], msg: 'ok'};
            fut(|payload: {
                ret: list<str>,
                msg: str
            } | payload.ret.push(payload.msg), [payload]);
            payload.ret;
        """)
        self.assertEqual(res, ['ok'])

    async def test_fut_num_arguments(self, client):
        q = client.query

        # Missing closure
        with self.assertRaisesRegex(
                NumArgumentsError,
                r'function `fut` requires at least 1 argument '
                r'but 0 were given'):
            await q('fut();')

        # Too many arguments
        with self.assertRaisesRegex(
                NumArgumentsError,
                r'function `fut` takes at most 2 arguments '
                r'but 3 were given'):
            await q('fut(|| nil, [1], [2]);')

        # Closure expects args, none or wrong count provided
        with self.assertRaisesRegex(
                NumArgumentsError,
                r'closure expects 2 arguments, but no list of '
                r'arguments was provided'):
            await q('fut(|a: int, b: int| a + b);')

        with self.assertRaisesRegex(
                TypeError,
                r'`\+` not supported between `nil` and `nil`'):
            await q('fut(|a: int, b: int| a + b, []);')

    async def test_fut_wrong_types(self, client):
        q = client.query

        # First arg must be a closure
        for expr in (
            'fut(nil);',
            'fut(123);',
            'fut("fn");',
            'fut([]);',
            'fut({});',
        ):
            with self.subTest(expr=expr):
                with self.assertRaisesRegex(
                        TypeError,
                        r'function `fut` expects argument 1 to be of '
                        r'type `closure` but got type `\w+` instead;'):
                    await q(expr)

        # Second arg (when given) must be a list
        for expr in (
            'fut(|a: int| a, 1);',
            'fut(|a: int| a, "a");',
            'fut(|a: int| a, {});',
            'fut(|a: int| a, nil);',
        ):
            with self.subTest(expr=expr):
                with self.assertRaisesRegex(
                        TypeError,
                        r'function `fut` expects argument 2 to be of '
                        r'type `list` or `tuple` but got type `\w+` instead'):
                    await q(expr)


if __name__ == '__main__':
    run_test(TestFuture())
