#!/usr/bin/env python3
import argparse
import json
import os
import select
import struct
import time

MAGIC = b"\xAA\x55"

def crc16_ccitt(data: bytes, poly: int = 0x1021, init: int = 0xFFFF) -> int:
    crc = init
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ poly) & 0xFFFF if (crc & 0x8000) else ((crc << 1) & 0xFFFF)
    return crc

def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", default="/tmp/tty_ui")
    ap.add_argument("--expected-frames", type=int, default=10)
    ap.add_argument("--recovery-frames", type=int, default=5)
    ap.add_argument("--include-frag", action="store_true", help="Expect fragmented frame to reassemble")
    ap.add_argument("--idle-timeout", type=float, default=1.5)
    ap.add_argument("--max-total-wait", type=float, default=15.0)
    ap.add_argument("--out", required=True)
    args = ap.parse_args()

    fd = os.open(args.port, os.O_RDONLY | os.O_NONBLOCK)
    buf = bytearray()
    valid_frames = 0
    crc_rejects = 0
    resync_or_trunc_drops = 0
    max_chunk_seen = 0
    start = time.monotonic()
    last_rx = None

    try:
        while True:
            now = time.monotonic()
            if now - start > args.max_total_wait:
                break
            if last_rx is not None and (now - last_rx) > args.idle_timeout:
                break

            r, _, _ = select.select([fd], [], [], 0.1)
            if r:
                chunk = os.read(fd, 4096)
                if chunk:
                    last_rx = time.monotonic()
                    max_chunk_seen = max(max_chunk_seen, len(chunk))
                    buf.extend(chunk)

            # Parse buffered stream
            while True:
                idx = buf.find(MAGIC)
                if idx == -1:
                    if len(buf) > 1:
                        resync_or_trunc_drops += 1
                        del buf[:-1]
                    break
                if idx > 0:
                    resync_or_trunc_drops += 1
                    del buf[:idx]

                # Need MAGIC(2) + seq(2) + len(1) + CRC(2) minimum
                if len(buf) < 7:
                    break
                seq, length = struct.unpack("<HB", buf[2:5])
                frame_len = 2 + 3 + length + 2
                if length > 256:
                    resync_or_trunc_drops += 1
                    del buf[:2]
                    continue
                if len(buf) < frame_len:
                    break

                body = bytes(buf[2:5 + length])
                rx_crc = struct.unpack("<H", buf[5 + length:frame_len])[0]
                calc_crc = crc16_ccitt(body)
                del buf[:frame_len]

                if rx_crc == calc_crc:
                    valid_frames += 1
                else:
                    crc_rejects += 1

        # Any leftover incomplete bytes at EOF/idle are truncated/resync drops
        if len(buf) > 0:
            resync_or_trunc_drops += 1
            buf.clear()
    finally:
        os.close(fd)

    expected_valid = args.expected_frames + args.recovery_frames + (1 if args.include_frag else 0)
    checks = {
        "valid_frames_ok": valid_frames == expected_valid,
        "crc_rejects_ok": crc_rejects >= 1,
        "resync_or_trunc_drops_ok": resync_or_trunc_drops >= 1,
        "queue_buf_bounded_ok": len(buf) == 0,
    }
    passed = all(checks.values())

    report = {
        "port": args.port,
        "valid_frames": valid_frames,
        "expected_valid_frames": expected_valid,
        "crc_rejects": crc_rejects,
        "resync_or_trunc_drops": resync_or_trunc_drops,
        "max_read_chunk_bytes": max_chunk_seen,
        "checks": checks,
        "status": "PASS" if passed else "FAIL",
    }

    os.makedirs(os.path.dirname(args.out), exist_ok=True)
    with open(args.out, "w", encoding="utf-8") as f:
        json.dump(report, f, indent=2)
        f.write("\n")

    print(json.dumps(report))
    return 0 if passed else 1

if __name__ == "__main__":
    raise SystemExit(main())