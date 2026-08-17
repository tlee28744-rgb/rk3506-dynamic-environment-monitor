#!/usr/bin/env python3
"""Protocol frame validator and stage-4 control/ACK test client."""

from __future__ import annotations

import argparse
import os
import select
import sys
from datetime import datetime
from dataclasses import dataclass

try:
    import termios
except ImportError:
    termios = None  # type: ignore[assignment]

FRAME_SIZE = 48
ACK_SIZE = 8


def crc8_smbus(data: bytes) -> int:
    crc = 0
    for value in data:
        crc ^= value
        for _ in range(8):
            crc = ((crc << 1) ^ 0x07) & 0xFF if crc & 0x80 else (crc << 1) & 0xFF
    return crc


def build_control_command(function_code: int, value: int = 0,
                          date_time: datetime | None = None) -> bytes:
    if function_code == 0x04:
        current = date_time or datetime.now()
        body = bytes((0x55, 0xAA, function_code)) + current.year.to_bytes(2, "big") + bytes(
            (current.month, current.day, current.hour, current.minute, current.second))
    elif function_code in (0x01, 0x02, 0x03):
        body = bytes((0x55, 0xAA, function_code, value, 0, 0, 0))
    else:
        raise ValueError("unsupported control function")
    return body + bytes((crc8_smbus(body),))


def decode_ack(frame: bytes) -> tuple[int, bool]:
    if len(frame) != ACK_SIZE or frame[:2] != b"\xAA\x55":
        raise ValueError("invalid ACK header/size")
    if frame[2] not in (0x01, 0x02, 0x03, 0x04) or crc8_smbus(frame[:7]) != frame[7]:
        raise ValueError("invalid ACK function/CRC8")
    return frame[2], bool(frame[3])


def crc16_ccitt_false(data: bytes) -> int:
    crc = 0xFFFF
    for value in data:
        crc ^= value << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


def read_u16(data: bytes, offset: int) -> int:
    return int.from_bytes(data[offset : offset + 2], "big", signed=False)


def read_i16(data: bytes, offset: int) -> int:
    return int.from_bytes(data[offset : offset + 2], "big", signed=True)


def read_u32(data: bytes, offset: int) -> int:
    return int.from_bytes(data[offset : offset + 4], "big", signed=False)


@dataclass(frozen=True)
class DecodedFrame:
    identifier: int
    sequence: int
    values: dict[str, object]


def validate_frame(frame: bytes) -> None:
    if len(frame) != FRAME_SIZE:
        raise ValueError(f"expected 48 bytes, got {len(frame)}")
    if frame[3] != FRAME_SIZE:
        raise ValueError(f"invalid length byte {frame[3]}")
    expected_header = {0x01: b"\xAA\xBB", 0x21: b"\xEE\xFF"}.get(frame[2])
    if expected_header is None or frame[:2] != expected_header:
        raise ValueError("invalid header/identifier pair")
    expected_crc = crc16_ccitt_false(frame[:46])
    received_crc = read_u16(frame, 46)
    if expected_crc != received_crc:
        raise ValueError(f"CRC16 mismatch expected={expected_crc:04X} received={received_crc:04X}")


def decode_frame(frame: bytes) -> DecodedFrame:
    validate_frame(frame)
    identifier = frame[2]
    sequence = read_u32(frame, 4)
    if identifier == 0x01:
        values = {
            "time": f"{read_u16(frame, 8):04d}-{frame[10]:02d}-{frame[11]:02d} "
            f"{frame[12]:02d}:{frame[13]:02d}:{frame[14]:02d}",
            "memory_free_percent": frame[15],
            "cpu_usage_percent": frame[16],
            "disk_usage_percent": frame[17],
            "heartbeat_seconds": frame[18],
            "backlight_enabled": frame[23],
            "backlight_level": frame[24],
            "buzzer_enabled": frame[25],
        }
    else:
        values = {
            "temperature_c": read_i16(frame, 8) / 10.0,
            "humidity_percent": read_u16(frame, 10) / 10.0,
            "pressure_hpa": read_u16(frame, 12) / 10.0,
            "altitude_m": read_i16(frame, 14) / 10.0,
            "oxygen_percent": read_u16(frame, 16) / 10.0,
            "co2_ppm": read_u16(frame, 18),
            "h2s_ppm": read_u16(frame, 20) / 10.0,
            "ch4_lel": read_u16(frame, 22) / 10.0,
            "heading_degree": read_u16(frame, 24) / 10.0,
            "x": read_u16(frame, 26),
            "y": read_u16(frame, 28),
            "compass_valid": bool(read_u16(frame, 30)),
        }
    return DecodedFrame(identifier, sequence, values)


class FrameStreamParser:
    def __init__(self) -> None:
        self.buffer = bytearray()

    def feed(self, data: bytes) -> list[bytes]:
        self.buffer.extend(data)
        frames: list[bytes] = []
        headers = (b"\xAA\xBB", b"\xEE\xFF")
        while True:
            positions = [self.buffer.find(header) for header in headers]
            positions = [position for position in positions if position >= 0]
            if not positions:
                self.buffer[:] = self.buffer[-1:] if self.buffer[-1:] in (b"\xAA", b"\xEE") else b""
                break
            start = min(positions)
            if start:
                del self.buffer[:start]
            if len(self.buffer) < 4:
                break
            if self.buffer[3] != FRAME_SIZE:
                del self.buffer[0]
                continue
            if len(self.buffer) < FRAME_SIZE:
                break
            candidate = bytes(self.buffer[:FRAME_SIZE])
            try:
                validate_frame(candidate)
            except ValueError as error:
                print(f"WARN dropped candidate: {error}", file=sys.stderr)
                del self.buffer[0]
                continue
            frames.append(candidate)
            del self.buffer[:FRAME_SIZE]
        return frames


def configure_posix_serial(file_descriptor: int, baud: int) -> None:
    if os.name != "posix" or termios is None:
        raise RuntimeError("serial mode currently requires Linux/POSIX; use --hex or --self-test on Windows")
    speed = {9600: termios.B9600, 115200: termios.B115200}[baud]
    attributes = termios.tcgetattr(file_descriptor)
    attributes[0] = 0
    attributes[1] = 0
    attributes[2] = termios.CS8 | termios.CLOCAL | termios.CREAD
    attributes[3] = 0
    attributes[4] = speed
    attributes[5] = speed
    attributes[6][termios.VMIN] = 0
    attributes[6][termios.VTIME] = 0
    termios.tcsetattr(file_descriptor, termios.TCSANOW, attributes)


def receive(device: str, baud: int, command: bytes | None = None,
            drop_device_acks: int = 0) -> None:
    descriptor = os.open(device, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    try:
        configure_posix_serial(descriptor, baud)
        parser = FrameStreamParser()
        ack_buffer = bytearray()
        if command is not None:
            os.write(descriptor, command)
            print(f"Sent control frame: {command.hex(' ').upper()}")
        print(f"Listening on {device} at {baud}. Press Ctrl+C to stop.")
        while True:
            readable, _, _ = select.select([descriptor], [], [], 1.0)
            if not readable:
                continue
            incoming = os.read(descriptor, 4096)
            ack_buffer.extend(incoming)
            ack_start = ack_buffer.find(b"\xAA\x55")
            if ack_start >= 0 and len(ack_buffer) >= ack_start + ACK_SIZE:
                ack = bytes(ack_buffer[ack_start : ack_start + ACK_SIZE])
                try:
                    function_code, success = decode_ack(ack)
                    print(f"ACK func=0x{function_code:02X} success={success}")
                except ValueError as error:
                    print(f"WARN dropped ACK: {error}", file=sys.stderr)
                del ack_buffer[: ack_start + ACK_SIZE]
            for frame in parser.feed(incoming):
                decoded = decode_frame(frame)
                print(f"id=0x{decoded.identifier:02X} seq={decoded.sequence} {decoded.values}")
                if decoded.identifier == 0x01:
                    if drop_device_acks > 0:
                        print(f"FAULT dropped device ACK seq={decoded.sequence}")
                        drop_device_acks -= 1
                    else:
                        os.write(descriptor, bytes.fromhex("AA 55 01 01 00 00 00 69"))
    finally:
        os.close(descriptor)


DEVICE_VECTOR = bytes.fromhex(
    "AA BB 01 30 00 00 00 01 07 EA 08 11 09 31 09 4A "
    "04 26 02 FF FF FF FF 01 05 00 00 00 00 00 00 00 "
    "00 00 00 00 00 00 00 00 00 00 00 00 00 00 E3 BE"
)
ENVIRONMENT_VECTOR = bytes.fromhex(
    "EE FF 21 30 00 00 00 01 00 FD 02 26 27 94 04 D2 "
    "00 D1 03 20 00 0C 00 23 04 D2 03 E8 01 F4 00 01 "
    "01 00 00 01 00 01 01 00 00 00 00 00 00 00 16 3D"
)


def self_test() -> None:
    assert crc8_smbus(b"123456789") == 0xF4
    assert build_control_command(0x01, 1) == bytes.fromhex("55 AA 01 01 00 00 00 82")
    assert decode_ack(bytes.fromhex("AA 55 01 01 00 00 00 69")) == (1, True)
    assert crc16_ccitt_false(b"123456789") == 0x29B1
    assert decode_frame(DEVICE_VECTOR).values["cpu_usage_percent"] == 4
    assert decode_frame(ENVIRONMENT_VECTOR).values["temperature_c"] == 25.3
    parser = FrameStreamParser()
    assert parser.feed(b"noise" + DEVICE_VECTOR[:13]) == []
    parsed = parser.feed(DEVICE_VECTOR[13:] + ENVIRONMENT_VECTOR)
    assert parsed == [DEVICE_VECTOR, ENVIRONMENT_VECTOR]
    damaged = bytearray(DEVICE_VECTOR)
    damaged[16] ^= 1
    try:
        validate_frame(bytes(damaged))
    except ValueError:
        pass
    else:
        raise AssertionError("damaged frame passed CRC validation")
    print("protocol_test.py: PASS")


def main() -> int:
    argument_parser = argparse.ArgumentParser()
    argument_parser.add_argument("--serial", help="POSIX serial or PTY device")
    argument_parser.add_argument("--baud", type=int, choices=(9600, 115200), default=115200)
    argument_parser.add_argument("--hex", dest="hex_frame", help="decode one hexadecimal frame")
    argument_parser.add_argument("--self-test", action="store_true")
    argument_parser.add_argument("--command", choices=("backlight", "brightness", "buzzer", "time"))
    argument_parser.add_argument("--value", type=int, default=1)
    argument_parser.add_argument("--drop-device-acks", type=int, default=0)
    arguments = argument_parser.parse_args()

    if arguments.self_test:
        self_test()
    elif arguments.hex_frame:
        print(decode_frame(bytes.fromhex(arguments.hex_frame)))
    elif arguments.serial:
        command = None
        if arguments.command:
            function_code = {"backlight": 1, "brightness": 2, "buzzer": 3, "time": 4}[arguments.command]
            command = build_control_command(function_code, arguments.value)
        receive(arguments.serial, arguments.baud, command, arguments.drop_device_acks)
    else:
        argument_parser.error("one of --serial, --hex or --self-test is required")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
