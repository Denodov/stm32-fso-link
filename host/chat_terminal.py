#!/usr/bin/env python3
"""Display FSO chat while writing link statistics to a separate file."""

import argparse
import pathlib
import sys
import threading

try:
    import serial
except ImportError:
    sys.exit("Missing pyserial. Install it with: python3 -m pip install pyserial")


def display_record(line, stats_file):
    """Route one complete line from the STM32's USB serial protocol."""
    if line.startswith(b"STATS "):
        stats_file.write(line.decode("ascii", errors="replace") + "\n")
        stats_file.flush()
    elif line.startswith(b"CHAT "):
        try:
            text = bytes.fromhex(line[5:].decode("ascii")).decode(
                "utf-8", errors="replace"
            )
        except (ValueError, UnicodeDecodeError):
            print("\n[Invalid chat record]", flush=True)
            return
        print(f"\nThem: {text.rstrip(chr(13) + chr(10))}", flush=True)
    elif line.startswith(b"LINK "):
        print(f"\n[{line.decode('ascii', errors='replace')}]", flush=True)
    elif line:
        print(f"\n[STM32: {line.decode('utf-8', errors='replace')}]", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="STM32 serial port, e.g. /dev/ttyACM0")
    parser.add_argument(
        "--stats-file", default="link-stats.log", help="append statistics here"
    )
    args = parser.parse_args()

    try:
        stats = pathlib.Path(args.stats_file).open("a", encoding="utf-8", buffering=1)
        port = serial.Serial(args.port, 115200, timeout=0.2, write_timeout=2)
    except (OSError, serial.SerialException) as exc:
        sys.exit(f"Could not open serial port or statistics file: {exc}")

    stopped = threading.Event()

    def receive():
        pending = bytearray()
        try:
            while not stopped.is_set():
                chunk = port.read(256)
                if not chunk:
                    continue
                pending.extend(chunk)
                while b"\n" in pending:
                    line, _, rest = pending.partition(b"\n")
                    pending[:] = rest
                    display_record(line.rstrip(b"\r"), stats)
                if len(pending) > 4096:
                    pending.clear()
                    print("\n[Discarded oversized serial record]", flush=True)
        except (OSError, serial.SerialException) as exc:
            if not stopped.is_set():
                print(f"\n[Serial connection lost: {exc}]", flush=True)
                stopped.set()

    worker = threading.Thread(target=receive, daemon=True)
    worker.start()
    print(f"Chat on {args.port}; statistics appended to {args.stats_file}")
    print("Type a message and press Enter. Ctrl+C exits.")

    try:
        while not stopped.is_set():
            message = input()
            encoded = message.encode("utf-8")
            # The STM32 sends at 100 bytes; reserve one byte for newline.
            if len(encoded) > 99:
                print("[Message too long: maximum 99 UTF-8 bytes]", flush=True)
                continue
            port.write(encoded + b"\n")
            print(f"You: {message}", flush=True)
    except (EOFError, KeyboardInterrupt):
        print("\nClosing chat.")
    except (OSError, serial.SerialException) as exc:
        print(f"\n[Serial connection lost: {exc}]", file=sys.stderr)
    finally:
        stopped.set()
        worker.join(timeout=1)
        port.close()
        stats.close()


if __name__ == "__main__":
    main()
