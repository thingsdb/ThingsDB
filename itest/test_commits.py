#!/usr/bin/env python
import asyncio
from lib import run_test
from lib import default_test_setup
from lib.testbase import TestBase
from lib.client import get_client
from thingsdb.exceptions import TypeError
from thingsdb.exceptions import NumArgumentsError
from thingsdb.exceptions import LookupError
from thingsdb.exceptions import OperationError
from thingsdb.exceptions import ForbiddenError


class TestCommits(TestBase):

    title = 'Test commit history'

    def with_node1(self):
        if hasattr(self, 'node1'):
            return True
        print('''
            WARNING: Test requires a second node!!!
        ''')

    @default_test_setup(num_nodes=2, seed=1, threshold_full_storage=10)
    async def async_run(self):

        await self.node0.init_and_run()

        client0 = await get_client(self.node0)
        client0.set_default_scope('//stuff')

        await self.node1.join_until_ready(client0)

        client1 = await get_client(self.node1)
        client1.set_default_scope('//stuff')

        await self.run_tests(client0.query, client1.query, client0)

        for client in (client0, client1):
            client.close()
            await client.wait_closed()

    async def test_set_history(self, q0, q1, c0):
        with self.assertRaisesRegex(
                LookupError,
                r'function `set_history` is undefined in the `@node` scope; '
                r'you might want to query the `@thingsdb` scope\?'):
            await q0("""//ti
                set_history();
            """, scope='/n')

        with self.assertRaisesRegex(
                NumArgumentsError,
                r'function `set_history` takes 2 arguments but 0 were given;'):
            await q0("""//ti
                set_history();
            """, scope='/t')

        with self.assertRaisesRegex(
                TypeError,
                r'expecting a scope to be of type `str` but '
                r'got type `nil` instead'):
            await q0("""//ti
                set_history(nil, true);
            """, scope='/t')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid scope; scopes must not be empty'):
            await q0("""//ti
                set_history("", true);
            """, scope='/t')

        with self.assertRaisesRegex(
                OperationError,
                r'commit history is not supported by `@node` scopes'):
            await q0("""//ti
                set_history("/n", true);
            """, scope='/t')

        with self.assertRaisesRegex(
                LookupError,
                r'collection `s` not found'):
            await q0("""//ti
                set_history("//s", true);
            """, scope='/t')

        with self.assertRaisesRegex(
                TypeError,
                r'function `set_history` expects argument 2 to be of '
                r'type `bool` but got type `int` instead;'):
            await q0("""//ti
                set_history("//stuff", 0);
            """, scope='/t')

        await q0("""//ti
            set_history("//stuff", true);
        """, scope='/t')
        for q in (q0, q1):
            r = await q("""//ti
                        wse();
                        collection_info('stuff').load().commit_history;
                        """, scope='/t')
            self.assertEqual(r, 0)

        await q0("""//ti
            set_history("//stuff", false);
        """, scope='/t')
        for q in (q0, q1):
            r = await q("""//ti
                        wse();
                        collection_info('stuff').load().commit_history;
                        """, scope='/t')
            self.assertEqual(r, 'disabled')

        change_id = await q0("""//ti
            set_history("/t", true);
            change_id();
        """, scope='/t')
        for q in (q0, q1):
            while True:
                r, cid = await q("""//ti
                    n = node_info().load();
                    [n.commit_history, n.local_committed_change_id];
                """, scope='/n')
                if cid >= change_id:
                    break
            self.assertEqual(r, 0)

        change_id = await q0("""//ti
            set_history("/t", false);
            change_id();
        """, scope='/t')
        for q in (q0, q1):
            while True:
                r, cid = await q("""//ti
                    n = node_info().load();
                    [n.commit_history, n.local_committed_change_id];
                """, scope='/n')
                if cid >= change_id:
                    break
            self.assertEqual(r, 'disabled')

    async def test_access(self, q0, q1, c0):
        await q0("""//ti
                 new_collection('junk');
                 new_user('test1');
                 set_password('test1', 'test');
                 grant('/t', 'test1', QUERY);
                 grant('//stuff', 'test1', QUERY|CHANGE);
                 grant('//junk', 'test1', QUERY);
                 """, scope='/t')

        q = (await get_client(
            self.node0,
            auth=['test1', 'test'],
            auto_reconnect=False)).query

        with self.assertRaisesRegex(
                ForbiddenError,
                r'user `test1` is missing the required '
                r'privileges \(`CHANGE`\) on scope `@thingsdb`;'):
            await q("""//ti
                set_history('//junk', true);
            """, scope='/t')

        await q0("""//ti
                 grant('/t', 'test1', QUERY|CHANGE);
                 """, scope='/t')

        with self.assertRaisesRegex(
                ForbiddenError,
                r'user `test1` is missing the required '
                r'privileges \(`QUERY\|CHANGE`\) on '
                r'scope `@collection:junk`;'):
            await q("""//ti
                set_history('//junk', true);
            """, scope='/t')
        await q("""//ti
            set_history('//stuff', true);
            set_history('/t', false);
        """, scope='/t')

    async def test_history(self, q0, q1, c0):
        await q0("""//ti
            set_history('//stuff', false);
            set_history('/t', false);
        """, scope='/t')

        with self.assertRaisesRegex(
                LookupError,
                r'function `history` is undefined in the `@node` scope; '
                r'you might want to query the `@thingsdb` scope\?'):
            await q0("""//ti
                history({last:0});
            """, scope='/n')

        with self.assertRaisesRegex(
                LookupError,
                r'no scope found with commit history enabled;'):
            await q0("""//ti
                history({last:0});
            """, scope='/t')

        with self.assertRaisesRegex(
                OperationError,
                r'commit history is not enabled for the `/t` scope'):
            await q0("""//ti
                history({scope: '/t', last:0});
            """, scope='/t')

        with self.assertRaisesRegex(
                OperationError,
                r'commit history is not enabled for the `//stuff` scope'):
            await q0("""//ti
                history({scope: '//stuff', last:0});
            """, scope='/t')

        with self.assertRaisesRegex(
                OperationError,
                r'commit history is not supported by `@node` scopes'):
            await q0("""//ti
                history({scope: '/n', last:0});
            """, scope='/t')

        with self.assertRaisesRegex(
                LookupError,
                r'collection `s` not found'):
            await q0("""//ti
                history({scope: '//s', last:0});
            """, scope='/t')

        await q0("""//ti
            set_history('//stuff', true);
            set_history('/t', true);
        """, scope='/t')

        with self.assertRaisesRegex(
                ValueError,
                r'option `last` expects an integer value greater '
                r'than or equal to 0'):
            await q0("""//ti
                history({scope: '/t', last:-1});
            """, scope='/t')

        with self.assertRaisesRegex(
                ValueError,
                r'option `contains` must be a non empty string'):
            await q0("""//ti
                history({scope: '/t', contains:""});
            """, scope='/t')

        with self.assertRaisesRegex(
                TypeError,
                r'expecting `last` to be of type `int` but got '
                r'type `bool` instead'):
            await q0("""//ti
                history({scope: '/t', last:false});
            """, scope='/t')

        with self.assertRaisesRegex(
                LookupError,
                r'more than one scope has commit history enabled; you must '
                r'use the `scope` option to tell ThingsDB which scope '
                r'to use;'):
            await q0("""//ti
                history({last:0});
            """, scope='/t')

        with self.assertRaisesRegex(
                LookupError,
                r'at least one of the following options must be set: '
                r'`contains`, `match`, `id`, `first`, `last`, `before`, '
                r'`after`, `has_err`;'):
            await q0("""//ti
                history({scope: '//stuff'});
            """, scope='/t')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid option `x` was provided; valid options are: '
                r'`scope`, `contains`, `match`, `id`, `first`, `last`, '
                r'`before`, `after`, `has_err`, `detail`'):
            await q0("""//ti
                history({scope: '//stuff', x: ''});
            """, scope='/t')

    async def test_del_history(self, q0, q1, c0):
        await q0("""//ti
            set_history('//stuff', false);
            set_history('/t', false);
        """, scope='/t')

        with self.assertRaisesRegex(
                LookupError,
                r'function `del_history` is undefined in the `@node` scope; '
                r'you might want to query the `@thingsdb` scope\?'):
            await q0("""//ti
                del_history({last:0});
            """, scope='/n')

        with self.assertRaisesRegex(
                LookupError,
                r'no scope found with commit history enabled;'):
            await q0("""//ti
                del_history({last:0});
            """, scope='/t')

        await q0("""//ti
            set_history('//stuff', true);
            set_history('/t', true);
        """, scope='/t')

        with self.assertRaisesRegex(
                ValueError,
                r'invalid option `x` was provided; valid options are: '
                r'`scope`, `contains`, `match`, `id`, `first`, `last`, '
                r'`before`, `after`, `has_err`$'):
            await q0("""//ti
                del_history({scope: '//stuff', x: ''});
            """, scope='/t')

    async def test_commit(self, q0, q1, c0):
        await q0("""//ti
            set_history('//stuff', false);
            set_history('/t', false);
        """, scope='/t')
        with self.assertRaisesRegex(
                LookupError,
                r'function `commit` is undefined in the `@node` scope; '
                r'you might want to query the `@thingsdb` or '
                r'a `@collection` scope\?'):
            await q0("""//ti
                     commit('Test');
            """, scope='/n')
        with self.assertRaisesRegex(
                OperationError,
                r'commit history is not enabled'):
            await q0("""//ti
                     commit('Test');
                     new_type('A');
            """)

        await q0("""//ti
            set_history('//stuff', true);
            set_history('/t', true);
        """, scope='/t')

        with self.assertRaisesRegex(
                NumArgumentsError,
                r'function `commit` takes 1 argument but 0 were given'):
            await q0("""//ti
                     commit();
                     new_type('A');
            """)
        with self.assertRaisesRegex(
                TypeError,
                r'function `commit` expects argument 1 to be of type `str` '
                r'but got type `int` instead'):
            await q0("""//ti
                     commit(123);
                     new_type('A');
            """)
        with self.assertRaisesRegex(
                OperationError,
                r'commit without a change;'):
            await q0("""//ti
                     commit('Test');
            """)
        with self.assertRaisesRegex(
                OperationError,
                r'function `commit` is not allowed in a future'):
            await q0("""//ti
                     future(||{
                        commit('Test');
                        new_type('F');
                     });
            """)

        for i in range(10):
            # use f-string format as we want T0..9 be part of the code
            await q0(f"""//ti
                    commit('Create type T{i}');
                    set_type('T{i}', {{name: 'str'}});
            """)

        await asyncio.sleep(3.0)

        for i in range(10):
            # without f-string to ensure message
            await q0("""//ti
                    commit(`Add x to type T{i}`);
                    mod_type(`T{i}`, 'add', 'x', 'int');
            """, i=i)

        before, b5, after, a5, both, deleted, t0m, t0c = await q0("""//ti
            wse();
            moment = datetime().move('seconds', -2);
            [
                history({
                    scope: '//stuff',
                    before: moment,
                }),
                history({
                    scope: '//stuff',
                    before: moment,
                    last: 5,
                }),
                history({
                    scope: '//stuff',
                    after: moment,
                }),
                history({
                    scope: '//stuff',
                    after: moment,
                    first: 5,
                }),
                history({
                    scope: '//stuff',
                    before: moment,
                    after: moment,
                }),
                del_history({
                    scope: '//stuff',
                    before: moment,
                    after: moment,
                }),
                history({
                    scope: '//stuff',
                    match: /\\bT0\\b/,
                }),
                history({
                    scope: '//stuff',
                    contains: 'T0'
                }),
            ];
        """, scope='/t')

        self.assertEqual(len(before), 10)
        self.assertEqual(len(after), 10)
        self.assertEqual(len(both), 0)
        self.assertEqual(len(t0m), 2)
        self.assertEqual(deleted, 0)
        self.assertEqual(t0m, t0c)
        self.assertTrue(before[0]['id'] < after[0]['id'])
        self.assertEqual(before[-5:], b5)
        self.assertEqual(after[:5], a5)

        with self.assertRaisesRegex(
                OperationError,
                r'function `to_type` requires a commit before it can be used '
                r'on the `root\(\)` of a `@collection` scope with commit '
                r'history enabled;'):
            await q0("""//ti
                     .to_type('T0');
            """)

        try:
            await q0("""//ti
                    commit(`Add another type T0 (should fail)`);
                    new_type('T0');
            """)
        except Exception as e:
            err_msg = str(e)
        else:
            err_msg = None

        self.assertTrue(isinstance(err_msg, str))

        await self.node0.shutdown()
        await self.node0.run()

        for q in (q0, q1):
            with_err, no_err, both0, both1, both2 = await q("""//ti
                [
                    history({
                        scope: '//stuff',
                        has_err: true,
                    }),
                    history({
                        scope: '//stuff',
                        has_err: false,
                    }),
                    history({
                        scope: '//stuff',
                        match: /.*/,
                    }),
                    history({
                        scope: '//stuff',
                        last: 9999,
                    }),
                    history({
                        scope: '//stuff',
                        first: 9999,
                    }),                ];
            """, scope='/t')
            self.assertEqual(len(with_err), 1)
            self.assertEqual(len(no_err), 20)
            self.assertEqual(len(both0), 21)
            self.assertEqual(len(both1), 21)
            self.assertEqual(len(both2), 21)
            self.assertEqual(with_err[0]['err_msg'], err_msg)

        commit_id = with_err[0]['id']

        commit = await q0("""//ti
            history({
                scope: '//stuff',
                id: commit_id,
                detail: true,
            });
        """, commit_id=commit_id, scope='/t')

        self.assertEqual(commit['id'], commit_id)
        self.assertTrue('code' in commit)
        self.assertTrue('should fail' in commit['code'])

        n = await q0("""//ti
            del_history({
                scope: '//stuff',
                first: 3,
            });
        """, commit_id=commit_id, scope='/t')
        self.assertEqual(n, 3)
        n = await q0("""//ti
            del_history({
                scope: '//stuff',
                last: 3,
            });
        """, commit_id=commit_id, scope='/t')
        self.assertEqual(n, 3)

        for q in (q0, q1):
            t0, t4, t9, n = await q("""//ti
                wse();
                [
                    history({
                        scope: '//stuff',
                        contains: 'T0',
                    }),
                    history({
                        scope: '//stuff',
                        contains: 'T4',
                    }),
                    history({
                        scope: '//stuff',
                        contains: 'T9',
                    }),
                    collection_info('stuff').load().commit_history,
                ];
            """, scope='/t')
            self.assertEqual(len(t0), 1)
            self.assertEqual(len(t4), 2)
            self.assertEqual(len(t9), 1)
            self.assertEqual(n, 15)

        await q0("""//ti
                commit('Test TI scope');
                new_user('A');
                """, scope='/t')

        for q in (q0, q1):
            await q('wse()')
            n = await q('node_info().load().commit_history;', scope='/n')
            self.assertEqual(n, 1)

    async def test_from_procedure(self, q0, q1, c0):
        await q0("""//ti
            set_history('//stuff', true);
            set_history('/t', false);
        """, scope='/t')
        await q0("""//ti
                 commit('add procedure...');
                 new_procedure('test_commit', |msg| {
                        commit(msg);
                        wse();
                 });
                 """)
        with self.assertRaisesRegex(
                OperationError,
                r'function `commit` is not allowed in a procedure'):
            await c0.run('test_commit', 'test')

    async def test_history_enabled(self, q0, q1, c0):
        # Default state (disabled) in collection and @thingsdb scopes
        self.assertIs(await q0("""//ti
            history_enabled();
        """), False)
        self.assertIs(await q0("""//ti
            history_enabled();
        """, scope='/t'), False)

        # Enable history on //stuff and check both scopes
        await q0("""//ti
            set_history('//stuff', true);
            set_history('/t', false);
        """, scope='/t')

        self.assertIs(await q0("""//ti
            history_enabled();
        """), True)
        self.assertIs(await q0("""//ti
            history_enabled();
        """, scope='/t'), False)

        # Check target scope argument from @thingsdb
        # (//stuff, @collection:stuff, /thingsdb)
        self.assertIs(await q0("""//ti
            history_enabled('//stuff');
        """, scope='/t'), True)
        self.assertIs(await q0("""//ti
            history_enabled('@collection:stuff');
        """, scope='/t'), True)
        self.assertIs(await q0("""//ti
            history_enabled('/thingsdb');
        """, scope='/t'), False)

        # Enable history on /thingsdb and verify
        await q0("""//ti
            set_history('/t', true);
        """, scope='/t')
        self.assertIs(await q0("""//ti
            history_enabled();
        """, scope='/t'), True)
        self.assertIs(await q0("""//ti
            history_enabled('/thingsdb');
        """, scope='/t'), True)
        self.assertIs(await q0("""//ti
            history_enabled('@thingsdb');
        """, scope='/t'), True)

        # Node scope is not allowed
        with self.assertRaisesRegex(
                LookupError,
                r'function `history_enabled` is undefined in the `@node` '
                r'scope; you might want to query the `@thingsdb` or '
                r'a `@collection` scope\?'):
            await q0("""//ti
                history_enabled();
            """, scope='/n/0')

        # Scope argument is not allowed outside @thingsdb
        with self.assertRaisesRegex(
                ForbiddenError,
                r'function `history_enabled` can only be used in '
                r'the `@collection` scope without arguments; you might want '
                r'to query the `@thingsdb` scope\?'):
            await q0("""//ti
                history_enabled('//stuff');
            """)

        # Too many arguments
        with self.assertRaisesRegex(
                NumArgumentsError,
                r'function `history_enabled` takes at most 1 argument '
                r'but 2 were given;'):
            await q0("""//ti
                history_enabled('//stuff', true);
            """, scope='/t')

        # Invalid argument type
        with self.assertRaisesRegex(
                TypeError,
                r'function `history_enabled` expects argument 1 to be of '
                r'type `str` but got type `int` instead'):
            await q0("""//ti
                history_enabled(123);
            """, scope='/t')

        # Non-existent collection / invalid scope
        with self.assertRaisesRegex(
                LookupError,
                r'ollection `unknown` not found'):
            await q0("""//ti
                history_enabled('//unknown');
            """, scope='/t')

        # Permissions check: requires at least QUERY on target scope
        await q0("""//ti
            new_user('user_no_access');
            new_user('user_query_only');
            grant('/t', 'user_no_access', QUERY);
            grant('/t', 'user_query_only', QUERY);
            grant('//stuff', 'user_query_only', QUERY);
        """, scope='/t')

        t_no_access = await q0("""//ti
            new_token('user_no_access');
        """, scope='/t')
        t_query_only = await q0("""//ti
            new_token('user_query_only');
        """, scope='/t')

        c_no_access = await get_client(
            self.node0,
            auth=[t_no_access],
            auto_reconnect=False)

        c_query_only = await get_client(
            self.node0,
            auth=[t_query_only],
            auto_reconnect=False)

        # User with only QUERY on //stuff can check history_enabled()
        self.assertIs(await c_query_only.query("""//ti
            history_enabled();
        """), True)
        self.assertIs(await c_query_only.query("""//ti
            history_enabled('//stuff');
        """, scope='/t'), True)

        # User without QUERY on //stuff is denied
        with self.assertRaisesRegex(
                ForbiddenError,
                r'user `user_no_access` is missing the required '
                r'privileges \(`QUERY`\) on scope `@collection:stuff`'):
            await c_no_access.query("""//ti
                history_enabled('//stuff');
            """, scope='/t')


if __name__ == '__main__':
    run_test(TestCommits())
