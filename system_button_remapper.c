#include <pspctrl.h>
#include <pspinit.h>
#include <pspiofilemgr.h>
#include <pspkernel.h>
#include <systemctrl.h>
#include <string.h>
#include "remap.h"

#define PLUGIN_NAME "SystemButtonRemapper"
_Static_assert(sizeof(PLUGIN_NAME) <= sizeof(((SceModuleInfo *)0)->modname), "module name");
PSP_MODULE_INFO(PLUGIN_NAME, PSP_MODULE_KERNEL | PSP_MODULE_SINGLE_LOAD |
                PSP_MODULE_SINGLE_START, 2, 0);

#define CONFIG_FILE PLUGIN_NAME ".ini"
#define LOG_FILE PLUGIN_NAME ".log"
#define DEFAULT_DIR "/seplugins/"
#define VERSION "2.0.0-rc5"
enum {
    PULSE_FRAMES = 3,
    EMULATION_SLOT = 3,
    POLL_US = 8000,
    LOG_LIMIT = 8192,
    HOLD_REPORT_POLLS = 3000000 / POLL_US,
    FAILURE_LOG_LIMIT = 4
};

typedef struct {
    SceCtrlData pad;
    s32 pressure_and_motion[8];
} ExtendedPad;
_Static_assert(sizeof(ExtendedPad) == 48, "sceCtrlPeekBufferPositive2 sample size");
_Static_assert(sizeof(LOG_FILE) <= sizeof(CONFIG_FILE), "filename room");

typedef int (*PeekPad)(u32 port, ExtendedPad *sample, u8 count);
typedef int (*EmulateButtons)(u8 slot, u32 user, u32 kernel, u32 frames);
static SceUID worker = -1;
static volatile int stopping;
static int model;
static RemapMode mode;
static unsigned int directory_length;
static char path[256];

/* Build the volume name at runtime since some loaders rewrite ms0 strings. */
static void set_volume(int internal)
{
    path[0] = internal ? 'e' : 'm';
    path[1] = internal ? 'f' : 's';
    path[2] = '0';
    path[3] = ':';
}

/* The loader owns the arguments. Copy only the directory while they are valid. */
static int remember_directory(SceSize size, const char *arg)
{
    int internal = model == PSP_GO;
    set_volume(internal);
    if (!arg || !size || !*arg) {
        strcpy(path + 4, DEFAULT_DIR);
        directory_length = 4 + sizeof(DEFAULT_DIR) - 1;
        return 1;
    }
    if (size < 6 || arg[2] != '0' || arg[3] != ':' || arg[4] != '/') return 0;
    if ((arg[0] == 'e' || arg[0] == 'E') && (arg[1] == 'f' || arg[1] == 'F')) {
        if (!internal) return 0;
    } else if (!((arg[0] == 'm' || arg[0] == 'M') && (arg[1] == 's' || arg[1] == 'S'))) {
        return 0;
    }
    unsigned int n, start = 5;
    for (n = 5; n < size && n < sizeof(path) && arg[n]; ++n) {
        if (arg[n] == ':' || arg[n] == '\\') return 0;
        if (arg[n] != '/') continue;
        if (n == start || (arg[start] == '.' && (n == start + 1 ||
            (n == start + 2 && arg[start + 1] == '.')))) return 0;
        start = n + 1;
    }
    if (n >= sizeof(path) || start >= n || start + sizeof(CONFIG_FILE) > sizeof(path))
        return 0;
    for (unsigned int i = 4; i < start; ++i) path[i] = arg[i];
    directory_length = start;
    path[start] = 0;
    return 1;
}

static int read_config(RemapConfig *config)
{
    char data[MAX_INI_BYTES + 1];
    SceIoStat info;
    strcpy(path + directory_length, CONFIG_FILE);
    int rc = sceIoGetstat(path, &info);
    /* A broken or deliberately blank internal INI must never enable card bindings. */
    if (model == PSP_GO && (unsigned int)rc == 0x80010002U) {
        set_volume(0);
        rc = sceIoGetstat(path, &info);
    }
    if (rc < 0 || (info.st_attr & FIO_SO_IFDIR) ||
        info.st_size <= 0 || info.st_size > MAX_INI_BYTES) return 0;
    SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0);
    if (fd < 0) return 0;
    unsigned int length = 0;
    do {
        rc = sceIoRead(fd, data + length, sizeof(data) - length);
        if (rc <= 0) break;
        length += rc;
    } while (length < sizeof(data));
    if (sceIoClose(fd) < 0 || rc != 0 || length != info.st_size) return 0;
    if (!remap_parse(config, data, length, mode)) return 0;
    strcpy(path + directory_length, LOG_FILE);
    return config->count && (!config->model || config->model == remap_family(model));
}

/* Never record raw samples. Stop writing on the first storage error. */
static int append_event(const char *event, const char *detail)
{
    char line[80];
    unsigned int n = 0;
    SceIoStat info;
    while (*event && n < sizeof(line) - 3) line[n++] = *event++;
    line[n++] = ' ';
    while (*detail && n < sizeof(line) - 2) line[n++] = *detail++;
    line[n++] = '\r';
    line[n++] = '\n';
    int rc = sceIoGetstat(path, &info);
    if (rc < 0 && (unsigned int)rc != 0x80010002U) return 0;
    if (rc >= 0 && ((info.st_attr & FIO_SO_IFDIR) || info.st_size < 0 ||
                    info.st_size > LOG_LIMIT - n)) return 0;
    SceUID fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0666);
    if (fd < 0) return 0;
    rc = sceIoWrite(fd, line, n);
    return sceIoClose(fd) >= 0 && rc == (int)n;
}

typedef struct {
    int mode, read_error;
    unsigned int lines, reported, failed, previous;
    unsigned short ticks[32];
} Diagnostics;

static void report(Diagnostics *log, const char *event, const char *detail)
{
    if (!log->mode) return;
    if (!append_event(event, detail) ||
        (log->mode == LOG_FAILURES && ++log->lines >= FAILURE_LOG_LIMIT))
        log->mode = LOG_OFF;
}

static void check_input(Diagnostics *log, int valid, unsigned int waiting)
{
    if (!valid && !log->read_error) {
        log->read_error = 1;
        report(log, "controller read", "failed");
    }
    /* A button must continuously prevent arming for about three seconds.
       An ordinary held modifier on a working shortcut is never reported. */
    waiting &= ~log->reported;
    unsigned int changed = waiting | log->previous;
    log->previous = waiting;
    for (unsigned int i = 0; changed && log->mode; ++i, changed >>= 1) {
        if (!(changed & 1u)) continue;
        unsigned int bit = 1u << i;
        if (!(waiting & bit)) log->ticks[i] = 0;
        else if (++log->ticks[i] == HOLD_REPORT_POLLS) {
            log->reported |= bit;
            report(log, "still held", remap_name(bit));
        }
    }
}

static int poll_buttons(SceSize args, void *argp)
{
    (void)args;
    (void)argp;
    RemapConfig config;
    RemapState state = {0};
    /* Give XMB, GAME and POPS time to bring up storage. No loader-thread I/O. */
    for (int i = 0; i < 40 && !stopping; ++i) sceKernelDelayThread(50000);
    if (stopping || !read_config(&config) || stopping) return 0;

    /* Avoid the normal controller read used by CFW hotkeys. */
    PeekPad peek = (void *)sctrlHENFindFunction("sceController_Service", "sceCtrl_driver", 0xD4692E77);
    EmulateButtons pulse = (void *)sctrlHENFindFunction("sceController_Service", "sceCtrl_driver", 0x5130DAE3);
    Diagnostics log = {.mode = config.logging};
    if (!peek || !pulse || (void *)peek == (void *)pulse) {
        report(&log, "disabled", "controller unavailable");
        return 0;
    }
    if (log.mode == LOG_VERBOSE) report(&log, PLUGIN_NAME " " VERSION,
        mode == REMAP_VSH ? "XMB" : mode == REMAP_POPS ? "POPS" : "GAME");
    while (!stopping) {
        ExtendedPad sample;
        int valid = peek(0, &sample, 1) == 1;
        unsigned int output = remap_step(&config, &state, valid, valid ? sample.pad.Buttons : 0);
        if (output && !stopping) {
            /* The driver updates three fields independently. Only regular buttons
               belong in the user mask. System callbacks use the kernel mask. */
            unsigned int intr = sceKernelCpuSuspendIntr();
            int rc = pulse(EMULATION_SLOT, output & USER_OUTPUTS, output, PULSE_FRAMES);
            sceKernelCpuResumeIntr(intr);
            if (rc < 0) output &= ~log.failed;
            else if (log.mode != LOG_VERBOSE) output = 0;
            while (log.mode && output) {
                unsigned int bit = output & (0u - output);
                if (rc < 0) log.failed |= bit;
                report(&log, rc < 0 ? "failed" : "sent", remap_name(bit));
                output &= ~bit;
            }
        }
        if (log.mode && !stopping) check_input(&log, valid, state.waiting);
        sceKernelDelayThread(POLL_US);
    }
    return 0; /* The controller expires the pulse even after module exit. */
}

int module_start(SceSize args, void *argp)
{
    if (worker >= 0) return 1;
    model = sceKernelGetModel();
    unsigned int fw = sceKernelDevkitVersion();
    switch (sceKernelInitKeyConfig()) {
    case PSP_INIT_KEYCONFIG_VSH:  mode = REMAP_VSH;  break;
    case PSP_INIT_KEYCONFIG_GAME: mode = REMAP_GAME; break;
    case PSP_INIT_KEYCONFIG_POPS: mode = REMAP_POPS; break;
    default: return 1;
    }
    if (remap_family(model) < 0 || (fw != 0x06060010 && fw != 0x06060110) ||
        !remember_directory(args, argp)) return 1;

    stopping = 0;
    worker = sceKernelCreateThread(PLUGIN_NAME "Poll", poll_buttons, 0x28, 0x2400, 0, NULL);
    if (worker < 0) return 1;
    if (sceKernelStartThread(worker, 0, NULL) < 0) {
        sceKernelDeleteThread(worker);
        worker = -1;
        return 1;
    }
    return 0;
}

int module_stop(SceSize args, void *argp)
{
    (void)args;
    (void)argp;
    if (worker < 0) return 0;
    stopping = 1;
    int result = sceKernelWaitThreadEnd(worker, NULL);
    if (result < 0) return result;
    result = sceKernelDeleteThread(worker);
    if (result == 0) worker = -1;
    return result;
}
