#include "harness.h"

#include <string.h>

#include "syn/attr.h"
#include "syn/defs.h"
#include "syn/engine.h"
#include "text/piece.h"

/* Ordinary shell words must not acquire option, number or comment spans
 * from their interior. Real word-start options and comments, arithmetic,
 * variables and heredoc bodies retain their existing attributes. */
typedef struct ShWordCase {
    const char *line;
    const char *word;
    u8 attr;
} ShWordCase;

static u8 sh_attr_at(const SynLineOut *out, u32 off)
{
    u32 i;

    for (i = 0U; i < out->n; i++) {
        u32 hi = out->spans[i].start + out->spans[i].len;

        if (off >= out->spans[i].start && off < hi)
            return out->spans[i].attr;
    }
    return UINT8_MAX;
}

static void sh_assert_cases(const ShWordCase *cases, size_t n)
{
    const SynDef *def = yew_syn_def_for(yew_syn_lang_named("sh"));
    SynEngine *engine;
    size_t i;

    YEW_ASSERT_NOT_NULL(def);
    engine = yew_syn_engine_new((SynDef *)def);
    YEW_ASSERT_NOT_NULL(engine);
    for (i = 0U; i < n; i++) {
        SynSpan spans[256];
        SynLineOut out = {spans, 0U, YEW_ARRAY_LEN(spans), 0U, 0U};
        const char *found = strstr(cases[i].line, cases[i].word);
        u32 off;
        u32 end;

        YEW_ASSERT_NOT_NULL(found);
        yew_syn_line(engine, YEW_SYN_STATE_ROOT,
                     (const u8 *)cases[i].line,
                     (u32)strlen(cases[i].line), &out);
        YEW_ASSERT_EQ_U64(out.stop, YEW_SYN_STOP_OK);
        off = (u32)(found - cases[i].line);
        end = off + (u32)strlen(cases[i].word);
        for (; off < end; off++)
            YEW_ASSERT_EQ_U64(sh_attr_at(&out, off), cases[i].attr);
    }
    yew_syn_engine_free(engine);
}

void test_syn_sh_options_inside_words_are_text(void)
{
    static const ShWordCase cases[] = {
        {"./lane-take.sh", "lane-take.sh", YEW_ATTR_TEXT},
        {"printf x86_64-linux-musl", "-linux-musl", YEW_ATTR_TEXT},
        {"printf $HOME/foo-bar", "foo-bar", YEW_ATTR_TEXT},
        {"A=foo-bar", "foo-bar", YEW_ATTR_TEXT},
        {"case \"$name\" in foo-bar)", "foo-bar", YEW_ATTR_TEXT},
        {"case \"$name\" in *-linux-musl)", "-linux-musl", YEW_ATTR_TEXT},
        {"printf prefix--force", "--force", YEW_ATTR_TEXT},
    };

    sh_assert_cases(cases, YEW_ARRAY_LEN(cases));
}

void test_syn_sh_identifiers_keep_digits(void)
{
    static const ShWordCase cases[] = {
        {"printf x86", "x86", YEW_ATTR_TEXT},
        {"printf version2", "version2", YEW_ATTR_TEXT},
        {"printf lib64", "lib64", YEW_ATTR_TEXT},
        {"printf foo9bar", "foo9bar", YEW_ATTR_TEXT},
        {"A=x86_64", "x86_64", YEW_ATTR_TEXT},
    };

    sh_assert_cases(cases, YEW_ARRAY_LEN(cases));
}

void test_syn_sh_hash_inside_words_is_text(void)
{
    static const ShWordCase cases[] = {
        {"printf file#part", "file#part", YEW_ATTR_TEXT},
        {"A=foo#bar", "foo#bar", YEW_ATTR_TEXT},
        {"printf /cache/foo#bar", "/cache/foo#bar", YEW_ATTR_TEXT},
    };

    sh_assert_cases(cases, YEW_ARRAY_LEN(cases));
}

void test_syn_sh_word_start_controls(void)
{
    static const ShWordCase cases[] = {
        {"-n", "-n", YEW_ATTR_CONSTANT},
        {"printf -n --force -xvf", "-n", YEW_ATTR_CONSTANT},
        {"printf -n --force -xvf", "--force", YEW_ATTR_CONSTANT},
        {"printf -n --force -xvf", "-xvf", YEW_ATTR_CONSTANT},
        {"printf --", "--", YEW_ATTR_TEXT},
        {"printf $((a-1))", "a", YEW_ATTR_VARIABLE},
        {"printf $((a-1))", "-", YEW_ATTR_OPERATOR},
        {"printf $((a-1))", "1", YEW_ATTR_NUMBER},
        {"printf $((x86-1))", "x86", YEW_ATTR_VARIABLE},
        {"printf $x86", "$x86", YEW_ATTR_VARIABLE},
        {"# comment", "# comment", YEW_ATTR_COMMENT},
        {"printf file # comment", "# comment", YEW_ATTR_COMMENT},
        {"printf file;# comment", ";", YEW_ATTR_OPERATOR},
        {"printf file;# comment", "# comment", YEW_ATTR_COMMENT},
        {"printf file&&# comment", "&&", YEW_ATTR_OPERATOR},
        {"printf file&&# comment", "# comment", YEW_ATTR_COMMENT},
        {"(# comment", "(", YEW_ATTR_PUNCT_BRACKET},
        {"(# comment", "# comment", YEW_ATTR_COMMENT},
    };

    sh_assert_cases(cases, YEW_ARRAY_LEN(cases));
}

void test_syn_sh_word_fragments_keep_boundaries(void)
{
    static const ShWordCase cases[] = {
        {"printf path/#literal", "#literal", YEW_ATTR_TEXT},
        {"printf 'word'#literal", "#literal", YEW_ATTR_TEXT},
        {"printf \"word\"#literal", "#literal", YEW_ATTR_TEXT},
        {"printf x[0]#literal", "#literal", YEW_ATTR_TEXT},
        {"printf x{word}#literal", "#literal", YEW_ATTR_TEXT},
        {"printf foo\\ #literal", "#literal", YEW_ATTR_TEXT},
        {"printf $x#literal", "#literal", YEW_ATTR_TEXT},
        {"printf ${x}#literal", "#literal", YEW_ATTR_TEXT},
        {"printf $((1))#literal", "#literal", YEW_ATTR_TEXT},
        {"printf $(printf x)#literal", "#literal", YEW_ATTR_TEXT},
        {"printf `printf x`#literal", "#literal", YEW_ATTR_TEXT},
        {"printf /-n", "-n", YEW_ATTR_TEXT},
        {"printf 'word'-n", "-n", YEW_ATTR_TEXT},
        {"printf foo\\ -n", "-n", YEW_ATTR_TEXT},
        {"printf x>#comment", "#comment", YEW_ATTR_COMMENT},
    };

    sh_assert_cases(cases, YEW_ARRAY_LEN(cases));
}

void test_syn_sh_make_recipe_word_start_is_comment(void)
{
    const SynDef *def = yew_syn_def_for(yew_syn_lang_named("make"));
    SynEngine *engine;
    SynBuf syn;
    TextBuf *tb;
    SynSettleReport report;
    SynSpan spans[64];
    SynLineOut out = {spans, 0U, YEW_ARRAY_LEN(spans), 0U, 0U};
    static const char source[] = "all:\n\tprintf ok\n\t# shell comment\n";
    static const char recipe[] = "\t# shell comment";
    u32 pass;
    u32 off;

    YEW_ASSERT_NOT_NULL(def);
    engine = yew_syn_engine_new((SynDef *)def);
    YEW_ASSERT_NOT_NULL(engine);
    tb = yew_textbuf_from_bytes((const u8 *)source, strlen(source));
    YEW_ASSERT_NOT_NULL(tb);
    yew_syn_buf_init(&syn);
    yew_syn_buf_bind(&syn, engine);
    yew_syn_attach(&syn, yew_syn_lang_named("make"), tb);
    for (pass = 0U; pass < 64U; pass++) {
        bool loaded;

        yew_syn_settle(&syn, tb, LINENO(0U),
                       LINENO(yew_textbuf_line_count(tb)), INT64_MAX, &report);
        loaded = yew_syn_embed_pump(&syn, engine, INT64_MAX);
        if (report.fixpoint && syn.embed_pending_count == 0U && !loaded)
            break;
    }
    YEW_ASSERT(pass < 64U);
    YEW_ASSERT_NOT_NULL(yew_syn_def_resident(engine, yew_syn_lang_named("sh")));
    YEW_ASSERT(syn.entry.len > 2U);
    yew_syn_line(engine, syn.entry.data[2], (const u8 *)recipe,
                 (u32)strlen(recipe), &out);
    YEW_ASSERT_EQ_U64(out.stop, YEW_SYN_STOP_OK);
    YEW_ASSERT_EQ_U64(sh_attr_at(&out, 0U), YEW_ATTR_WHITESPACE_SPECIAL);
    for (off = 1U; off < strlen(recipe); off++)
        YEW_ASSERT_EQ_U64(sh_attr_at(&out, off), YEW_ATTR_COMMENT);
    yew_syn_detach(&syn);
    yew_textbuf_free(tb);
    yew_syn_engine_free(engine);
}
