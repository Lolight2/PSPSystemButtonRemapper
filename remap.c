#include "remap.h"
#include <string.h>

static const struct { const char *name; unsigned int bit; } buttons[] = {
    {"HOME", PSP_CTRL_HOME}, {"NOTE", PSP_CTRL_NOTE}, {"SCREEN", PSP_CTRL_SCREEN},
    {"VOLUP", PSP_CTRL_VOLUP}, {"VOLDOWN", PSP_CTRL_VOLDOWN},
    {"START", PSP_CTRL_START}, {"SELECT", PSP_CTRL_SELECT},
    {"UP", PSP_CTRL_UP}, {"DOWN", PSP_CTRL_DOWN}, {"LEFT", PSP_CTRL_LEFT},
    {"RIGHT", PSP_CTRL_RIGHT}, {"CROSS", PSP_CTRL_CROSS}, {"CIRCLE", PSP_CTRL_CIRCLE},
    {"SQUARE", PSP_CTRL_SQUARE}, {"TRIANGLE", PSP_CTRL_TRIANGLE},
    {"L", PSP_CTRL_LTRIGGER}, {"R", PSP_CTRL_RTRIGGER},
    {"PS", PSP_CTRL_HOME}, {"LTRIGGER", PSP_CTRL_LTRIGGER}, {"RTRIGGER", PSP_CTRL_RTRIGGER}
};

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
static const char *const families[] = {"ALL", "1000", "2000", "3000", "GO", "STREET"};

int remap_family(int model)
{
    switch (model) {
    case 0: return 1;
    case 1: return 2;
    case 2: case 3: case 6: case 8: return 3;
    case 4: return 4;
    case 10: return 5;
    default: return -1;
    }
}

const char *remap_name(unsigned int bit)
{
    for (unsigned int i = 0; i < COUNT(buttons); ++i)
        if (buttons[i].bit == bit) return buttons[i].name;
    return "?";
}

static char *trim(char *s)
{
    while (*s == ' ' || *s == '\t') ++s;
    char *end = s;
    while (*end) ++end;
    while (end > s && (end[-1] == ' ' || end[-1] == '\t')) --end;
    *end = 0;
    return s;
}

static unsigned int button(char *text)
{
    const char *name = trim(text);
    for (unsigned int i = 0; i < COUNT(buttons); ++i)
        if (!strcmp(name, buttons[i].name)) return buttons[i].bit;
    return 0;
}

/* Only the mode being loaded is kept. Validate the same limits and conflicts
   for every mode, even when an [ALL] line follows mode-specific sections. */
#define ALL_MODES ((1u << REMAP_MODE_COUNT) - 1u)

static unsigned int section_modes(char *line)
{
    char *end = strchr(line, ']');
    if (!end || end[1]) return 0;
    *end = 0;
    char *name = trim(line + 1);
    if (!strcmp(name, "ALL")) return ALL_MODES;
    if (!strcmp(name, "VSH") || !strcmp(name, "XMB")) return 1u << REMAP_VSH;
    if (!strcmp(name, "GAME")) return 1u << REMAP_GAME;
    if (!strcmp(name, "POPS")) return 1u << REMAP_POPS;
    return 0;
}

static int parse_binding(Binding *binding, char *left, char *right)
{
    unsigned int output = button(right), mask = 0, count = 0;
    if (!(output & SYSTEM_OUTPUTS)) return 0;
    for (;;) {
        char *plus = strchr(left, '+');
        if (plus) *plus = 0;
        unsigned int bit = button(left);
        if (!bit || (bit & (mask | output)) || ++count > 3) return 0;
        mask |= bit;
        if (!plus) break;
        left = plus + 1;
    }
    *binding = (Binding){mask, output};
    return 1;
}

static int add_binding(RemapConfig *config, Binding binding)
{
    if (config->count >= MAX_BINDINGS) return 0;
    for (unsigned int i = 0; i < config->count; ++i) {
        /* A shorter shortcut would fire before a longer one could be completed. */
        unsigned int old = config->bindings[i].keys, mask = binding.keys;
        if ((old & mask) == old || (old & mask) == mask) return 0;
    }
    config->bindings[config->count++] = binding;
    return 1;
}

int remap_parse(RemapConfig *config, char *data, unsigned int length, RemapMode mode)
{
    RemapConfig profiles[REMAP_MODE_COUNT] = {0};
    unsigned int modes = ALL_MODES;
    int seen_logging = 0, seen_model = 0;
    memset(config, 0, sizeof(*config));
    if (!data || length > MAX_INI_BYTES || (unsigned int)mode >= REMAP_MODE_COUNT) return 0;
    RemapConfig *selected = &profiles[mode];
    selected->logging = LOG_FAILURES;
    data[length] = 0;
    for (unsigned int i = 0; i < length; ++i) {
        if (!data[i]) return 0;
        if (data[i] == '\r') {
            if (data[i + 1] != '\n') return 0;
            data[i] = ' ';
        }
    }
    if (length >= 3 && (unsigned char)data[0] == 0xef &&
        (unsigned char)data[1] == 0xbb && (unsigned char)data[2] == 0xbf)
        data += 3;

    while (*data) {
        char *line = data;
        while (*data && *data != '\n') ++data;
        if (*data) *data++ = 0;
        for (char *p = line; *p; ++p) {
            if (*p == '#' || *p == ';') { *p = 0; break; }
            if (*p >= 'a' && *p <= 'z') *p -= 'a' - 'A';
        }
        line = trim(line);
        if (!*line) continue;
        if (*line == '[') {
            modes = section_modes(line);
            if (!modes) return 0;
            continue;
        }
        char *rhs = strchr(line, '=');
        if (!rhs) return 0;
        *rhs++ = 0;
        line = trim(line);
        rhs = trim(rhs);
        if (!strcmp(line, "LOGGING")) {
            if (seen_logging++ || *rhs < '0' || *rhs > '2' || rhs[1]) return 0;
            selected->logging = *rhs - '0';
        } else if (!strcmp(line, "MODEL")) {
            if (seen_model++) return 0;
            unsigned int i = 0;
            while (i < COUNT(families) && strcmp(rhs, families[i])) ++i;
            if (i == COUNT(families)) return 0;
            selected->model = (int)i;
        } else {
            Binding binding;
            if (!parse_binding(&binding, line, rhs)) return 0;
            for (unsigned int i = 0; i < REMAP_MODE_COUNT; ++i)
                if ((modes & (1u << i)) && !add_binding(&profiles[i], binding)) return 0;
        }
    }
    *config = *selected;
    return 1;
}

unsigned int remap_step(const RemapConfig *config, RemapState *state,
                        int valid, unsigned int held)
{
    state->waiting = 0;
    if (!valid || (held & PSP_CTRL_HOLD)) {
        state->armed = state->latched = 0;
        return 0;
    }
    /* The driver has one pulse slot. Once it is free, mask any lingering
       echoes individually so a held output cannot block other shortcuts. */
    int busy = state->cooldown != 0;
    if (busy) --state->cooldown;
    else state->echo &= held;
    unsigned int physical = held & ~state->echo;
    unsigned int matches = 0, keys = 0, overlaps = 0;
    for (unsigned int i = 0; i < config->count; ++i) {
        const Binding *b = &config->bindings[i];
        unsigned int flag = 1u << i;
        if (!(state->armed & flag)) {
            unsigned int down = held & (b->keys | b->output);
            if (!busy && !down) state->armed |= flag;
            state->waiting |= down;
            continue;
        }
        if ((physical & b->keys) != b->keys) continue;
        if ((held & b->output) && !((state->echo & b->output) &&
                                    (busy || (state->latched & flag)))) {
            state->armed &= ~flag;
            state->waiting |= b->output;
            continue;
        }
        matches |= flag;
        overlaps |= keys & b->keys;
        keys |= b->keys;
    }
    /* Observe breaks even during a pulse. A modifier may stay down between
       taps. Cancel both sides of any overlap, independent of INI order. */
    state->latched &= matches;
    if (!matches) return 0;
    unsigned int outputs = 0;
    for (unsigned int i = 0; i < config->count; ++i) {
        unsigned int flag = 1u << i;
        if (!(matches & flag)) continue;
        const Binding *b = &config->bindings[i];
        if (overlaps & b->keys) {
            state->armed &= ~flag;
            state->latched &= ~flag;
        } else if (!busy && !(state->latched & flag)) {
            outputs |= b->output;
            state->latched |= flag;
        }
    }
    if (outputs) {
        state->cooldown = 8;
        state->echo |= outputs;
    }
    return outputs;
}
