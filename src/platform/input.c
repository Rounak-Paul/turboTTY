#include "platform/input.h"

#include <stdlib.h>
#include <string.h>

enum { ESCAPE_BYTE = 0x1b, MODIFIER_CONTROL = 4, KITTY_KEYPAD_ENTER = 57414, KITTY_REPORT_EVENTS = 2 };

/** Publishes a payload-free event of `type`. */
static void publish_signal(const InputDecoder *decoder, EventType type)
{
    event_bus_publish(decoder->bus, &(Event){.type = type});
}

/** Publishes `key` with `action` unless the key is unmapped. */
static void publish_key(const InputDecoder *decoder, Key key, KeyAction action)
{
    if (key != KEY_NONE)
        event_bus_publish(decoder->bus, &(Event){.type = EVENT_KEY, .data.key = {key, action}});
}

/** Maps a character `code` and `control` modifier to a game key. */
static Key key_from_code(long code, bool control)
{
    if (code >= 'A' && code <= 'Z')
        code += 'a' - 'A';
    if (control)
        return code == 'c' ? KEY_INTERRUPT : code == 'z' ? KEY_SUSPEND : KEY_NONE;

    switch (code) {
    case 'w': case 'k': return KEY_UP;
    case 's': case 'j': return KEY_DOWN;
    case 'a': case 'h': return KEY_LEFT;
    case 'd': case 'l': return KEY_RIGHT;
    case '\r': case '\n': case KITTY_KEYPAD_ENTER: return KEY_CONFIRM;
    case ' ': case 'n': return KEY_BOOST;
    case 'q': case 0x7f: case 0x08: case ESCAPE_BYTE: return KEY_BACK;
    case 'p': return KEY_PAUSE;
    case 0x03: return KEY_INTERRUPT;
    case 0x1a: return KEY_SUSPEND;
    default: return KEY_NONE;
    }
}

/** Maps the final byte of a cursor key sequence to a game key. */
static Key key_from_cursor(unsigned char final)
{
    switch (final) {
    case 'A': return KEY_UP;
    case 'B': return KEY_DOWN;
    case 'C': return KEY_RIGHT;
    case 'D': return KEY_LEFT;
    case 'M': return KEY_CONFIRM;
    default: return KEY_NONE;
    }
}

/** Interprets a complete CSI sequence ending in `final`. */
static void dispatch_csi(InputDecoder *decoder, unsigned char final)
{
    const char *parameters = decoder->parameters;
    if (parameters[0] == '?') {
        if (final == 'u' && (strtol(parameters + 1, NULL, 10) & KITTY_REPORT_EVENTS))
            publish_signal(decoder, EVENT_KEY_RELEASE_AVAILABLE);
        return;
    }
    if (final == 'O' && !parameters[0]) {
        publish_signal(decoder, EVENT_FOCUS_LOST);
        return;
    }

    long code = strtol(parameters, NULL, 10);
    long modifiers = 0;
    long event = 1;
    const char *second = strchr(parameters, ';');
    if (second) {
        char *end;
        modifiers = strtol(second + 1, &end, 10) - 1;
        if (*end == ':')
            event = strtol(end + 1, NULL, 10);
    }
    KeyAction action = event == 3 ? KEY_ACTION_RELEASE : event == 2 ? KEY_ACTION_REPEAT : KEY_ACTION_PRESS;
    bool control = modifiers > 0 && (modifiers & MODIFIER_CONTROL);

    if (final == 'u')
        publish_key(decoder, key_from_code(code, control), action);
    else if (final >= 'A' && final <= 'D')
        publish_key(decoder, key_from_cursor(final), action);
}

/** Advances the decoder by one byte while collecting a CSI sequence. */
static void feed_csi(InputDecoder *decoder, unsigned char byte)
{
    if (byte == ESCAPE_BYTE) {
        decoder->state = INPUT_ESCAPE;
    } else if (byte == '[' && decoder->parameter_length == 0) {
        decoder->state = INPUT_SKIP_ONE;
    } else if (byte >= 0x40 && byte <= 0x7e) {
        size_t length = decoder->parameter_length;
        decoder->state = INPUT_GROUND;
        if (length < INPUT_MAX_PARAMETERS) {
            decoder->parameters[length] = '\0';
            dispatch_csi(decoder, byte);
        }
    } else if (decoder->parameter_length < INPUT_MAX_PARAMETERS) {
        decoder->parameters[decoder->parameter_length++] = (char)byte;
    }
}

void input_init(InputDecoder *decoder, const EventBus *bus)
{
    memset(decoder, 0, sizeof *decoder);
    decoder->bus = bus;
}

void input_feed(InputDecoder *decoder, const unsigned char *bytes, size_t length)
{
    for (size_t i = 0; i < length; i++) {
        unsigned char byte = bytes[i];
        switch (decoder->state) {
        case INPUT_GROUND:
            if (byte == ESCAPE_BYTE)
                decoder->state = INPUT_ESCAPE;
            else
                publish_key(decoder, key_from_code(byte, false), KEY_ACTION_PRESS);
            break;
        case INPUT_ESCAPE:
            if (byte == ESCAPE_BYTE) {
                publish_key(decoder, KEY_BACK, KEY_ACTION_PRESS);
            } else {
                decoder->parameter_length = 0;
                decoder->state = byte == '[' ? INPUT_CSI : byte == 'O' ? INPUT_SS3 : INPUT_GROUND;
            }
            break;
        case INPUT_CSI:
            feed_csi(decoder, byte);
            break;
        case INPUT_SS3:
            decoder->state = INPUT_GROUND;
            publish_key(decoder, key_from_cursor(byte), KEY_ACTION_PRESS);
            break;
        case INPUT_SKIP_ONE:
            decoder->state = INPUT_GROUND;
            break;
        }
    }
}

void input_idle(InputDecoder *decoder)
{
    if (decoder->state == INPUT_ESCAPE)
        publish_key(decoder, KEY_BACK, KEY_ACTION_PRESS);
    decoder->state = INPUT_GROUND;
}
