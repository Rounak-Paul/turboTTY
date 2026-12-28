#ifndef TURBOTTY_PLATFORM_TERMINAL_H
#define TURBOTTY_PLATFORM_TERMINAL_H

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    int cols;
    int rows;
} TerminalSize;

/** Asynchronous requests delivered to the process since the last poll. */
typedef struct {
    bool quit;
    bool suspend;
    bool resized;
    bool continued;
} TerminalSignals;

/**
 * Takes over the controlling terminal: raw input, alternate screen, hidden cursor.
 * `extended_protocols` enables focus and key-release reporting where supported.
 * The previous state is restored on terminal_close, on exit and on fatal signals.
 * Returns false with errno set when stdin/stdout cannot be used.
 */
bool terminal_open(bool extended_protocols);

/** Restores the terminal. Safe to call repeatedly. */
void terminal_close(void);

/** Records that the terminal confirmed key-release reporting so it gets undone on restore. */
void terminal_confirm_key_protocol(void);

/** Restores the terminal, stops the process group, and takes over again once resumed. */
bool terminal_suspend(void);

/** Re-applies raw mode and screen setup after an external stop. */
bool terminal_reacquire(void);

/** Returns and clears the pending signal requests. */
TerminalSignals terminal_take_signals(void);

/** Returns the current size, falling back to LINES/COLUMNS and then 80x24. */
TerminalSize terminal_size(void);

/**
 * Waits up to `timeout` seconds for input and reads at most `capacity` bytes.
 * Returns the byte count, 0 on timeout or interruption, -1 when the terminal is gone.
 */
int terminal_read(unsigned char *buffer, size_t capacity, double timeout);

/** Writes all `length` bytes of `data`. Returns false when the terminal is gone or quitting. */
bool terminal_write(const char *data, size_t length);

#endif
