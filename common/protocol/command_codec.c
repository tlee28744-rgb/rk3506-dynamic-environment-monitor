#include "command_codec.h"

#include "byte_order.h"
#include "crc.h"

#include <string.h>

static int is_control_function(uint8_t function_code)
{
    return function_code >= PROTOCOL_FUNCTION_BACKLIGHT_ENABLE &&
           function_code <= PROTOCOL_FUNCTION_SET_TIME;
}

size_t protocol_control_frame_size(uint8_t function_code)
{
    if (function_code == PROTOCOL_FUNCTION_SET_TIME) {
        return PROTOCOL_TIME_FRAME_SIZE;
    }
    if (function_code >= PROTOCOL_FUNCTION_BACKLIGHT_ENABLE &&
        function_code <= PROTOCOL_FUNCTION_BUZZER_ENABLE) {
        return PROTOCOL_CONTROL_FRAME_SIZE;
    }
    return 0;
}

int protocol_encode_control_command(
    const ProtocolControlCommand *command,
    uint8_t *output,
    size_t output_size)
{
    if (command == NULL || output == NULL) {
        return PROTOCOL_CODEC_INVALID_ARGUMENT;
    }
    const size_t frame_size = protocol_control_frame_size(command->function_code);
    if (frame_size == 0U) {
        return PROTOCOL_CODEC_INVALID_FUNCTION;
    }
    if (output_size < frame_size) {
        return PROTOCOL_CODEC_INVALID_SIZE;
    }

    memset(output, 0, frame_size);
    output[0] = 0x55;
    output[1] = 0xAA;
    output[2] = command->function_code;
    if (command->function_code == PROTOCOL_FUNCTION_SET_TIME) {
        protocol_write_be16(&output[3], command->date_time.year);
        output[5] = command->date_time.month;
        output[6] = command->date_time.day;
        output[7] = command->date_time.hour;
        output[8] = command->date_time.minute;
        output[9] = command->date_time.second;
    } else {
        output[3] = command->value;
    }
    output[frame_size - 1U] = protocol_crc8_smbus(output, frame_size - 1U);
    return (int)frame_size;
}

int protocol_decode_control_command(
    const uint8_t *frame,
    size_t frame_size,
    ProtocolControlCommand *command)
{
    if (frame == NULL || command == NULL) {
        return PROTOCOL_CODEC_INVALID_ARGUMENT;
    }
    if (frame_size < 3U || frame[0] != 0x55 || frame[1] != 0xAA) {
        return PROTOCOL_CODEC_INVALID_HEADER;
    }
    const size_t expected_size = protocol_control_frame_size(frame[2]);
    if (expected_size == 0U) {
        return PROTOCOL_CODEC_INVALID_FUNCTION;
    }
    if (frame_size != expected_size) {
        return PROTOCOL_CODEC_INVALID_SIZE;
    }
    if (protocol_crc8_smbus(frame, frame_size - 1U) != frame[frame_size - 1U]) {
        return PROTOCOL_CODEC_INVALID_CRC;
    }

    memset(command, 0, sizeof(*command));
    command->function_code = frame[2];
    if (command->function_code == PROTOCOL_FUNCTION_SET_TIME) {
        command->date_time.year = protocol_read_be16(&frame[3]);
        command->date_time.month = frame[5];
        command->date_time.day = frame[6];
        command->date_time.hour = frame[7];
        command->date_time.minute = frame[8];
        command->date_time.second = frame[9];
    } else {
        command->value = frame[3];
    }
    return PROTOCOL_CODEC_OK;
}

int protocol_encode_control_ack(
    const ProtocolControlAck *ack,
    uint8_t *output,
    size_t output_size)
{
    if (ack == NULL || output == NULL) {
        return PROTOCOL_CODEC_INVALID_ARGUMENT;
    }
    if (!is_control_function(ack->function_code)) {
        return PROTOCOL_CODEC_INVALID_FUNCTION;
    }
    if (output_size < PROTOCOL_ACK_FRAME_SIZE) {
        return PROTOCOL_CODEC_INVALID_SIZE;
    }

    memset(output, 0, PROTOCOL_ACK_FRAME_SIZE);
    output[0] = 0xAA;
    output[1] = 0x55;
    output[2] = ack->function_code;
    output[3] = ack->success != 0U ? 1U : 0U;
    output[7] = protocol_crc8_smbus(output, 7);
    return PROTOCOL_ACK_FRAME_SIZE;
}

int protocol_decode_control_ack(
    const uint8_t *frame,
    size_t frame_size,
    ProtocolControlAck *ack)
{
    if (frame == NULL || ack == NULL) {
        return PROTOCOL_CODEC_INVALID_ARGUMENT;
    }
    if (frame_size != PROTOCOL_ACK_FRAME_SIZE) {
        return PROTOCOL_CODEC_INVALID_SIZE;
    }
    if (frame[0] != 0xAA || frame[1] != 0x55) {
        return PROTOCOL_CODEC_INVALID_HEADER;
    }
    if (!is_control_function(frame[2])) {
        return PROTOCOL_CODEC_INVALID_FUNCTION;
    }
    if (protocol_crc8_smbus(frame, 7) != frame[7]) {
        return PROTOCOL_CODEC_INVALID_CRC;
    }

    ack->function_code = frame[2];
    ack->success = frame[3] != 0U ? 1U : 0U;
    return PROTOCOL_CODEC_OK;
}
