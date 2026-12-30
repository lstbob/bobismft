#include "tui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <poll.h>
#include <termios.h>
#include <sys/ioctl.h>

static struct termios orig_termios;
static bool raw_mode_active = false;

static void raw_mode_cleanup(int sig) {
    raw_mode_disable();
    _exit(128 + sig);
}

static void install_handler(int sig) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = raw_mode_cleanup;
    sigemptyset(&sa.sa_mask);
    sigaction(sig, &sa, NULL);
}

bool raw_mode_enable(void) {
    if (raw_mode_active) return true;
    if (!isatty(STDIN_FILENO)) return false;
    if (tcgetattr(STDIN_FILENO, &orig_termios) == -1) return false;
    struct termios raw = orig_termios;
    raw.c_lflag &= ~(ICANON | ECHO);
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
    raw_mode_active = true;

    install_handler(SIGINT);
    install_handler(SIGTERM);
    install_handler(SIGQUIT);
    install_handler(SIGHUP);
    return true;
}

void raw_mode_disable(void) {
    if (!raw_mode_active) return;
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_termios);
    raw_mode_active = false;
}

TermSize get_term_size(void) {
    TermSize ts = {24, 80};
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) != -1 && ws.ws_row > 0 && ws.ws_col > 0) {
        ts.rows = ws.ws_row;
        ts.cols = ws.ws_col;
    }
    return ts;
}

static bool read_byte_timeout(char *c) {
    struct pollfd pfd = {STDIN_FILENO, POLLIN, 0};
    if (poll(&pfd, 1, 50) <= 0) return false;
    return read(STDIN_FILENO, c, 1) == 1;
}

int read_key(void) {
    char c;
    if (read(STDIN_FILENO, &c, 1) != 1) return KEY_NONE;

    if (c == '\033') {
        char seq[2];
        if (!read_byte_timeout(&seq[0])) return KEY_ESC;
        if (!read_byte_timeout(&seq[1])) return KEY_ESC;

        if (seq[0] == '[') {
            switch (seq[1]) {
                case 'A': return KEY_UP;
                case 'B': return KEY_DOWN;
                case 'C': return KEY_RIGHT;
                case 'D': return KEY_LEFT;
            }
        }
        return KEY_ESC;
    }

    return (unsigned char)c;
}
