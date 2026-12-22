#ifndef SYSTEM_BUTTON_REMAPPER_H
#define SYSTEM_BUTTON_REMAPPER_H

#include <pspctrl.h>

#define MAX_BINDINGS 16
#define MAX_INI_BYTES 4096
enum { LOG_OFF, LOG_VERBOSE, LOG_FAILURES };
typedef enum { REMAP_VSH, REMAP_GAME, REMAP_POPS, REMAP_MODE_COUNT } RemapMode;
#define USER_OUTPUTS (PSP_CTRL_SELECT | PSP_CTRL_START)
#define SYSTEM_OUTPUTS (PSP_CTRL_HOME | PSP_CTRL_NOTE | PSP_CTRL_SCREEN | \
                        PSP_CTRL_VOLUP | PSP_CTRL_VOLDOWN | USER_OUTPUTS)

typedef struct {
    unsigned int keys, output;
} Binding;

typedef struct {
    Binding bindings[MAX_BINDINGS];
    unsigned int count;
    int logging;
    int model; /* 0 for all, otherwise a family returned by remap_family */
} RemapConfig;

typedef struct {
    unsigned int armed, latched; /* One bit per shortcut. */
    unsigned int cooldown, echo, waiting; /* Echo and waiting use button bits. */
} RemapState;

int remap_family(int model);
const char *remap_name(unsigned int bit);
/* Validate all sections and return just the current mode's shortcuts.
   The caller provides length + 1 writable bytes. Invalid input clears config. */
int remap_parse(RemapConfig *config, char *data, unsigned int length, RemapMode mode);
unsigned int remap_step(const RemapConfig *config, RemapState *state,
                        int valid, unsigned int buttons);

#endif
