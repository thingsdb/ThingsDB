"""Source ThingsDB language definition file.
"""
import re

from pyleri import (
    Grammar,
    Keyword,
    Regex,
    Choice as Choice_,
    Sequence,
    Ref,
    Prio,
    Token,
    Tokens,
    Repeat,
    List as List_,
    Optional,
    THIS,
)

# names have a max length of 255 characters
RE_NAME = r'^[A-Za-z_][0-9A-Za-z_]{0,254}(?![0-9A-Za-z_])'
STRICT = 1


class Choice(Choice_):
    def __init__(self, *args, most_greedy=None, **kwargs):
        if most_greedy is None:
            most_greedy = False
        super().__init__(*args, most_greedy=most_greedy, **kwargs)


class List(List_):
    def __init__(self, *args, opt=None, **kwargs):
        if opt is None:
            opt = True
        super().__init__(*args, opt=opt, **kwargs)


class LangDef(Grammar):
    RE_KEYWORDS = re.compile(RE_NAME)

    x_array = Token('[')
    x_assign = Tokens('= += -= *= /= %= &= ^= |=')
    x_block = Token('{')
    x_chain = Tokens('.. .')
    x_closure = Token('|')
    x_function = Token('(')
    x_index = Token('[')
    x_parenthesis = Token('(')
    x_preopr = Regex(r'(\s*~)*(\s*!|\s*[\-+](?=[^0-9]))*')
    x_ternary = Token('?')
    x_thing = Token('{')
    x_ano = Token('&{')
    x_template = Token('`')
    x_function_close = Regex(r'\)!?')

    template = Sequence(
        x_template,
        Repeat(Choice(
            Regex(r"([^`{}]|``|{{|}})+"),
            Sequence('{', THIS, '}')
        )),
        x_template
    )

    t_false = Keyword('false')
    t_float = Regex(
        r'[-+]?(inf|nan|[0-9]*\.[0-9]+(e[+-][0-9]+)?)'
        r'(?![0-9A-Za-z_\.])')
    t_int = Regex(
        r'[-+]?((0b[01]+)|(0o[0-8]+)|(0x[0-9a-fA-F]+)|([0-9]+))'
        r'(?![0-9A-Za-z_\.])')

    t_nil = Keyword('nil')
    t_regex = Regex(r'/((?:.(?!(?<![\\])/))*.?)/[a-z]*')
    t_string = Regex(r"""(((?:'(?:[^']*)')+)|((?:"(?:[^"]*)")+))""")
    t_true = Keyword('true')

    name = Regex(RE_NAME)

    hint_opt_name = Sequence(name, Optional('?'))
    hint_mp = Ref()
    hint_mp_ti = Sequence('{', List(Sequence(hint_opt_name, ':', hint_mp)), '}')
    hint_mp_arr = Sequence('[', List(hint_mp), ']')
    hint_mp_list = Sequence(Keyword('list'), '<', hint_mp, '>')
    hint_mp_thing = Sequence(Keyword('thing'), '<', hint_mp, '>')
    hint_mp_union = Sequence('(', List(hint_mp, delimiter='|', mi=1, opt=False), ')')

    hint_mp = Choice(
        hint_mp_list,
        hint_mp_thing,
        name,          # str, int, float, bool, bytes, nil, any
        hint_mp_union,
        hint_mp_ti,
        hint_mp_arr,
        t_string,
        t_int,
    )
    hint_mpdata = Sequence(Keyword('mpdata'), '<', hint_mp, '>')

    hint = Ref()
    hint_ti = Sequence('{', List(Sequence(hint_opt_name, ':', hint)), '}')
    hint_arr = Sequence('[', List(hint), ']')
    hint_set = Sequence(Keyword('set'), '<', hint, '>')
    hint_list = Sequence(Keyword('list'), '<', hint, '>')
    hint_dict = Sequence(Keyword('dict'), '<', Choice(
        Keyword('any'),
        Keyword('uuid'),
        Keyword('int'),
        Keyword('str'),
    ), ':', hint, '>')
    hint_wrap = Sequence(Keyword('wrap'), '<', Choice(
        hint_ti,
        name
    ), ':', Choice(
        hint_ti,
        name
    ), '>')
    hint_future = Sequence(Keyword('future'), '<', hint, '>')
    hint_thing = Sequence(Keyword('thing'), '<', hint, '>')
    hint_union = Sequence('(', List(hint, delimiter='|', mi=1, opt=False), ')')

    hint = Choice(
        hint_list,
        hint_dict,
        hint_thing,
        hint_set,
        hint_future,
        hint_wrap,
        hint_mpdata,
        name,
        hint_union,
        hint_ti,
        hint_arr,
        t_string,
        t_int,
    )

    ret_hint = Sequence('->', hint_union)
    var_hint = Sequence(':', hint)
    closure_vars = List(Sequence(name, Optional(var_hint)))
    closure = Sequence(x_closure, closure_vars, '|', Optional(ret_hint), THIS)
    t_ano = Sequence(x_ano, List(Sequence(name, ':', Optional(THIS))), '}')
    thing = Sequence(x_thing, List(Sequence(name, ':', Optional(THIS))), '}')
    array = Sequence(x_array, List(THIS), ']')
    function = Sequence(x_function, List(THIS), x_function_close)
    instance = Repeat(thing, mi=1, ma=1)  # will be exported as `cleri_dup_t`
    enum_ = Sequence(x_thing, Choice(name, closure), '}')

    opr0_mul_div_mod = Tokens('* / %')
    opr1_add_sub = Tokens('+ -')
    opr2_bitwise_shift = Tokens('<< >>')
    opr3_bitwise_and = Tokens('&')
    opr4_bitwise_xor = Tokens('^')
    opr5_bitwise_or = Tokens('|')
    opr6_compare = Tokens('== != <=> <= >= < >')
    opr7_cmp_and = Token('&&')
    opr8_cmp_or = Token('||')
    opr9_ternary = Sequence(x_ternary, THIS, ':')

    operations = Sequence(THIS, Choice(
        # make sure `ternary`, `and` and `or` is on top so we can stop
        # at the first match; The bitwise shift must be before compare.
        opr9_ternary,
        opr8_cmp_or,
        opr7_cmp_and,
        opr2_bitwise_shift,
        opr6_compare,
        opr5_bitwise_or,
        opr4_bitwise_xor,
        opr3_bitwise_and,
        opr1_add_sub,
        opr0_mul_div_mod,
    ), THIS)

    assign = Sequence(x_assign, THIS)

    name_opt_more = Sequence(name, Optional(Choice(function, assign)))
    var_opt_more = Sequence(
        name,
        Optional(Choice(function, assign, instance, enum_)))

    # note: slice is also used for a simple index
    slice = List(Optional(THIS), delimiter=':', ma=3, opt=False)

    index = Repeat(Sequence(
        x_index, slice, ']',
        Optional(Sequence(x_assign, THIS))
    ))

    chain = Ref()
    chain = Sequence(
        x_chain,
        name_opt_more,
        index,
        Optional(chain),
    )

    block = Sequence(
        x_block,
        List(THIS, delimiter=Repeat(';', mi=STRICT), mi=1),
        '}')

    parenthesis = Sequence(x_parenthesis, THIS, ')')

    k_if = Keyword('if')
    k_else = Keyword('else')
    k_return = Keyword('return')
    k_for = Keyword('for')
    k_in = Keyword('in')
    k_continue = Keyword('continue')
    k_break = Keyword('break')

    if_statement = Sequence(
        k_if,
        '(',
        THIS,
        ')',
        THIS,
        Optional(Sequence(k_else, THIS)))

    return_statement = Sequence(
        k_return,
        List(THIS, mi=0, ma=3, opt=False))

    for_statement = Sequence(
        k_for,
        '(',
        List(name, mi=1, opt=False),
        k_in,
        THIS,
        ')',
        THIS)

    expression = Sequence(
        x_preopr,
        Choice(
            chain,
            # start immutable values
            t_false,
            t_nil,
            t_true,
            t_float,
            t_int,
            t_string,
            t_regex,
            t_ano,
            # end immutable values
            template,
            var_opt_more,
            thing,
            array,
            parenthesis,
        ),
        index,
        Optional(chain),
    )

    statement = Prio(
        k_continue,
        k_break,
        Choice(
            if_statement,
            return_statement,
            for_statement,
            closure,
            expression,
            block,
        ),
        operations)

    START = List(statement, delimiter=Repeat(';', mi=STRICT))


grammar2 = r"""
    cleri_grammar_t *grammar = cleri_grammar2(
            START,
            "^[A-Za-z_][0-9A-Za-z_]{0,254}(?![0-9A-Za-z_])",
            "("
            "(\\s+)|"
            "((?s)\\/\\/.*?(\\r?\\n|$))|"
            "((?s)\\/\\*.*?\\*\\/)"
            ")*");
    return grammar;
}
"""


if __name__ == '__main__':
    langdef = LangDef()
    res = langdef.parse(r'''1 << 4;''')
    print(res.is_valid)

    res = langdef.parse(r'''/./;''')
    print(res.is_valid)

    res = langdef.parse(r'''|x|...)''')
    print(res.is_valid)

    res = langdef.parse(r'''a = 5;''')
    print(res.is_valid)

    res = langdef.parse(r"""//ti
        if (x > 5) {
            return {x: x}, 5;
        }
    """)
    print(res.is_valid)

    res = langdef.parse(r"""//ti
        for (x in range(3)) {
            if (x < 2) continue;
            return {x: x}, 5;
        }
    """)
    print(res.is_valid)

    # exit(0)

    c, h = langdef.export_c(target='langdef', headerf='<langdef/langdef.h>')
    with open('../src/langdef/langdef.c', 'w') as cfile:
        # Overwrite the old export (last 127 chars)
        c = c.replace(
            'cleri_grammar_t * compile_langdef(void)',
            'cleri_grammar_t *compile_langdef(void)')
        c = c.replace('<=> == != <= >= < >', '== != <=> <= >= < >')
        cfile.write(c[:-127])
        cfile.write(grammar2)


    with open('../inc/langdef/langdef.h', 'w') as hfile:
        h = h.replace('''
cleri_grammar_t * compile_langdef(void);
''', '''
cleri_grammar_t *compile_langdef(void);

/* TODO: (COMPAT) For compatibility with < v1.5 (old syntax) */
cleri_grammar_t *compile_compat1(void);

/* TODO: (COMPAT) For compatibility with < v1.10.1 (without ! syntax) */
cleri_grammar_t *compile_compat2(void);
''')
        hfile.write(h)

    print('Finished export to c')
