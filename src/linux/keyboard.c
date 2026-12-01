// Terminal (stdin) keyboard listener: puts the terminal into non-canonical mode, reads char by
// char and feeds the core. View-independent; linked by every build.
// Uses only libc plus loop.h, so it adds no dependency of its own to whichever backend is in use.
#include "../keyboard.h"
#include "../rest.h"
#include "loop.h"
#include <termios.h>
#include <unistd.h>
#include <signal.h>
#include <stdlib.h>

// Original terminal settings, used to restore on exit
static struct termios g_orig_termios;
static volatile sig_atomic_t g_termios_saved = 0;

// Restore terminal settings on exit. Async-signal-safe (tcsetattr is), so the signal handler
// below can call it too.
static void restore_terminal(void) {
    if (g_termios_saved) {
        tcsetattr(STDIN_FILENO, TCSANOW, &g_orig_termios);
        g_termios_saved = 0;
    }
}

// Ctrl-C / kill / terminal hangup end the process without running atexit, which would leave the
// shell with echo off. Restore first, then die of the same signal so the exit status stays honest.
static void on_fatal_signal(int sig) {
    restore_terminal();
    signal(sig, SIG_DFL);
    raise(sig);
}

static void install_signal_handlers(void) {
    static const int sigs[] = { SIGINT, SIGTERM, SIGHUP, SIGQUIT };
    struct sigaction sa;
    size_t i;

    sa.sa_handler = on_fatal_signal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    for (i = 0; i < sizeof(sigs) / sizeof(sigs[0]); i++) sigaction(sigs[i], &sa, NULL);
}

// Put the terminal into non-canonical mode: no Enter needed, no echo, read keys instantly
static void setup_terminal(void) {
    struct termios raw;
    if (tcgetattr(STDIN_FILENO, &g_orig_termios) != 0) return;
    g_termios_saved = 1;
    atexit(restore_terminal);
    install_signal_handlers();

    raw = g_orig_termios;
    raw.c_lflag &= ~(ICANON | ECHO); // Disable line buffering and echo, keep ISIG (Ctrl-C still works)
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);
}

// stdin has input: feed the character into the core. Returning 0 drops the watch.
static int on_stdin(void *user) {
    RestCore *core = (RestCore *)user;
    char c;
    ssize_t n = read(STDIN_FILENO, &c, 1);

    if (n <= 0) return 0; // EOF or error
    rest_core_send_key(core, c);
    return 1;
}

void keyboard_start(RestCore *core) {
    if (isatty(STDIN_FILENO)) {
        // Started in the background (`rest &`): touching the terminal would stop the whole
        // process -- tcsetattr raises SIGTTOU, read raises SIGTTIN. Run without terminal keys
        // instead; the window (gui/gtk/sdl3) still takes them.
        if (tcgetpgrp(STDIN_FILENO) != getpgrp()) return;
        setup_terminal();
    }
    // Not a terminal (a pipe, a file): no mode to set, just read what arrives
    loop_watch_fd(STDIN_FILENO, on_stdin, core);
}
