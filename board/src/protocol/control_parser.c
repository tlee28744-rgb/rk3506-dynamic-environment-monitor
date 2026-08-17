#include "control_parser.h"

#include <string.h>

static void discard_prefix(ControlParser *parser, size_t size)
{
    if (size >= parser->length) {
        parser->dropped_bytes += parser->length;
        parser->length = 0;
        return;
    }
    memmove(parser->buffer, parser->buffer + size, parser->length - size);
    parser->length -= size;
    parser->dropped_bytes += size;
}

void control_parser_init(ControlParser *parser)
{
    if (parser != NULL) {
        memset(parser, 0, sizeof(*parser));
    }
}

void control_parser_feed(ControlParser *parser, const uint8_t *data, size_t size)
{
    if (parser == NULL || data == NULL || size == 0U) {
        return;
    }
    if (size >= CONTROL_PARSER_CAPACITY) {
        data += size - CONTROL_PARSER_CAPACITY;
        size = CONTROL_PARSER_CAPACITY;
        parser->dropped_bytes += parser->length;
        parser->length = 0;
    }
    if (parser->length + size > CONTROL_PARSER_CAPACITY) {
        discard_prefix(parser, parser->length + size - CONTROL_PARSER_CAPACITY);
    }
    memcpy(parser->buffer + parser->length, data, size);
    parser->length += size;
}

int control_parser_next_event(
    ControlParser *parser,
    ControlEvent *event,
    int *codec_error)
{
    if (parser == NULL || event == NULL || codec_error == NULL) {
        return -1;
    }
    *codec_error = PROTOCOL_CODEC_OK;

    size_t header = 0;
    while (header + 1U < parser->length &&
           !((parser->buffer[header] == 0x55U &&
              parser->buffer[header + 1U] == 0xAAU) ||
             (parser->buffer[header] == 0xAAU &&
              parser->buffer[header + 1U] == 0x55U))) {
        ++header;
    }
    if (header > 0U) {
        discard_prefix(parser, header);
    }
    if (parser->length < 2U) {
        return 0;
    }
    const int is_command = parser->buffer[0] == 0x55U && parser->buffer[1] == 0xAAU;
    const int is_ack = parser->buffer[0] == 0xAAU && parser->buffer[1] == 0x55U;
    if (!is_command && !is_ack) {
        discard_prefix(parser, 1);
        return 0;
    }
    if (parser->length < 3U) {
        return 0;
    }

    size_t frame_size = is_ack ? PROTOCOL_ACK_FRAME_SIZE
                               : protocol_control_frame_size(parser->buffer[2]);
    if (frame_size == 0U) {
        *codec_error = PROTOCOL_CODEC_INVALID_FUNCTION;
        discard_prefix(parser, 1);
        return -1;
    }
    if (parser->length < frame_size) {
        return 0;
    }

    const int result = is_ack
                           ? protocol_decode_control_ack(parser->buffer, frame_size,
                                                         &event->ack)
                           : protocol_decode_control_command(parser->buffer, frame_size,
                                                             &event->command);
    if (result != PROTOCOL_CODEC_OK) {
        *codec_error = result;
        if (result == PROTOCOL_CODEC_INVALID_CRC) {
            ++parser->crc_errors;
        }
        discard_prefix(parser, 1);
        return -1;
    }
    memmove(parser->buffer, parser->buffer + frame_size,
            parser->length - frame_size);
    parser->length -= frame_size;
    event->type = is_ack ? CONTROL_EVENT_ACK : CONTROL_EVENT_COMMAND;
    return 1;
}

int control_parser_next(
    ControlParser *parser,
    ProtocolControlCommand *command,
    int *codec_error)
{
    ControlEvent event;
    const int result = control_parser_next_event(parser, &event, codec_error);
    if (result == 1 && event.type == CONTROL_EVENT_COMMAND) {
        *command = event.command;
        return 1;
    }
    return result == 1 ? 0 : result;
}
