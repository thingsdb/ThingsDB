#!/usr/bin/env python
from lib import run_test
from lib import default_test_setup
from lib.testbase import TestBase
from lib.client import get_client
from thingsdb.client import Client
from thingsdb.exceptions import LookupError
from thingsdb.exceptions import OperationError
from thingsdb.exceptions import TypeError


class TestIdField(TestBase):

    title = 'Test id (#) field access and behavior'

    @default_test_setup(num_nodes=2, seed=1, threshold_full_storage=10)
    async def async_run(self):

        self.node0.version()

        await self.node0.init_and_run()

        client = await get_client(self.node0)
        client.set_default_scope('//stuff')

        if hasattr(self, 'node1'):
            await self.node1.join_until_ready(client)

        await self.run_tests(client)

        client.close()
        await client.wait_closed()

    async def test_id_field_basic(self, client: Client):
        await client.query("""//ti
            set_type('OnlyId', {
                id: '#',
            });
            set_type('Person', {
                id: '#',
                name: 'str',
            });
            set_type('NoId', {
                name: 'str',
            });

            // Unstored thing has nil id
            .unstored_id = Person{name: 'tmp'}.id;

            // Stored things receive an integer id
            .only_id = OnlyId{};
            .person = Person{name: 'Iris'};
            .no_id = NoId{name: 'Fleur'};
            .plain = {name: 'Plain'};
        """)

        # Basic property access & .get()
        res = await client.query("""//ti
            [
                .unstored_id,
                .only_id.id == .only_id.id(),
                .person.id == .person.id(),
                .only_id.get('id') == .only_id.id(),
                .person.get('id') == .person.id(),
                is_int(.person.id),
                .no_id.get('id', 'missing'),
                .plain.get('id', 'missing'),
            ];
        """)
        self.assertEqual(res, [
            None, True, True, True, True, True, 'missing', 'missing'])

        # Accessing .id on a type without '#' or a plain thing should fail
        with self.assertRaisesRegex(
                LookupError,
                r"type `NoId` has no property or method `id`"):
            await client.query("""//ti
                .no_id.id;
            """)

        with self.assertRaisesRegex(
                LookupError,
                r"thing `#\d+` has no property `id`"):
            await client.query("""//ti
                .plain.id;
            """)

    async def test_id_field_read_only(self, client: Client):
        await client.query("""//ti
            set_type('T', {
                id: '#',
                name: 'str',
            });
            .t = T{name: 'Test'};
        """)

        # Direct assignment must fail (read-only)
        with self.assertRaisesRegex(
                OperationError,
                r"mismatch in type `T`; property `id` is read-only"):
            await client.query("""//ti
                .t.id = 123;
            """)

        # .set() must fail
        with self.assertRaisesRegex(
                OperationError,
                r"mismatch in type `T`; property `id` is read-only"):
            await client.query("""//ti
                .t.set('id', 123);
            """)

        # .assign() must fail when id is included
        with self.assertRaisesRegex(
                OperationError,
                r"mismatch in type `T`; property `id` is read-only"):
            await client.query("""//ti
                .t.assign({id: 123});
            """)

        # .assign() with other valid properties must still work
        name = await client.query("""//ti
            .t.assign({name: 'Updated'});
            .t.name;
        """)
        self.assertEqual(name, 'Updated')

    async def test_id_field_inspection_and_truthiness(self, client: Client):
        await client.query("""//ti
            set_type('OnlyId', {
                id: '#',
            });
            set_type('Person', {
                id: '#',
                name: 'str',
            });
            set_type('EmptyType', {});

            .only_id = OnlyId{};
            .person = Person{name: 'Iris'};
            .empty_type = EmptyType{};
            .empty_plain = {};
        """)

        # bool(), len(), has(), keys(), values()
        res = await client.query("""//ti
            [
                // bool(): OnlyId has an id field so it must be true
                bool(.only_id),
                bool(.person),
                bool(.empty_type),
                bool(.empty_plain),

                // len(): id field must be included in length
                .only_id.len(),
                .person.len(),
                .empty_type.len(),

                // has()
                .only_id.has('id'),
                .person.has('id'),
                .empty_type.has('id'),
                .empty_plain.has('id'),

                // keys() and values()
                .only_id.keys(),
                .only_id.values() == [.only_id.id()],
                .person.keys(),
                .person.values() == [.person.id(), 'Iris'],
            ];
        """)
        self.assertEqual(res, [
            True, True, False, False,
            1, 2, 0,
            True, True, False, False,
            ['id'], True,
            ['id', 'name'], True,
        ])

    async def test_id_field_iterators(self, client: Client):
        await client.query("""//ti
            set_type('Item', {
                id: '#',
                val: 'int',
            });
            .item = Item{val: 42};
        """)

        res = await client.query("""//ti
            id_val = .item.id();

            // filter()
            filtered_id = .item.filter(|k, v| k == 'id');
            filtered_val = .item.filter(|k, v| v == 42);

            // each()
            seen = [];
            .item.each(|k, v| seen.push([k, v]));

            // map()
            mapped = .item.map(|k, v| `{k}:{v}`);

            // vmap()
            vmapped = .item.vmap(|v| type(v));

            [
                filtered_id.equals({id: id_val}),
                filtered_val.equals({val: 42}),
                seen == [['id', id_val], ['val', 42]],
                mapped == [`id:{id_val}`, 'val:42'],
                vmapped.equals({id: 'int', val: 'int'}),
            ];
        """)
        self.assertEqual(res, [True, True, True, True, True])

    async def test_id_field_type_mutations_and_repl(self, client: Client):
        # Verify adding/removing '#' via mod_type updates property behavior
        # and replicates properly to node1
        await client.query("""//ti
            set_type('T', {
                name: 'str',
            });
            .t = T{name: 'NodeTest'};
            assert(.t.has('id') == false);
            assert(.t.len() == 1);

            mod_type('T', 'add', 'id', '#');
        """)

        client2 = await get_client(self.node1)
        client2.set_default_scope('//stuff')

        for cl in [client, client2]:
            res = await cl.query("""//ti
                [
                    .t.has('id'),
                    .t.id == .t.id(),
                    .t.len(),
                    .t.keys().sort(),
                ];
            """)
            self.assertEqual(res, [True, True, 2, ['id', 'name']])

            with self.assertRaisesRegex(
                    OperationError,
                    r"mismatch in type `T`; property `id` is read-only"):
                await cl.query("""//ti
                    .t.id = 999;
                """)

        # Remove '#' field and verify property disappears again
        await client.query("""//ti
            mod_type('T', 'del', 'id');
            assert(.t.has('id') == false);
            assert(.t.len() == 1);
            assert(is_int(.t.id()));
        """)

        client2.close()
        await client2.wait_closed()

    async def test_id_field_for_loop(self, client: Client):
        await client.query("""//ti
            set_type('Item', {
                id: '#',
                name: 'str',
            });
            set_type('NoId', {
                name: 'str',
            });

            .item = Item{name: 'Book'};
            .no_id = NoId{name: 'Pen'};
        """)

        res = await client.query("""//ti
            pairs = [];
            for (k, v in .item) {
                pairs.push([k, v]);
            };

            keys_only = [];
            for (k in .item) {
                keys_only.push(k);
            };

            no_id_pairs = [];
            for (k, v in .no_id) {
                no_id_pairs.push([k, v]);
            };

            [
                pairs == [['id', .item.id()], ['name', 'Book']],
                keys_only == ['id', 'name'],
                no_id_pairs == [['name', 'Pen']],
            ];
        """)
        self.assertEqual(res, [True, True, True])

    async def test_id_field_template_render(self, client: Client):
        await client.query("""//ti
            set_type('Article', {
                id: '#',
                title: 'str',
            });

            .article = Article{title: 'Hello World'};
        """)

        res = await client.query("""//ti
            tpl = template('Article #{ id }: { title }');
            rendered_article = tpl.render(.article);
            rendered_article == `Article #{.article.id()}: Hello World`;
        """)
        self.assertIs(res, True)


if __name__ == '__main__':
    run_test(TestIdField())
