#include "platform/terminal.h"

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#define ENTER_SCREEN "\033[?1049h\033[?25l\033[?7l\033[0m\033[2J"
#define ENTER_EXTENDED "\033[?1004h\033[>11u\033[?u\033[2J"
#define LEAVE_KEY_PROTOCOL "\033[<u"
#define LEAVE_EXTENDED "\033[?2026l\033[?1004l"
#define LEAVE_SCREEN "\033[0m\033[2J\033[H\033[?7h\033[?25h\033[?1049l"

static struct {
    struct termios original;
    struct termios raw;
    bool extended;
    bool exit_hook_installed;
    volatile sig_atomic_t active;
    volatile sig_atomic_t key_protocol;
} terminal;

static volatile sig_atomic_t quit_requested;
static volatile sig_atomic_t suspend_requested;
static volatile sig_atomic_t resize_requested;
static volatile sig_atomic_t continue_requested;

/** Writes a control sequence with async-signal-safe calls only, ignoring a dead terminal. */
static void write_sequence(const char *sequence, size_t length)
{
    while (length > 0) {
        ssize_t written = write(STDOUT_FILENO, sequence, length);
        if (written > 0) {
            sequence += written;
            length -= (size_t)written;
        } else if (written == 0 || errno != EINTR) {
            return;
        }
    }
}

/** Applies `settings` without waiting for output to drain, retrying when interrupted. */
static bool apply_settings(const struct termios *settings)
{
    int result;
    do {
        result = tcsetattr(STDIN_FILENO, TCSANOW, settings);
    } while (result != 0 && errno == EINTR);
    return result == 0;
}

/**
 * Restores screen and line discipline. Async-signal-safe. Unsent frame data is
 * discarded first so that a stalled terminal cannot block the way out.
 */
static void restore(void)
{
    if (!terminal.active)
        return;
    terminal.active = 0;
    tcflush(STDOUT_FILENO, TCOFLUSH);
    if (terminal.key_protocol)
        write_sequence(LEAVE_KEY_PROTOCOL, sizeof LEAVE_KEY_PROTOCOL - 1);
    terminal.key_protocol = 0;
    if (terminal.extended)
        write_sequence(LEAVE_EXTENDED, sizeof LEAVE_EXTENDED - 1);
    write_sequence(LEAVE_SCREEN, sizeof LEAVE_SCREEN - 1);
    tcflush(STDIN_FILENO, TCIFLUSH);
    apply_settings(&terminal.original);
}

/** Records the asynchronous request carried by `signal_number`. */
static void on_request(int signal_number)
{
    switch (signal_number) {
    case SIGTSTP: suspend_requested = 1; break;
    case SIGWINCH: resize_requested = 1; break;
    case SIGCONT: continue_requested = 1; break;
    default: quit_requested = 1; break;
    }
}

/** Restores the terminal before letting a fatal signal take its default action. */
static void on_fatal(int signal_number)
{
    restore();
    raise(signal_number);
}

/** Installs `handler` for `signal_number` with the given sigaction `flags`. */
static void install_handler(int signal_number, void (*handler)(int), int flags)
{
    struct sigaction action;
    memset(&action, 0, sizeof action);
    action.sa_handler = handler;
    action.sa_flags = flags;
    sigemptyset(&action.sa_mask);
    sigaction(signal_number, &action, NULL);
}

/** Installs all process signal handlers. */
static void install_handlers(void)
{
    static const int requests[] = {SIGINT, SIGTERM, SIGHUP, SIGQUIT, SIGTSTP, SIGWINCH, SIGCONT};
    static const int fatal[] = {SIGSEGV, SIGABRT, SIGBUS, SIGFPE, SIGILL};
    for (size_t i = 0; i < sizeof requests / sizeof *requests; i++)
        install_handler(requests[i], on_request, 0);
    for (size_t i = 0; i < sizeof fatal / sizeof *fatal; i++)
        install_handler(fatal[i], on_fatal, (int)SA_RESETHAND);
    install_handler(SIGPIPE, SIG_IGN, 0);
}

/** Switches the line discipline to raw mode and prepares the screen. */
static bool acquire(void)
{
    if (!apply_settings(&terminal.raw))
        return false;
    terminal.active = 1;
    write_sequence(ENTER_SCREEN, sizeof ENTER_SCREEN - 1);
    if (terminal.extended)
        write_sequence(ENTER_EXTENDED, sizeof ENTER_EXTENDED - 1);
    return true;
}

bool terminal_open(bool extended_protocols)
{
    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
        errno = ENOTTY;
        return false;
    }
    if (tcgetattr(STDIN_FILENO, &terminal.original) != 0)
        return false;

    terminal.raw = terminal.original;
    terminal.raw.c_iflag &= ~(tcflag_t)(BRKINT | ICRNL | INLCR | IGNCR | INPCK | ISTRIP | IXON);
    terminal.raw.c_oflag &= ~(tcflag_t)OPOST;
    terminal.raw.c_lflag &= ~(tcflag_t)(ECHO | ICANON | IEXTEN | ISIG);
    terminal.raw.c_cc[VMIN] = 1;
    terminal.raw.c_cc[VTIME] = 0;
    terminal.extended = extended_protocols;

    if (!terminal.exit_hook_installed) {
        if (atexit(terminal_close) != 0)
            return false;
        terminal.exit_hook_installed = true;
    }
    install_handlers();
    return acquire();
}

void terminal_close(void)
{
    restore();
}

void terminal_confirm_key_protocol(void)
{
    terminal.key_protocol = 1;
}

bool terminal_suspend(void)
{
    restore();
    install_handler(SIGTSTP, SIG_DFL, 0);
    kill(0, SIGTSTP);
    install_handler(SIGTSTP, on_request, 0);
    suspend_requested = 0;
    continue_requested = 0;
    return acquire();
}

bool terminal_reacquire(void)
{
    return acquire();
}

TerminalSignals terminal_take_signals(void)
{
    TerminalSignals signals = {
        .quit = quit_requested,
        .suspend = suspend_requested,
        .resized = resize_requested,
        .continued = continue_requested,
    };
    if (signals.suspend)
        suspend_requested = 0;
    if (signals.resized)
        resize_requested = 0;
    if (signals.continued)
        continue_requested = 0;
    return signals;
}

/** Parses environment variable `name` as a positive dimension, or returns `fallback`. */
static int env_dimension(const char *name, int fallback)
{
    const char *value = getenv(name);
    long parsed = value ? strtol(value, NULL, 10) : 0;
    return parsed > 0 && parsed < 10000 ? (int)parsed : fallback;
}

TerminalSize terminal_size(void)
{
    struct winsize window;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &window) == 0 && window.ws_col > 0 && window.ws_row > 0)
        return (TerminalSize){window.ws_col, window.ws_row};
    return (TerminalSize){env_dimension("COLUMNS", 80), env_dimension("LINES", 24)};
}

int terminal_read(unsigned char *buffer, size_t capacity, double timeout)
{
    struct pollfd descriptor = {.fd = STDIN_FILENO, .events = POLLIN};
    int milliseconds = timeout > 0 ? (int)(timeout * 1000.0 + 0.5) : 0;
    int ready = poll(&descriptor, 1, milliseconds);
    if (ready < 0)
        return errno == EINTR || errno == EAGAIN ? 0 : -1;
    if (ready == 0)
        return 0;
    if (!(descriptor.revents & POLLIN))
        return -1;

    ssize_t count = read(STDIN_FILENO, buffer, capacity);
    if (count > 0)
        return (int)count;
    return count < 0 && (errno == EINTR || errno == EAGAIN) ? 0 : -1;
}

bool terminal_write(const char *data, size_t length)
{
    while (length > 0) {
        if (quit_requested)
            return false;
        ssize_t written = write(STDOUT_FILENO, data, length);
        if (written > 0) {
            data += written;
            length -= (size_t)written;
        } else if (written < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            struct pollfd descriptor = {.fd = STDOUT_FILENO, .events = POLLOUT};
            if (poll(&descriptor, 1, 1000) < 0 && errno != EINTR)
                return false;
        } else if (written == 0 || errno != EINTR) {
            return false;
        }
    }
    return true;
}
