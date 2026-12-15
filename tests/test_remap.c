#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "remap.h"

static RemapConfig cfg;
static RemapState state;
static char text[MAX_INI_BYTES + 2];

static int parse(const char *s)
{
    size_t n = strlen(s);
    assert(n < sizeof(text));
    memcpy(text, s, n + 1);
    state = (RemapState){0};
    return remap_parse(&cfg, text, n);
}

static unsigned step(unsigned keys)
{
    return remap_step(&cfg, &state, 1, keys);
}

static void rejected(const char *s)
{
    assert(!parse(s));
    assert(!cfg.count && !cfg.logging);
}

int main(void)
{
    unsigned home = PSP_CTRL_HOME, start = PSP_CTRL_START | PSP_CTRL_SELECT;
    unsigned vol = PSP_CTRL_VOLUP | PSP_CTRL_VOLDOWN;
    assert(parse("# nothing here\r\nlogging = 0\r\n") && !cfg.count && !cfg.logging);
    assert(parse("\xef\xbb\xbfMoDel = street\r\n logging = 1 ; ok\r\n"
                 " SELECT + start = HOME # one\nvolup+voldown=note"));
    assert(cfg.count == 2 && cfg.model == remap_family(10) && cfg.logging);
    assert(!step(start) && !step(0) && !step(PSP_CTRL_SELECT));
    assert(step(start) == home);
    for (int i = 0; i < 80; ++i) assert(!step(start));
    assert(!step(PSP_CTRL_SELECT) && step(start) == home);
    for (int i = 0; i < 10; ++i) assert(!step(0));
    assert(step(start | vol) == (home | PSP_CTRL_NOTE));
    for (int i = 0; i < 10; ++i) assert(!step(0));
    assert(!step(vol | PSP_CTRL_HOLD) && !step(vol));
    assert(!step(0) && !remap_step(&cfg, &state, 0, 0) && !step(vol));
    assert(!step(0) && step(vol) == PSP_CTRL_NOTE);

    assert(parse("PS+up=volup\nVOLUP+R=screen\nhome+down=voldown"));
    assert(!step(0));
    assert(step(home | PSP_CTRL_UP) == PSP_CTRL_VOLUP);
    /* A tap ends while the previous pulse is still visible. Keep HOME down. */
    for (int i = 0; i < 4; ++i) assert(!step(home | PSP_CTRL_VOLUP));
    for (int i = 0; i < 4; ++i) assert(!step(home | PSP_CTRL_UP));
    assert(step(home | PSP_CTRL_UP) == PSP_CTRL_VOLUP);
    for (int i = 0; i < 40; ++i) assert(!step(home | PSP_CTRL_UP));
    assert(!step(home) && step(home | PSP_CTRL_DOWN) == PSP_CTRL_VOLDOWN);
    for (int i = 0; i < 12; ++i) assert(!step(home));
    assert(step(home | PSP_CTRL_UP) == PSP_CTRL_VOLUP);
    for (int i = 0; i < 40; ++i) assert(!step(PSP_CTRL_VOLUP | PSP_CTRL_RTRIGGER));
    assert(!step(0) && !step(home | PSP_CTRL_UP | PSP_CTRL_DOWN));
    assert(!step(home | PSP_CTRL_DOWN) && !step(0));
    assert(step(home | PSP_CTRL_DOWN) == PSP_CTRL_VOLDOWN);
    for (int i = 0; i < 12; ++i) assert(!step(home));
    assert(!step(home | PSP_CTRL_HOLD) && !step(home) && !step(home | PSP_CTRL_UP));
    assert(!step(0) && !step(home) && !remap_step(&cfg, &state, 0, 0));
    assert(!step(home) && !step(home | PSP_CTRL_UP) && !step(0));
    assert(step(home | PSP_CTRL_UP) == PSP_CTRL_VOLUP);
    assert(parse("ltrigGer + Rtrigger + SQUARE = SCREEN\n"));
    assert(!step(0) && !step(PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER));
    assert(step(PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER | PSP_CTRL_SQUARE) == PSP_CTRL_SCREEN);
    for (int i = 0; i < 10; ++i) assert(!step(PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER));
    assert(step(PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER | PSP_CTRL_SQUARE) == PSP_CTRL_SCREEN);

    static const char *bad[] = {
        "UP=VOLUP", "UP+=NOTE", "+UP=NOTE", "HOME+PS=SCREEN", "R+R=NOTE",
        "UP+LEFT+L+R=NOTE", "L+R=R", "HOLD+L=HOME", "L+R=HOLD", "A+B=NOTE",
        "HOME+UP=HOME", "L+R=CROSS", "L+R=SCREEN+NOTE", "L+R=NOPE", "L++R=NOTE",
        "L+R=START\nR+L=NOTE", "L+R+UP=NOTE\nL+R=HOME", "L+R=NOTE\nUP+L+R=HOME",
        "L+R=NOTE\nlogging=1\nbad", "logging=2", "logging=1\nlogging=0",
        "model=1000\nmodel=1000", "model=1100", "model=", "logging=1\rL+R=HOME",
        "L+R=HOME\nSCREEN+UP=NOTE\npartial", "L+R==HOME", "logging=-1"
    };
    for (size_t i = 0; i < sizeof(bad)/sizeof(*bad); ++i) rejected(bad[i]);
    char nul[] = "L+R=HOME\0+";
    assert(!remap_parse(&cfg, nul, sizeof(nul)-1));
    memset(text,' ',sizeof(text));
    assert(!remap_parse(&cfg, text, MAX_INI_BYTES+1));
    assert(remap_parse(&cfg, text, MAX_INI_BYTES));
    const char *keys[] = {"UP","DOWN","LEFT","RIGHT","CIRCLE","CROSS","SQUARE",
        "TRIANGLE","L","R","SCREEN","VOLUP","VOLDOWN","START","SELECT","NOTE"};
    char buf[1024] = "";
    for (int i = 0; i < MAX_BINDINGS; ++i) {
        char line[64];
        snprintf(line,sizeof(line),"%s+%s=home\n",keys[i],keys[(i+1)%16]);
        strcat(buf,line);
    }
    assert(parse(buf) && cfg.count == MAX_BINDINGS);
    strcat(buf,"L+UP=HOME\n");
    rejected(buf);
    unsigned int random = 17;
    for (int i = 0; i < 5000; ++i) {
        unsigned length = i % 256;
        for (unsigned j = 0; j < length; ++j) {
            random = 1664525u*random+1013904223u;
            text[j] = (char)(random >> 24);
        }
        if (!remap_parse(&cfg, text, length)) assert(!cfg.count && !cfg.logging);
        assert(cfg.count <= MAX_BINDINGS);
    }
    puts("Host tests passed: held modifiers, legacy chords, echo, HOLD, read failure, aliases, conflicts, bounds, 5000 malformed-input probes");
}
