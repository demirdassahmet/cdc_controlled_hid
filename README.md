# RP2040 USB Composite: HID Mouse + HID Keyboard + CDC Serial

A TinyUSB-based firmware for the RP2040 that presents three USB interfaces to the host:

| Interface | Class | Description |
|-----------|-------|-------------|
| 0 + 1 | CDC ACM | Virtual serial port — receives commands |
| 2 | HID (Boot Mouse) | Moves the cursor, clicks, scrolls |
| 3 | HID (Boot Keyboard) | Sends keystrokes |

Mouse coordinates and all HID actions are driven by simple ASCII commands
sent over the CDC serial port.

## Building

```bash
# Set your Pico SDK path
export PICO_SDK_PATH=/path/to/pico-sdk

mkdir build && cd build
cmake ..
make -j$(nproc)
```

Flash the resulting `usb_hid_cdc.uf2` to the RP2040 in BOOTSEL mode.

## CDC Command Reference

Commands are newline-terminated (`\n`). Fields are space-separated decimal integers.

### Mouse — `M dx dy [buttons] [wheel]`

| Field | Range | Description |
|-------|-------|-------------|
| dx | –127 … +127 | Horizontal movement (positive = right) |
| dy | –127 … +127 | Vertical movement (positive = down) |
| buttons | 0–7 | Bitmask: bit 0 = left, bit 1 = right, bit 2 = middle |
| wheel | –127 … +127 | Scroll (positive = up) |

```
M 50 0          # move right 50px
M 0 0 1         # press left button
M 0 0 0         # release all buttons
M 0 0 0 -5      # scroll down 5 ticks
```

### Keyboard — `K modifier keycode [keycode …]`

| Field | Description |
|-------|-------------|
| modifier | HID modifier bitmask (1=LCtrl, 2=LShift, 4=LAlt, 8=LGUI, …) |
| keycode | HID usage ID (decimal), up to 6 keys |

```
K 0 4           # press 'a'
K 0 0           # release all
K 2 4           # Shift + a → 'A'
```

### LED Query — `L`

Returns the current keyboard LED state (Num/Caps/Scroll Lock).

## Host-Side Test Script

```bash
pip install pyserial
python host_test.py /dev/ttyACM0    # Linux
python host_test.py COM3            # Windows
```

Interactive commands: `move`, `click`, `scroll`, `type`, `key`, `leds`.

## Project Structure

```
├── CMakeLists.txt
├── host_test.py          # Python test utility
├── README.md
└── src/
    ├── tusb_config.h     # TinyUSB configuration
    ├── usb_descriptors.h # Interface/instance enums
    ├── usb_descriptors.c # Device, config, HID report, string descriptors
    └── main.c            # CDC parser + HID report logic
```
