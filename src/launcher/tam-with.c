#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#ifndef TAM_WITH_VERSION
#define TAM_WITH_VERSION "0.1.0"
#endif

typedef struct {
    const char *id;
    const char *label;
    const char *binary;
    const char *details;
    pid_t pid;
} Toolkit;

static Toolkit g_toolkits[3] = {
    { "qt",  "Qt 6 (Widgets)",  "tam-with-qt",  "C++17 + Qt6Widgets + QPainter",  -1 },
    { "gtk", "GTK 4",           "tam-with-gtk", "C17 + GTK 4 + Cairo",            -1 },
    { "efl", "EFL (Elementary)","tam-with-efl", "C17 + Elementary + Cairo/Evas",  -1 },
};

static volatile sig_atomic_t g_stop_requested = 0;
static struct termios g_orig_termios;
static bool g_termios_active = false;
static bool g_verbose = false;
static char g_self_dir[PATH_MAX];

static void handle_signal(int sig) {
    (void)sig;
    g_stop_requested = 1;
}

static void restore_terminal(void) {
    if (g_termios_active) {
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &g_orig_termios);
        g_termios_active = false;
    }
}

static bool enable_raw_mode(void) {
    if (!isatty(STDIN_FILENO)) {
        return false;
    }
    if (tcgetattr(STDIN_FILENO, &g_orig_termios) != 0) {
        return false;
    }
    struct termios raw = g_orig_termios;
    raw.c_lflag &= (tcflag_t)~(ICANON | ECHO);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) != 0) {
        return false;
    }
    g_termios_active = true;
    return true;
}

static void resolve_self_dir(void) {
    ssize_t n = readlink("/proc/self/exe", g_self_dir, sizeof(g_self_dir) - 1);
    if (n <= 0) {
        g_self_dir[0] = '\0';
        return;
    }
    g_self_dir[n] = '\0';
    char *slash = strrchr(g_self_dir, '/');
    if (slash) {
        *slash = '\0';
    } else {
        g_self_dir[0] = '\0';
    }
}

static void build_binary_path(const char *binary, char *out, size_t out_sz) {
    if (g_self_dir[0] != '\0') {
        int n = snprintf(out, out_sz, "%s/%s", g_self_dir, binary);
        if (n > 0 && (size_t)n < out_sz && access(out, X_OK) == 0) {
            return;
        }
    }
    snprintf(out, out_sz, "%s", binary);
}

static bool spawn_toolkit(int idx, bool quiet_child) {
    if (idx < 0 || idx >= 3) {
        return false;
    }
    if (g_toolkits[idx].pid > 0) {
        return true;
    }

    char path[PATH_MAX];
    build_binary_path(g_toolkits[idx].binary, path, sizeof(path));

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return false;
    }
    if (pid == 0) {
        /* Child process: configure Wayland defaults cleanly */
        const char *wl = getenv("WAYLAND_DISPLAY");
        const char *x11 = getenv("DISPLAY");
        if (wl && wl[0] != '\0') {
            if (strcmp(g_toolkits[idx].id, "qt") == 0 && !getenv("QT_QPA_PLATFORM")) {
                setenv("QT_QPA_PLATFORM", "wayland", 0);
            } else if (strcmp(g_toolkits[idx].id, "gtk") == 0 && !getenv("GDK_BACKEND")) {
                setenv("GDK_BACKEND", "wayland", 0);
            } else if (strcmp(g_toolkits[idx].id, "efl") == 0 && (!x11 || x11[0] == '\0')) {
                if (!getenv("ELM_DISPLAY")) {
                    setenv("ELM_DISPLAY", "wl", 0);
                }
                if (!getenv("ELM_ENGINE")) {
                    setenv("ELM_ENGINE", "wayland_shm", 0);
                }
            }
        }

        if (quiet_child && !g_verbose) {
            int devnull = open("/dev/null", O_WRONLY);
            if (devnull >= 0) {
                dup2(devnull, STDOUT_FILENO);
                dup2(devnull, STDERR_FILENO);
                close(devnull);
            }
        }

        char *argv_child[] = { path, NULL };
        execvp(path, argv_child);
        fprintf(stderr, "tam-with: failed to execute %s: %s\n", path, strerror(errno));
        _exit(127);
    }

    g_toolkits[idx].pid = pid;
    return true;
}

static void stop_toolkit(int idx) {
    if (idx < 0 || idx >= 3 || g_toolkits[idx].pid <= 0) {
        return;
    }
    pid_t pid = g_toolkits[idx].pid;
    kill(pid, SIGTERM);

    for (int i = 0; i < 40; i++) {
        int status = 0;
        pid_t r = waitpid(pid, &status, WNOHANG);
        if (r == pid || (r < 0 && errno == ECHILD)) {
            g_toolkits[idx].pid = -1;
            return;
        }
        struct timespec ts = { 0, 20 * 1000 * 1000 }; /* 20ms */
        nanosleep(&ts, NULL);
    }

    kill(pid, SIGKILL);
    waitpid(pid, NULL, 0);
    g_toolkits[idx].pid = -1;
}

static void stop_all_toolkits(void) {
    for (int i = 0; i < 3; i++) {
        if (g_toolkits[i].pid > 0) {
            kill(g_toolkits[i].pid, SIGTERM);
        }
    }
    for (int i = 0; i < 3; i++) {
        stop_toolkit(i);
    }
}

static bool reap_children(void) {
    bool changed = false;
    int status = 0;
    pid_t pid;
    while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
        for (int i = 0; i < 3; i++) {
            if (g_toolkits[i].pid == pid) {
                g_toolkits[i].pid = -1;
                changed = true;
            }
        }
    }
    return changed;
}

static int running_count(void) {
    int count = 0;
    for (int i = 0; i < 3; i++) {
        if (g_toolkits[i].pid > 0) {
            count++;
        }
    }
    return count;
}

static void draw_tui(int active_idx, bool all_mode, const char *note) {
    printf("\033[2J\033[H");
    printf("\033[1;36mtam-with %s\033[0m  —  Desktop Toolkit Comparison (Qt 6 / GTK 4 / EFL)\n",
           TAM_WITH_VERSION);
    printf("==================================================================\n\n");

    printf("Mode: \033[1m%s\033[0m\n\n",
           all_mode ? "Side-by-Side (all three windows)"
                    : "Rotate (one window at a time — best for tam-pane tiling)");

    for (int i = 0; i < 3; i++) {
        bool is_running = g_toolkits[i].pid > 0;
        bool is_focus = (!all_mode && i == active_idx);
        const char *marker = is_focus ? "\033[1;32m>\033[0m" : " ";
        const char *state = is_running ? "\033[32mRUNNING\033[0m" : "\033[90mstopped\033[0m";
        printf(" %s [%d] %-18s  %-30s  [%s]\n",
               marker, i + 1, g_toolkits[i].label, g_toolkits[i].details, state);
    }

    printf("\nControls:\n");
    printf("  \033[1mn\033[0m / \033[1mSpace\033[0m / \033[1mEnter\033[0m   Next toolkit (Qt -> GTK -> EFL)\n");
    printf("  \033[1mp\033[0m                   Previous toolkit\n");
    printf("  \033[1m1\033[0m / \033[1m2\033[0m / \033[1m3\033[0m           Jump to Qt 6 / GTK 4 / EFL\n");
    printf("  \033[1ma\033[0m                   Show all three windows side-by-side\n");
    printf("  \033[1mr\033[0m                   Restart active window(s)\n");
    printf("  \033[1mq\033[0m / \033[1mCtrl-C\033[0m          Quit and close all showcase windows\n");

    if (note && note[0] != '\0') {
        printf("\nStatus: %s\n", note);
    }
    fflush(stdout);
}

static void print_usage(void) {
    printf("tam-with %s — compare Qt 6, GTK 4, and EFL desktop apps\n\n", TAM_WITH_VERSION);
    printf("Usage:\n");
    printf("  tam-with [options] [qt|gtk|efl]\n\n");
    printf("Options:\n");
    printf("  -r, --rotate     Interactive rotate mode, one window at a time (default)\n");
    printf("  -a, --all        Launch all three toolkit windows side-by-side\n");
    printf("  -v, --verbose    Keep child toolkit stdout/stderr visible\n");
    printf("  -V, --version    Print version and exit\n");
    printf("  -h, --help       Show this help and exit\n\n");
    printf("Examples:\n");
    printf("  tam-with             Start interactive rotation in tam-last\n");
    printf("  tam-with --all       Open Qt 6, GTK 4, and EFL windows at once\n");
    printf("  tam-with gtk         Open only the GTK 4 showcase\n");
}

static int run_single(int idx) {
    if (!spawn_toolkit(idx, false)) {
        return 1;
    }
    while (!g_stop_requested && g_toolkits[idx].pid > 0) {
        reap_children();
        if (g_toolkits[idx].pid > 0) {
            struct timespec ts = { 0, 50 * 1000 * 1000 };
            nanosleep(&ts, NULL);
        }
    }
    stop_all_toolkits();
    return 0;
}

static int run_interactive(bool start_all) {
    bool raw_ok = enable_raw_mode();
    int active_idx = 0;
    bool all_mode = start_all;
    char note[160] = "";

    if (all_mode) {
        for (int i = 0; i < 3; i++) {
            spawn_toolkit(i, raw_ok);
        }
        snprintf(note, sizeof(note), "Launched all three toolkits side-by-side.");
    } else {
        spawn_toolkit(active_idx, raw_ok);
        snprintf(note, sizeof(note), "Showing %s. Press 'n' to rotate.", g_toolkits[active_idx].label);
    }

    if (raw_ok) {
        draw_tui(active_idx, all_mode, note);
    } else {
        printf("tam-with: running in non-interactive mode (Ctrl-C to stop)\n");
        fflush(stdout);
    }

    while (!g_stop_requested) {
        bool state_changed = reap_children();

        if (!raw_ok) {
            if (running_count() == 0) {
                break;
            }
            struct timespec ts = { 0, 100 * 1000 * 1000 };
            nanosleep(&ts, NULL);
            continue;
        }

        if (state_changed) {
            if (all_mode && running_count() == 0) {
                snprintf(note, sizeof(note), "All windows closed. Press 1/2/3/a to reopen or q to quit.");
            } else if (!all_mode && g_toolkits[active_idx].pid < 0) {
                snprintf(note, sizeof(note), "%s window closed. Press n/p/1/2/3/r or q.",
                         g_toolkits[active_idx].label);
            }
            draw_tui(active_idx, all_mode, note);
        }

        struct pollfd pfd = { .fd = STDIN_FILENO, .events = POLLIN };
        int pr = poll(&pfd, 1, 150);
        if (pr <= 0 || !(pfd.revents & POLLIN)) {
            continue;
        }

        unsigned char ch = 0;
        if (read(STDIN_FILENO, &ch, 1) != 1) {
            continue;
        }

        if (ch == 'q' || ch == 'Q' || ch == 3) {
            break;
        } else if (ch == 'n' || ch == 'N' || ch == ' ' || ch == '\n' || ch == '\r') {
            stop_all_toolkits();
            all_mode = false;
            active_idx = (active_idx + 1) % 3;
            spawn_toolkit(active_idx, true);
            snprintf(note, sizeof(note), "Rotated to %s.", g_toolkits[active_idx].label);
            draw_tui(active_idx, all_mode, note);
        } else if (ch == 'p' || ch == 'P') {
            stop_all_toolkits();
            all_mode = false;
            active_idx = (active_idx + 2) % 3;
            spawn_toolkit(active_idx, true);
            snprintf(note, sizeof(note), "Rotated to %s.", g_toolkits[active_idx].label);
            draw_tui(active_idx, all_mode, note);
        } else if (ch == '1' || ch == '2' || ch == '3') {
            int target = (int)(ch - '1');
            stop_all_toolkits();
            all_mode = false;
            active_idx = target;
            spawn_toolkit(active_idx, true);
            snprintf(note, sizeof(note), "Switched to %s.", g_toolkits[active_idx].label);
            draw_tui(active_idx, all_mode, note);
        } else if (ch == 'a' || ch == 'A') {
            all_mode = true;
            for (int i = 0; i < 3; i++) {
                spawn_toolkit(i, true);
            }
            snprintf(note, sizeof(note), "All three toolkits running side-by-side.");
            draw_tui(active_idx, all_mode, note);
        } else if (ch == 'r' || ch == 'R') {
            stop_all_toolkits();
            if (all_mode) {
                for (int i = 0; i < 3; i++) {
                    spawn_toolkit(i, true);
                }
                snprintf(note, sizeof(note), "Restarted all three toolkits.");
            } else {
                spawn_toolkit(active_idx, true);
                snprintf(note, sizeof(note), "Restarted %s.", g_toolkits[active_idx].label);
            }
            draw_tui(active_idx, all_mode, note);
        }
    }

    stop_all_toolkits();
    if (raw_ok) {
        restore_terminal();
        printf("\nExited tam-with cleanly.\n");
    }
    return 0;
}

int main(int argc, char **argv) {
    resolve_self_dir();

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_signal;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    atexit(restore_terminal);

    bool mode_all = false;
    int single_idx = -1;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            print_usage();
            return 0;
        } else if (strcmp(argv[i], "-V") == 0 || strcmp(argv[i], "--version") == 0) {
            printf("tam-with %s\n", TAM_WITH_VERSION);
            return 0;
        } else if (strcmp(argv[i], "-r") == 0 || strcmp(argv[i], "--rotate") == 0) {
            mode_all = false;
        } else if (strcmp(argv[i], "-a") == 0 || strcmp(argv[i], "--all") == 0) {
            mode_all = true;
        } else if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--verbose") == 0) {
            g_verbose = true;
        } else if (strcmp(argv[i], "qt") == 0) {
            single_idx = 0;
        } else if (strcmp(argv[i], "gtk") == 0) {
            single_idx = 1;
        } else if (strcmp(argv[i], "efl") == 0) {
            single_idx = 2;
        } else {
            fprintf(stderr, "tam-with: unknown argument '%s' (try --help)\n", argv[i]);
            return 2;
        }
    }

    if (single_idx >= 0) {
        return run_single(single_idx);
    }
    return run_interactive(mode_all);
}
