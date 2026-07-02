#include <yed/plugin.h>
#include <yed/syntax.h>

static yed_syntax syn;

#define _CHECK(x, r)                                                      \
do {                                                                      \
    if (x) {                                                              \
        LOG_FN_ENTER();                                                   \
        yed_log("[!] " __FILE__ ":%d regex error for '%s': %s", __LINE__, \
                r,                                                        \
                yed_syntax_get_regex_err(&syn));                          \
        LOG_EXIT();                                                       \
    }                                                                     \
} while (0)

#define SYN()          yed_syntax_start(&syn)
#define ENDSYN()       yed_syntax_end(&syn)
#define APUSH(s)       yed_syntax_attr_push(&syn, s)
#define APOP(s)        yed_syntax_attr_pop(&syn)
#define RANGE(r)       _CHECK(yed_syntax_range_start(&syn, r), r)
#define ONELINE()      yed_syntax_range_one_line(&syn)
#define SKIP(r)        _CHECK(yed_syntax_range_skip(&syn, r), r)
#define ENDRANGE(r)    _CHECK(yed_syntax_range_end(&syn, r), r)
#define REGEX(r)       _CHECK(yed_syntax_regex(&syn, r), r)
#define REGEXSUB(r, g) _CHECK(yed_syntax_regex_sub(&syn, r, g), r)
#define KWD(k)         yed_syntax_kwd(&syn, k)

#ifdef __APPLE__
#define WB "[[:>:]]"
#else
#define WB "\\b"
#endif

void estyle(yed_event *event)   { yed_syntax_style_event(&syn, event);         }
void ebuffdel(yed_event *event) { yed_syntax_buffer_delete_event(&syn, event); }
void ebuffmod(yed_event *event) { yed_syntax_buffer_mod_event(&syn, event);    }
void eline(yed_event *event)  {
    yed_frame *frame;

    frame = event->frame;

    if (!frame
    ||  !frame->buffer
    ||  frame->buffer->kind != BUFF_KIND_FILE
    ||  frame->buffer->ft != yed_get_ft("YAML")) {
        return;
    }

    yed_syntax_line_event(&syn, event);
}


void unload(yed_plugin *self) {
    yed_syntax_free(&syn);
}

int yed_plugin_boot(yed_plugin *self) {
    yed_event_handler style;
    yed_event_handler buffdel;
    yed_event_handler buffmod;
    yed_event_handler line;


    YED_PLUG_VERSION_CHECK();

    yed_plugin_set_unload_fn(self, unload);

    style.kind = EVENT_STYLE_CHANGE;
    style.fn   = estyle;
    yed_plugin_add_event_handler(self, style);

    buffdel.kind = EVENT_BUFFER_PRE_DELETE;
    buffdel.fn   = ebuffdel;
    yed_plugin_add_event_handler(self, buffdel);

    buffmod.kind = EVENT_BUFFER_POST_MOD;
    buffmod.fn   = ebuffmod;
    yed_plugin_add_event_handler(self, buffmod);

    line.kind = EVENT_LINE_PRE_DRAW;
    line.fn   = eline;
    yed_plugin_add_event_handler(self, line);


    SYN();
        APUSH("&code-comment");
            RANGE("#");
                ONELINE();
            ENDRANGE("$");
        APOP();

        /* Document markers: --- and ... */
        APUSH("&code-preprocessor");
            REGEXSUB("^(---|\\.\\.\\.)([[:space:]]|$)", 1);
        APOP();

        /* Keys: "key:" at the start of a mapping entry (allowing leading
         * whitespace and an optional block-sequence dash). */
        APUSH("&code-keyword");
            REGEXSUB("^[[:space:]]*(-[[:space:]]+)?([^][{}:#&*!|>'\"%@`[:space:]][^:#]*):([[:space:]]|$)", 2);
            REGEXSUB("^[[:space:]]*(-[[:space:]]+)?(\"[^\"]*\"|'[^']*'):([[:space:]]|$)", 2);
        APOP();

        /* Anchors (&a), aliases (*a), tags (!!str, !foo), merge key (<<) */
        APUSH("&code-typename");
            REGEXSUB("(&[[:alnum:]_-]+)"WB, 1);
            REGEXSUB("(\\*[[:alnum:]_-]+)"WB, 1);
            REGEXSUB("(!!?[[:alnum:]_/.-]*)", 1);
            REGEXSUB("(<<)[[:space:]]*:", 1);
        APOP();

        /* Block scalar indicators: | and > with optional chomp/indent */
        APUSH("&code-preprocessor");
            REGEXSUB(":[[:space:]]+([|>][+-]?[0-9]?)[[:space:]]*$", 1);
            REGEXSUB("^[[:space:]]*-[[:space:]]+([|>][+-]?[0-9]?)[[:space:]]*$", 1);
        APOP();

        /* Constants: booleans and null (YAML is case-insensitive-ish; cover
         * the common spellings). */
        APUSH("&code-constant");
            REGEXSUB("(^|[[:space:]:,[{])(true|True|TRUE|false|False|FALSE)"WB, 2);
            REGEXSUB("(^|[[:space:]:,[{])(yes|Yes|YES|no|No|NO|on|On|ON|off|Off|OFF)"WB, 2);
            REGEXSUB("(^|[[:space:]:,[{])(null|Null|NULL)"WB, 2);
            /* `~` is a non-word char, so a trailing \b would never match;
             * anchor on a following flow terminator or whitespace instead. */
            REGEXSUB("(^|[[:space:]:,[{])(~)([]},[:space:]]|$)", 2);
        APOP();

        /* Numbers: ints, floats, hex, and .inf/.nan */
        APUSH("&code-number");
            REGEXSUB("(^|[[:space:]:,[{])(-?[[:digit:]]+\\.[[:digit:]]+([eE][-+]?[[:digit:]]+)?)"WB, 2);
            REGEXSUB("(^|[[:space:]:,[{])(-?[[:digit:]]+)"WB, 2);
            REGEXSUB("(^|[[:space:]:,[{])(0[xX][0-9a-fA-F]+)"WB, 2);
            REGEXSUB("(^|[[:space:]:,[{])(-?\\.(inf|Inf|INF|nan|NaN|NAN))"WB, 2);
        APOP();

        /* Strings */
        APUSH("&code-string");
            RANGE("\""); SKIP("\\\\\""); ENDRANGE("\"");
            RANGE("'");  SKIP("''");     ENDRANGE("'");
        APOP();
    ENDSYN();

    return 0;
}
