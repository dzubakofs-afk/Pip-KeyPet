#include "pipproto.h"
#include <stdio.h>
#include <string.h>

static int fail(const char *m) { fprintf(stderr, "%s\n", m); return 1; }

int main(void)
{
    pip_cmd_t c;
    pip_dev_t d;
    char js[800];
    if (pipproto_is("\x10GB({\"t\":\"notify\"})")) return fail("GB is not P1");
    if (pipproto_is("\x10setTime(1)")) return fail("setTime is not P1");
    if (pipproto_parse("P1 {\"op\":\"set\",\"bright\":40,\"click\":0}", &c) != 1) return fail("parse set");
    if (strcmp(c.op, "set") || c.bright != 40 || !(c.fields & PIPF_BRIGHT) || c.click != 0) return fail("fields");
    {
        pip_cmd_t bad;
        if (pipproto_parse("P1 {not json", &bad) != -1) return fail("bad json");
    }
    pip_dev_init(&d);
    if (!pip_dev_apply(&d, &c) || d.bright != 40 || d.click != 0 || d.power != 30) return fail("apply");
    memset(&c, 0, sizeof c);
    if (pipproto_parse("P1 {\"op\":\"pet\"}", &c) != 1 || !pip_dev_apply(&d, &c) || strcmp(d.react, "pet") || d.pets != 1)
        return fail("pet");
    if (pipproto_parse("P1 {\"op\":\"find\"}", &c) != 1 || !pip_dev_apply(&d, &c) || d.finds != 1) return fail("find");
    if (pipproto_parse("P1 {\"op\":\"remind\"}", &c) != 1 || !pip_dev_apply(&d, &c)) return fail("remind");
    if (pipproto_parse("P1 {\"op\":\"sleep\"}", &c) != 1 || !pip_dev_apply(&d, &c)) return fail("sleep");
    if (pipproto_parse("P1 {\"op\":\"open\",\"id\":\"maze\"}", &c) != 1 || !pip_dev_apply(&d, &c) || strcmp(d.opened, "maze"))
        return fail("open");
    if (pipproto_parse("P1 {\"op\":\"weather\",\"temp\":295,\"code\":800,\"loc\":\"Алматы\"}", &c) != 1) return fail("weather parse");
    if (c.temp_k != 295 || strcmp(c.loc, "Алматы")) return fail("weather fields");
    if (!pip_dev_apply(&d, &c) || strcmp(d.loc, "Алматы")) return fail("weather apply");
    if (pipproto_parse("P1 {\"op\":\"reset\"}", &c) != 1 || !pip_dev_apply(&d, &c) || d.bright != 80 || d.click != 1)
        return fail("reset");
    if (strcmp(d.loc, "")) return fail("reset clears the pushed city");
    if (pipproto_parse("P1 {\"op\":\"nope\"}", &c) != 1 || pip_dev_apply(&d, &c)) return fail("unknown");
    d.bat = 82; d.chg = 1; d.snake = 7; d.mine = 40; d.maze = 3;
    snprintf(d.mood, sizeof d.mood, "happy");
    if (pip_dev_json(&d, js, sizeof js) < 10) return fail("json");
    if (!strstr(js, "\"v\":1") || !strstr(js, "\"bright\":80") || !strstr(js, "\"bat\":82") || !strstr(js, "\"snake\":7")
        || !strstr(js, "\"maze\":3") || !strstr(js, "\"mood\":\"happy\""))
        return fail(js);
    puts("pipproto_test ok");
    return 0;
}
