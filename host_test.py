#!/usr/bin/env python3
"""
host_test.py — Host-side test utility for the RP2040 HID+CDC composite device.

Requirements:  pip install pyserial

Usage:
    python host_test.py /dev/ttyACM0          # Linux
    python host_test.py /dev/cu.usbmodemXXXX  # macOS
    python host_test.py COM3                   # Windows

Interactive commands:
    move <dx> <dy>             Move the mouse
    click [left|right|middle]  Click a button
    scroll <amount>            Scroll wheel
    type <text>                Type a string via keyboard HID
    key <modifier> <keycode>   Raw keyboard report
    leds                       Query keyboard LED state
    quit / exit                Exit
"""

import sys
import time
import serial

# HID keycode lookup for printable ASCII (US layout)
_ASCII_TO_HID = {}

def _build_ascii_table():
    # a-z  → keycodes 4-29
    for i, c in enumerate("abcdefghijklmnopqrstuvwxyz"):
        _ASCII_TO_HID[c] = (0, 4 + i)
        _ASCII_TO_HID[c.upper()] = (0x02, 4 + i)   # Shift

    # 1-9,0 → keycodes 30-39
    for i, c in enumerate("1234567890"):
        _ASCII_TO_HID[c] = (0, 30 + i)

    # Shifted digits (US layout)
    shifted_digits = "!@#$%^&*()"
    for i, c in enumerate(shifted_digits):
        _ASCII_TO_HID[c] = (0x02, 30 + i)

    # Special characters
    specials = {
        '\n': (0, 0x28),  ' ': (0, 0x2C), '-': (0, 0x2D), '=': (0, 0x2E),
        '[':  (0, 0x2F),  ']': (0, 0x30), '\\': (0, 0x31), ';': (0, 0x33),
        "'":  (0, 0x34),  '`': (0, 0x35), ',':  (0, 0x36), '.': (0, 0x37),
        '/':  (0, 0x38),
        '_':  (0x02, 0x2D), '+': (0x02, 0x2E), '{': (0x02, 0x2F),
        '}':  (0x02, 0x30), '|': (0x02, 0x31), ':': (0x02, 0x33),
        '"':  (0x02, 0x34), '~': (0x02, 0x35), '<': (0x02, 0x36),
        '>':  (0x02, 0x37), '?': (0x02, 0x38),
        '\t': (0, 0x2B),
    }
    _ASCII_TO_HID.update(specials)

_build_ascii_table()


def send_cmd(ser: serial.Serial, cmd: str):
    """Send a command and print the response."""
    ser.write((cmd + "\n").encode())
    time.sleep(0.02)
    while ser.in_waiting:
        print("  <", ser.readline().decode(errors="replace").strip())


def cmd_move(ser, args):
    parts = args.split()
    if len(parts) < 2:
        print("Usage: move <dx> <dy>")
        return
    send_cmd(ser, f"M {parts[0]} {parts[1]}")


def cmd_click(ser, args):
    btn_map = {"left": 1, "right": 2, "middle": 4, "l": 1, "r": 2, "m": 4}
    btn = btn_map.get(args.strip().lower(), 1)
    send_cmd(ser, f"M 0 0 {btn}")
    time.sleep(0.05)
    send_cmd(ser, "M 0 0 0")       # release


def cmd_scroll(ser, args):
    try:
        amt = int(args.strip())
    except ValueError:
        print("Usage: scroll <amount>")
        return
    send_cmd(ser, f"M 0 0 0 {amt}")


def cmd_type(ser, args):
    for ch in args:
        entry = _ASCII_TO_HID.get(ch)
        if entry is None:
            continue
        mod, kc = entry
        send_cmd(ser, f"K {mod} {kc}")      # press
        time.sleep(0.02)
        send_cmd(ser, "K 0 0")              # release
        time.sleep(0.02)


def cmd_key(ser, args):
    send_cmd(ser, f"K {args}")


def cmd_leds(ser, _args):
    send_cmd(ser, "L")


def main():
    if len(sys.argv) < 2:
        print(f"Usage: {sys.argv[0]} <serial_port>")
        sys.exit(1)

    port = sys.argv[1]
    ser = serial.Serial(port, timeout=0.1)
    time.sleep(0.5)

    # Drain welcome banner
    while ser.in_waiting:
        print(ser.readline().decode(errors="replace").strip())

    dispatch = {
        "move": cmd_move, "click": cmd_click, "scroll": cmd_scroll,
        "type": cmd_type, "key": cmd_key, "leds": cmd_leds,
    }

    print("RP2040 HID+CDC test shell. Type 'help' for commands.\n")

    while True:
        try:
            raw = input("> ").strip()
        except (EOFError, KeyboardInterrupt):
            break

        if not raw:
            continue
        if raw in ("quit", "exit"):
            break
        if raw == "help":
            print(__doc__)
            continue

        parts = raw.split(None, 1)
        cmd_name = parts[0].lower()
        cmd_args = parts[1] if len(parts) > 1 else ""

        handler = dispatch.get(cmd_name)
        if handler:
            handler(ser, cmd_args)
        else:
            # Pass raw line directly as a device command
            send_cmd(ser, raw)

    ser.close()
    print("Bye!")


if __name__ == "__main__":
    main()
