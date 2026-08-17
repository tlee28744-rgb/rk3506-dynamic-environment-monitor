#ifndef RK3506_CONTROL_PARSER_H
#define RK3506_CONTROL_PARSER_H

#include "command_codec.h"

#include <stddef.h>
#include <stdint.h>

enum { CONTROL_PARSER_CAPACITY = 512 };

typedef struct {
    uint8_t buffer[CONTROL_PARSER_CAPACITY];
    size_t length;
    unsigned long dropped_bytes;
    unsigned long crc_errors;
} ControlParser;

typedef enum {
    CONTROL_EVENT_COMMAND = 1,
    CONTROL_EVENT_ACK = 2
} ControlEventType;

typedef struct {
    ControlEventType type;
    ProtocolControlCommand command;
    ProtocolControlAck ack;
} ControlEvent;

void control_parser_init(ControlParser *parser);
void control_parser_feed(ControlParser *parser, const uint8_t *data, size_t size);

/* Returns 1 for a command, 0 when more bytes are needed, -1 after dropping an
 * invalid candidate. codec_error receives a PROTOCOL_CODEC_* value. */
int control_parser_next(
    ControlParser *parser,
    ProtocolControlCommand *command,
    int *codec_error);

int control_parser_next_event(
    ControlParser *parser,
    ControlEvent *event,
    int *codec_error);

#endif
