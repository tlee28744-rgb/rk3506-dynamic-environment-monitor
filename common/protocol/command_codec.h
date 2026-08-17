#ifndef RK3506_COMMAND_CODEC_H
#define RK3506_COMMAND_CODEC_H

#include "protocol_defs.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    PROTOCOL_CODEC_OK = 0,
    PROTOCOL_CODEC_INVALID_ARGUMENT = -1,
    PROTOCOL_CODEC_INVALID_SIZE = -2,
    PROTOCOL_CODEC_INVALID_HEADER = -3,
    PROTOCOL_CODEC_INVALID_FUNCTION = -4,
    PROTOCOL_CODEC_INVALID_CRC = -5
};

size_t protocol_control_frame_size(uint8_t function_code);

int protocol_encode_control_command(
    const ProtocolControlCommand *command,
    uint8_t *output,
    size_t output_size);

int protocol_decode_control_command(
    const uint8_t *frame,
    size_t frame_size,
    ProtocolControlCommand *command);

int protocol_encode_control_ack(
    const ProtocolControlAck *ack,
    uint8_t *output,
    size_t output_size);

int protocol_decode_control_ack(
    const uint8_t *frame,
    size_t frame_size,
    ProtocolControlAck *ack);

#ifdef __cplusplus
}
#endif

#endif
