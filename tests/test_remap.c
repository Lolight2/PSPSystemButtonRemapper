#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "remap.h"

static RemapConfig cfg;
static RemapState state;
static char text[MAX_INI_BYTES + 2];

static int parse_mode(const char *s, RemapMode mode)
{
    size_t n = strlen(s);
    assert(n < sizeof(text));
    memcpy(text, s, n + 1);
    state = (RemapState){0};
    return remap_parse(&cfg, text, n, mode);
}

static int parse(const char *s)
{
    return parse_mode(s, REMAP_VSH);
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

static void check_profiles(void)
{
    const unsigned lr = PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER;
    const unsigned screen = PSP_CTRL_SCREEN, note = PSP_CTRL_NOTE;
    const unsigned sel = PSP_CTRL_SELECT, start = PSP_CTRL_START;
    const char *profile =
        "\xef\xbb\xbfmodel=2000\r\nhome + up = volup\r\n"
        "[ vSh ] ; comment\r\n L + R = SELECT\r\n"
        "[gAmE]\nSCREEN = START\nNOTE = SELECT\n"
        "[pops]\nSCREEN = SELECT\nNOTE = START\n"
        "[ALL] # returns to shared mappings\nPS+DOWN=VOLDOWN\nlogging=1";
    for (RemapMode m = REMAP_VSH; m < REMAP_MODE_COUNT; ++m) {
        assert(parse_mode(profile, m));
        assert(cfg.model == remap_family(1) && cfg.logging == LOG_VERBOSE);
        assert(cfg.count == (m == REMAP_VSH ? 3u : 4u));
        assert(!step(0));
        assert(step(PSP_CTRL_HOME | PSP_CTRL_UP) == PSP_CTRL_VOLUP);
        for (int i = 0; i < 10; ++i) assert(!step(PSP_CTRL_HOME));
        assert(step(PSP_CTRL_HOME | PSP_CTRL_DOWN) == PSP_CTRL_VOLDOWN);
        for (int i = 0; i < 10; ++i) assert(!step(0));
        assert(step(lr) == (m == REMAP_VSH ? sel : 0));
        for (int i = 0; i < 10; ++i) assert(!step(0));
        assert(step(screen) == (m == REMAP_GAME ? start : m == REMAP_POPS ? sel : 0));
        for (int i = 0; i < 10; ++i) assert(!step(0));
        assert(step(note) == (m == REMAP_GAME ? sel : m == REMAP_POPS ? start : 0));
        assert(parse_mode("START+SELECT=HOME\n[ALL]\nVOLUP+VOLDOWN=NOTE",m));
        assert(cfg.count == 2 && !step(0) && step(start|sel) == PSP_CTRL_HOME);
        assert(parse_mode("[XMB]\nL+R=SELECT\n[VSH]\nSQUARE=NOTE",m));
        assert(cfg.count == (m == REMAP_VSH ? 2u : 0u));
        assert(parse_mode("[VSH]\nL=HOME\n[GAME]\nL+R=NOTE\n[POPS]\nL=SELECT",m));
        assert(cfg.count == 1);
        assert(parse_mode("[ALL]\n[VSH]\n[GAME]\n[POPS]",m) && !cfg.count);
    }

    /* A single key is edge-triggered and cannot cascade through a synthetic press. */
    assert(parse("SCREEN=START\nSTART=SELECT\nNOTE=HOME"));
    assert(!step(screen) && state.waiting == screen);
    assert(!step(0) && step(screen) == start);
    for (int i = 0; i < 24; ++i) assert(!step(screen | start));
    assert(!step(start) && !step(0) && step(screen) == start);
    for (int i = 0; i < 12; ++i) assert(!step(0));
    assert(!step(screen | PSP_CTRL_HOLD) && !step(screen) && !step(0));
    assert(!remap_step(&cfg, &state, 0, 0) && !step(screen));
    assert(step(screen | note) == PSP_CTRL_HOME);
    assert(parse("SCREEN=START\nNOTE=SELECT"));
    assert(!step(0) && step(screen | note) == (start | sel));
    assert(parse("UP=VOLUP") && !step(0) && step(PSP_CTRL_UP) == PSP_CTRL_VOLUP);

    const char *invalid[] = {
        "[VSH", "[]", "[ ]", "[UNKNOWN]\nL=START", "[ALL]x", "[ALL]]", "[GAME] L=HOME",
        "[GAME]\nL=START\n[ALL]\nL+R=SELECT", "R=START\n[POPS]\nL+R=SELECT",
        "[ALL]\nR+L=SELECT\n[XMB]\nL=START", "[VSH]\nR=HOME\n[XMB]\nRTRIGGER=NOTE",
        "[POPS]\nR=HOME\n[POPS]\nR=NOTE", "[ALL]\nPS=HOME", "[ALL]\nL=L",
        "NOTE=HOME\n[GAME]\nSCREEN=FOO", "model=go\n[VSH]\nmodel=go",
        "[GAME]\nlogging=0\n[POPS]\nlogging=1", "[ALL]\n=SELECT"
    };
    for (size_t i = 0; i < sizeof(invalid)/sizeof(*invalid); ++i) {
        for (RemapMode m = REMAP_VSH; m < REMAP_MODE_COUNT; ++m) {
            assert(!parse_mode(invalid[i],m) && !cfg.count && !cfg.logging);
        }
    }
    assert(!parse_mode("SCREEN=START",REMAP_MODE_COUNT) && !cfg.count);
    assert(!parse_mode("SCREEN=START",(RemapMode)-1) && !cfg.count);
    puts("Scoped singles, shared bindings, aliases, conflict rules and held/echo recovery passed");
}

static void check_isolation(void)
{
    unsigned sel = PSP_CTRL_SELECT, start = PSP_CTRL_START;
    unsigned l = PSP_CTRL_LTRIGGER, r = PSP_CTRL_RTRIGGER;
    unsigned vol = PSP_CTRL_VOLUP, screen = PSP_CTRL_SCREEN;
    unsigned hot = vol | l, other = vol | r;
    const char *profile = "VOLUP+L=SELECT\nVOLUP+R=START\nUP+DOWN=SCREEN";
    assert(parse(profile) && cfg.logging == LOG_FAILURES);
    assert(parse("logging=2\nL+R=HOME") && cfg.logging == LOG_FAILURES);
    assert(parse(profile));
    /* A held output must never fire, even on a fresh chord. A shared
       modifier still works with a different trigger. */
    assert(!step(sel) && state.waiting == sel);
    assert(!step(sel | hot) && !step(sel | vol));
    assert(step(sel | other) == start);
    for (int i = 0; i < 50; i++) assert(!step(sel | other));
    assert(!step(sel | vol) && step(sel | other) == start);
    for (int i = 0; i < 10; i++) assert(!step(hot));
    assert(!step(0) && step(hot) == sel);
    /* A held input at boot, after HOLD or after losing a sample also
       disables only the shortcuts needing that input. */
    for (int reset = 0; reset < 3; reset++) {
        assert(parse(profile));
        if (reset) {
            assert(!step(0));
            assert(!remap_step(&cfg, &state, reset == 1, PSP_CTRL_HOLD));
        }
        assert(!step(l) && !step(hot));
        assert(!step(l) && step(l | other) == start);
        for (int i = 0; i < 12; i++) assert(!step(l | other));
        assert(!step(0) && step(hot) == sel);
    }
    /* Overlaps cancel in either order. The disjoint third action survives. */
    for (int reverse = 0; reverse < 2; reverse++) {
        assert(parse(reverse ? "VOLUP+R=START\nVOLUP+L=SELECT\nUP+DOWN=SCREEN" : profile));
        assert(!step(0));
        assert(step(hot | other | PSP_CTRL_UP | PSP_CTRL_DOWN) == screen);
        for (int i = 0; i < 14; i++) assert(!step(hot));
        assert(!step(0) && step(hot) == sel);
    }
    /* A stuck echo may neither chain into another combination nor block
       independent taps. Keep masking it across subsequent pulses. */
    assert(parse("VOLUP+L=SELECT\nSELECT+R=NOTE\nUP+DOWN=SCREEN"));
    assert(!step(0) && step(hot) == sel);
    for (int pass = 0; pass < 3; pass++) {
        for (int i = 0; i < 16; i++) assert(!step(sel | r));
        assert(step(sel | r | PSP_CTRL_UP | PSP_CTRL_DOWN) == screen);
    }
    for (int i = 0; i < 10; i++) assert(!step(0));
    assert(step(sel | r) == PSP_CTRL_NOTE);
    /* A second shortcut can be used while the first is held without
       retriggering the first, even if its output also stays down. */
    assert(parse(profile) && !step(0) && step(hot) == sel);
    for (int i = 0; i < 12; i++) assert(!step(hot | sel));
    assert(step(hot | sel | PSP_CTRL_UP | PSP_CTRL_DOWN) == screen);
    for (int i = 0; i < 30; i++) assert(!step(hot | sel));
    /* A target that becomes held after startup must not be sent over. */
    assert(parse(profile) && !step(0) && !step(sel | hot));
    assert(!step(hot) && !step(sel) && step(sel | other) == start);
    puts("Isolated inputs, outputs, recovery, conflicts and lingering echoes passed");
}

int main(void)
{
    check_profiles();
    check_isolation();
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
        "UP=UP", "UP+=NOTE", "+UP=NOTE", "HOME+PS=SCREEN", "R+R=NOTE",
        "UP+LEFT+L+R=NOTE", "L+R=R", "HOLD+L=HOME", "L+R=HOLD", "A+B=NOTE",
        "HOME+UP=HOME", "L+R=CROSS", "L+R=SCREEN+NOTE", "L+R=NOPE", "L++R=NOTE",
        "L+R=START\nR+L=NOTE", "L+R+UP=NOTE\nL+R=HOME", "L+R=NOTE\nUP+L+R=HOME",
        "L+R=NOTE\nlogging=1\nbad", "logging=3", "logging=1\nlogging=0",
        "logging=", "logging=02", "logging=20", "logging=2\nlogging=2",
        "model=1000\nmodel=1000", "model=1100", "model=", "logging=1\rL+R=HOME",
        "L+R=HOME\nSCREEN+UP=NOTE\npartial", "L+R==HOME", "logging=-1"
    };
    for (size_t i = 0; i < sizeof(bad)/sizeof(*bad); ++i) rejected(bad[i]);
    char nul[] = "L+R=HOME\0+";
    assert(!remap_parse(&cfg, nul, sizeof(nul)-1, REMAP_VSH));
    memset(text,' ',sizeof(text));
    assert(!remap_parse(&cfg, text, MAX_INI_BYTES+1, REMAP_VSH));
    assert(remap_parse(&cfg, text, MAX_INI_BYTES, REMAP_VSH));
    const char *keys[] = {"UP","DOWN","LEFT","RIGHT","CIRCLE","CROSS","SQUARE",
        "TRIANGLE","L","R","SCREEN","VOLUP","VOLDOWN","START","SELECT","NOTE"};
    char buf[1024] = "";
    for (int i = 0; i < MAX_BINDINGS; ++i) {
        char line[64];
        snprintf(line,sizeof(line),"%s+%s=home\n",keys[i],keys[(i+1)%16]);
        strcat(buf,line);
    }
    assert(parse(buf) && cfg.count == MAX_BINDINGS);
    char scoped[2048];
    int used = snprintf(scoped, sizeof(scoped), "[VSH]\n%s[GAME]\n%s[POPS]\n%s",buf,buf,buf);
    assert(used > 0 && (size_t)used + 20 < sizeof(scoped));
    for (RemapMode m = REMAP_VSH; m < REMAP_MODE_COUNT; ++m)
        assert(parse_mode(scoped,m) && cfg.count == MAX_BINDINGS);
    strcat(scoped, "L+UP=HOME\n");
    rejected(scoped); /* over capacity in POPS, even when loading VSH */
    scoped[used] = 0;
    strcat(scoped, "[ALL]\nL+UP=HOME\n");
    rejected(scoped);
    strcat(buf,"L+UP=HOME\n");
    rejected(buf);
    unsigned int random = 17;
    for (int i = 0; i < 5000; ++i) {
        unsigned length = i % 256;
        for (unsigned j = 0; j < length; ++j) {
            random = 1664525u*random+1013904223u;
            text[j] = (char)(random >> 24);
        }
        if (!remap_parse(&cfg, text, length, (RemapMode)(i % REMAP_MODE_COUNT)))
            assert(!cfg.count && !cfg.logging);
        assert(cfg.count <= MAX_BINDINGS);
    }
    puts("Host tests passed: held modifiers, legacy chords, echo, HOLD, read failure, aliases, conflicts, bounds, 5000 malformed-input probes");
}
