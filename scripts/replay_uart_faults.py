#!/usr/bin/env python3
import argparse
import struct
import time
import serial

MAGIC = b"\xAA\x55"

def crc16_ccitt(data: bytes, poly: int = 0x1021, init: int = 0xFFFF) -> int:
    crc = init
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ poly) & 0xFFFF if (crc & 0x8000) else ((crc << 1) & 0xFFFF)
    return crc

def build_frame(seq: int, payload: bytes, bad_crc: bool = False) -> bytes:
    body = struct.pack("<HB", seq, len(payload)) + payload
    crc = crc16_ccitt(body)
    if bad_crc:
        crc ^= 0xFFFF
    return MAGIC + body + struct.pack("<H", crc)

def send_chunks(port: serial.Serial, data: bytes, chunk_size: int, delay: float) -> None:
    for i in range(0, len(data), chunk_size):
        port.write(data[i:i + chunk_size])
        port.flush()
        if delay > 0:
            time.sleep(delay)

def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", default="/tmp/tty_stm32")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--frames", type=int, default=10)
    args = ap.parse_args()

    payload = b'{"telem":1}'
    with serial.Serial(args.port, args.baud, timeout=0.2) as ser:
        # 1. Happy burst
        for seq in range(1, args.frames + 1):
            send_chunks(ser, build_frame(seq, payload), chunk_size=64, delay=0.02)

        # 2. Fragmented / split framing (simulates partial DMA/UART chunks)
        frag = build_frame(args.frames + 1, payload)
        send_chunks(ser, frag, chunk_size=1, delay=0.01)

        # 3. Bad CRC (framing/corruption fault)
        ser.write(build_frame(args.frames + 2, payload, bad_crc=True))
        ser.flush()

        # 4. Truncated tail + noise burst (ORE/resync stress)
        trunc = build_frame(args.frames + 3, payload)[:-3]
        ser.write(b"\x00\xFF\xFE" + trunc)
        ser.flush()
        time.sleep(0.3)

        # 5. Post-fault recovery burst
        for seq in range(args.frames + 4, args.frames + 9):
            send_chunks(ser, build_frame(seq, payload), chunk_size=64, delay=0.02)

if __name__ == "__main__":
    main()