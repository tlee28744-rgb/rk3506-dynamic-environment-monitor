#ifndef RK3506_FRAME_CODEC_H
#define RK3506_FRAME_CODEC_H

#include "protocol_defs.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

int protocol_encode_device_frame(
    uint32_t sequence,
    const ProtocolDevicePayload *payload,
    uint8_t *output,
    size_t output_size);

int protocol_encode_environment_frame(
    uint32_t sequence,
    const ProtocolEnvironmentPayload *payload,
    uint8_t *output,
    size_t output_size);

int protocol_validate_long_frame(const uint8_t *frame, size_t frame_size);

#ifdef __cplusplus
}
#endif

#endif
