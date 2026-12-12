# Ghost Hand

A USB mouse jiggler that moves like a real hand. ESP-IDF firmware for
ESP32-S2, ESP32-S3 and ESP32-P4 devkits that keeps a computer awake with no
software on the host. Instead of a fixed jiggle it plays short, human-like
cursor gestures at random intervals, cycling through several motion modes from
the BOOT button. Every gesture ends with zero net cursor movement, so the
cursor returns to where it started.

## Features

- **Seven modes**, cycled with the BOOT button: MICRO, DRIFT, FITTS, SCRIBBLE,
  BEZIER, RANDOM and OFF. A long press toggles OFF, and the selected mode is
  remembered across resets.
- **Human-like motion**: minimum-jerk velocity profiles, Fitts-style reach with
  overshoot and correction, slow windowed drift, hand tremor and occasional
  wheel ticks.
- **No drift**: every gesture ends with zero net cursor movement, and cursor
  movement the host has not collected yet is carried over, never dropped.
- **BIOS/UEFI friendly**: switches to the boot mouse report when the host asks
  for it.
- **Several chips**: ESP32-S2, ESP32-S3 and ESP32-P4, with button and LED
  defaults for Espressif's devkits; ESP-IDF 5.5 or later.
- **Configurable USB identity**: Espressif's development VID/PID with Bit & Pin
  strings by default, and an optional generic-mouse profile.
- **Status LED**: one dim colour per mode on the devkit's RGB LED.

## Supported chips

The firmware needs a chip with a USB OTG controller, so that it can act as a
USB device. ESP-IDF **5.5 or later** is required; CI builds every chip on
ESP-IDF 5.5, 6.0 and 6.1.

| Chip | USB | Status |
|------|-----|--------|
| **ESP32-S3** | Full-Speed OTG | Tested on hardware |
| **ESP32-S2** | Full-Speed OTG | Tested on hardware |
| **ESP32-P4** | High-Speed OTG | Tested on hardware |

ESP32, ESP32-C2, ESP32-C3, ESP32-C5, ESP32-C6, ESP32-C61 and ESP32-H2 cannot
work: they have no USB OTG controller (at most a USB-Serial-JTAG port, which
cannot present itself as a mouse). The build stops with an "is not compatible
with target" error for them. ESP32-H4 has USB OTG but is still a preview chip
in ESP-IDF and is not supported yet.

## Environment

Our development software:
- Ubuntu 26.04
- ESP-IDF v5.5.3 (any ESP-IDF 5.5 or later works)
- VS Code

Our development hardware:
- ESP32-S3-DevKitC-1 (or clone) with two USB connectors
- Two USB cables: one for flashing and the serial console, one for the mouse

Any devkit from [Supported chips](#supported-chips) works the same way; see
[Connecting the hardware](#connecting-the-hardware) for which port does what.

## Install ESP-IDF

### Easy way

Install and configure the ESP-IDF extension for Visual Studio Code.
Instructions are available here: https://github.com/espressif/vscode-esp-idf-extension.

### Hard way

For the latest instructions, refer to the official ESP-IDF documentation:
https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/get-started/linux-macos-setup.html

```
sudo apt install git wget flex bison gperf python3 python3-pip python3-venv cmake ninja-build ccache libffi-dev libssl-dev dfu-util libusb-1.0-0

mkdir -p ~/.espressif
cd ~/.espressif
git clone -b v5.5.3 --recursive https://github.com/espressif/esp-idf.git v5.5.3/esp-idf/

cd ~/.espressif/v5.5.3/esp-idf/
./install.sh esp32s2,esp32s3,esp32p4
```

## OS user configuration

For flashing firmware to the device, ESP-IDF requires read & write access to
the serial ports. To get it, add the current user to the `dialout` group.

```
sudo usermod -a -G dialout $USER
```

After changing group membership, restart the shell session or the computer to
apply the changes.

Check the output of the `groups` command to verify that the changes are
applied and the `dialout` group is present.

```
groups

# Output should be similar to this:
# ubuntu adm dialout cdrom sudo dip plugdev
```

## Building

The `idf.py` command-line tool provides a front-end for managing project
builds, deployment, debugging and more.

https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/tools/idf-py.html

```
# Get the source code
git clone https://github.com/bitandpin/ghost-hand.git
cd ghost-hand

# Prepare the build environment
. ~/.espressif/v5.5.3/esp-idf/export.sh

# Select the chip (the default is esp32s3; skip this step for it)
idf.py set-target esp32s3     # or esp32s2, esp32p4

# Full clean and build
idf.py fullclean
idf.py build
```

The defaults select one TinyUSB HID interface plus the button and LED pins of
the chip's Espressif devkits (see [Board pins](#board-pins)), so a fresh
checkout builds without `menuconfig`. Flash size is left at the ESP-IDF
default, which runs on every board; the firmware needs well under 1 MB.

The component manager downloads the dependencies pinned in `dependencies.lock`
(`espressif/esp_tinyusb` 3.0.1, `espressif/led_strip` 3.1.1) on the first
build. The top-level `CMakeLists.txt` limits the build to the `main` component
and its dependencies (`set(COMPONENTS main)`), so Wi-Fi and Bluetooth are left
out. The lock is recorded for ESP-IDF 5.5 and ESP32-S3; building another chip
or ESP-IDF version updates it locally (see [Contributing](#contributing)).

When you switch to another ESP-IDF version in the same checkout, start from a
clean state, or CMake stops with "does not match the source ... used to
generate cache" for the bootloader:

```
idf.py fullclean
rm -f sdkconfig
idf.py set-target esp32s3 build
```

## Connecting the hardware

Every supported devkit has (at least) two USB connectors with different roles:
one for flashing and the serial console, connected to the development
computer, and one native USB port that enumerates as the mouse, connected to
the computer whose cursor should move. Port names below are the ones used in
Espressif's user guides.

| Board | Flash and console | Mouse |
|-------|-------------------|-------|
| ESP32-S3-DevKitC-1, ESP32-S3-DevKitM-1 | "USB-to-UART Port" (CP2102N) | "ESP32-S3 USB Port" (GPIO19/20) |
| ESP32-S2-DevKitC-1 | "USB-to-UART Port" (CP2102N) | "ESP32-S2 USB Port" (GPIO19/20) |
| ESP32-S2-Saola-1, ESP32-S2-DevKitM-1 | the only USB port (CP2102N) | none on the board: wire a USB connector to GPIO19 (D−) and GPIO20 (D+) |
| ESP32-P4X-Function-EV-Board, ESP32-P4-Function-EV-Board v1.5 | "USB Serial/JTAG Port" | "USB 2.0 Type-C Port" (High-Speed OTG) |
| ESP32-P4-Function-EV-Board v1.4 | USB-to-UART Type-C port (CP2102N) | "USB 2.0 Type-C Port" (High-Speed OTG) |

Clone boards often use a CH343 or CH9102 bridge instead of the CP2102N; they
work the same way. Once the flash/console port is connected, a new serial port
appears, usually `/dev/ttyUSB0` (CP2102N) or `/dev/ttyACM0` (CH343,
USB-Serial-JTAG).

```
ls -l /dev/ttyUSB* /dev/ttyACM*
```

If no port appears, start the bootloader manually: hold `BOOT` and press
`RST` on the board. If the port is still not there, check the cable (some
cables are charge-only) or the hardware might be broken.

On ESP32-S2 and ESP32-S3 the firmware takes over the native USB port, so it
offers no serial port there. To flash over that port instead, enter the
bootloader with `BOOT` + `RST` first. On ESP32-P4 the mouse uses its own
High-Speed port, so the USB Serial/JTAG port keeps working for flashing and
the console.

## Firmware upload and monitoring

Once the hardware is connected and the serial port is visible, upload the
firmware and monitor its output. Set `PORT` to the port that appeared above
(`/dev/ttyUSB0` on Espressif's ESP32-S2/S3 boards).

```
PORT=/dev/ttyUSB0

# Flash firmware to the device
idf.py flash -p $PORT

# Monitor firmware output (exit with Ctrl+])
idf.py monitor -p $PORT
```

## All-in-one command

The following command fully cleans, builds, flashes and starts monitoring.

```
idf.py fullclean build flash monitor -p $PORT
```

## Verify on the host

With the USB port connected to a Linux host:

```
lsusb -d 303a:4004
lsusb -v -d 303a:4004
```

Expect the identity from [USB identity](#usb-identity), `bcdHID 1.10` and a
report descriptor length of 62 (76 with `CONFIG_GHOST_HID_VENDOR_FEATURE`). The
kernel creates a new mouse input device.

The serial console logs each mode change and each gesture:

```
I (1234) ghost-hand: Mode: FITTS
I (1734) ghost-hand: FITTS gesture, 611 ms
I (9876) ghost-hand: RANDOM -> DRIFT gesture, 1420 ms (4 left)
```

## Usage

### Modes

Modes run from simplest to most complex. A **short press** of `BOOT` cycles
them:

| Mode | Motion | Gesture length | Idle after |
|------|--------|----------------|------------|
| **MICRO** (default) | 1–3 px out-and-back jiggle, zero net movement | 40–80 ms | 30–90 s |
| **DRIFT** | slow low-frequency wander, starts and ends at home | 0.9–2.0 s | 30–90 s |
| **FITTS** | ballistic reach → overshoot → correction → dwell → return | 0.4–0.9 s | 30–90 s |
| **SCRIBBLE** | 4–8 waypoints, 3–7 segments, returns home | 0.7–1.6 s | 30–90 s |
| **BEZIER** | random quintic Bézier curve within 960×540 px, returns home | 0.8–1.4 s | 30–90 s |
| **RANDOM** | random mode per gesture, 3–5 gestures back to back | 40 ms–2.0 s each | 0.4–1.0 s between, then 30–90 s |
| **OFF** | no motion, LED dark | — | — |

A **long press** (≥ 800 ms, acted on at release) toggles between OFF and the
most recent active mode. The selected mode is saved two seconds after the
last button press and restored at boot.

Changing the mode takes effect almost immediately: any gesture in flight is
aborted and the cursor glides back to its origin along an eased path (at most
0.5 s), then the new mode starts after **500 ms**. This makes button cycling
usable as a live preview.

### Status LED

The on-board addressable RGB LED (WS2812) shows the active mode as one steady
colour. Every colour channel is capped at **16/255** so it stays dim, and OFF
leaves the LED dark.

| Mode | Colour | RGB |
|------|--------|-----|
| MICRO | green | 0, 16, 4 |
| DRIFT | cyan | 0, 10, 16 |
| FITTS | violet | 6, 3, 16 |
| SCRIBBLE | magenta | 16, 0, 11 |
| BEZIER | amber | 16, 9, 0 |
| RANDOM | white | 16, 16, 16 |
| OFF | dark | 0, 0, 0 |

### Board pins

The defaults follow Espressif's devkits and are set per chip:

| Chip | Mode button | RGB LED | Boards |
|------|-------------|---------|--------|
| ESP32-S3 | GPIO0 (BOOT) | GPIO48 and GPIO38 | DevKitC-1 v1.0 and DevKitM-1 use GPIO48, DevKitC-1 v1.1 uses GPIO38; both pins are driven so one build covers every revision |
| ESP32-S2 | GPIO0 (BOOT) | GPIO18 | Saola-1, DevKitM-1, DevKitC-1 |
| ESP32-P4 | GPIO35 (BOOT) | none | Espressif's P4 boards have no addressable LED |

All three are set in `idf.py menuconfig` → *Ghost Hand*
(`GHOST_BUTTON_GPIO`, `GHOST_LED_GPIO`, `GHOST_LED_GPIO_ALT`). Set an LED pin to
`-1` to disable it. Change them when a board wires the button or LED
elsewhere; on ESP32-S3 modules with octal flash/PSRAM, GPIO35–37 are taken by
the memory. At boot the firmware stops with an error if the button pin does
not exist on the chip, and skips an LED pin that is not a valid output or is
the button pin.

## Configuration

### USB identity

By default the board enumerates with the VID/PID esp_tinyusb uses for its own
HID-only devices and a Bit & Pin manufacturer string:

| Field | Default |
|-------|---------|
| VID / PID | `0x303a` / `0x4004` |
| `bcdDevice` | 1.00 |
| Manufacturer | `Bit & Pin` |
| Product | `Ghost Hand` |
| Serial number | none (`iSerialNumber 0`) |

All of these are set in `idf.py menuconfig` → *Ghost Hand* → *USB
identity* (`GHOST_USB_VID`, `GHOST_USB_PID`, `GHOST_USB_BCD_DEVICE`,
`GHOST_USB_MANUFACTURER`, `GHOST_USB_PRODUCT`, `GHOST_USB_SERIAL`). Strings are
limited to 31 characters, and an empty serial string means no serial number.
Only use a VID/PID you are entitled to use.

Two more values in the same menu exist for profiles that copy a real mouse:

| Option | Default | Meaning |
|--------|---------|---------|
| `GHOST_USB_EP0_SIZE_8` / `_16` / `_32` / `_64` | 64 | Control endpoint packet size (`bMaxPacketSize0`). Many simple mice report 8. Always 64 on ESP32-P4. |
| `GHOST_USB_REMOTE_WAKEUP` | off | Sets the remote wakeup bit in the configuration descriptor (`bmAttributes` `0xA0`), as most mice do. On its own it changes only the descriptor. |
| `GHOST_WAKE_HOST` | off | Wakes a sleeping host; needs `GHOST_USB_REMOTE_WAKEUP`. See below. |

With `GHOST_WAKE_HOST` on, the board signals remote wakeup five seconds after
the host suspends the bus, and again every five seconds until it resumes, then
starts a gesture straight away. It does this only while a motion mode is
active (not in OFF).

Whether the wakeup takes effect is the host's decision, exactly as for a real
mouse, and nothing needs to be changed there: the board follows the host's own
policy. Windows lets a mouse wake the computer by default, so there the board
does; Linux does not by default, so there it stays asleep. Where the host
allows it, a computer cannot stay asleep while the board is plugged in and
active, so the option is off by default and no profile turns it on.

The rest of the device is fixed:

| Field | Value |
|-------|-------|
| `bcdUSB` | 2.00 |
| Interface | HID, boot subclass, mouse protocol |
| `bcdHID` | 1.10 |
| Configuration | bus powered, 100 mA |
| Endpoint | `0x81` interrupt IN, 8 bytes, 10 ms (8 ms at High-Speed) |

The 62-byte HID report descriptor describes a plain mouse: 5 buttons, 12-bit
signed relative X and Y (−2047…2047) and an 8-bit wheel. Reports use the
matching 5-byte layout `[buttons][X low][X high | Y low][Y high][wheel]`.

Turning on `CONFIG_GHOST_HID_VENDOR_FEATURE` (USB identity menu) appends a
7-byte vendor-defined feature report, as some wireless mouse receivers have,
for a 76-byte descriptor. Hosts do not need it; it is off by default and only
meant for profiles that must match such a descriptor exactly.

If the host selects the **boot protocol** (some BIOS/UEFI setups do), the
firmware switches to the standard 3-byte boot mouse report `[buttons][X][Y]`
with 8-bit axes and no wheel.

### Identity profiles

A profile is a small sdkconfig defaults file that overrides the USB identity.
`profiles/generic-mouse.defaults` keeps the default `303A:4004` but makes the
board a plain no-name mouse: manufacturer `Generic`, product
`USB Optical Mouse`, bcdDevice 1.00 and no serial number.

`303A` is Espressif's vendor ID and `4004` is the product ID that Espressif's
TinyUSB component uses for a HID-only device. Both are meant for development:
a device you sell or ship needs a VID/PID of its own, for example a free PID
from Espressif's `usb-pids` repository or from pid.codes for open-source
projects. Only use a VID/PID you are entitled to use.

A profile is applied on top of the defaults when the project is configured,
so start from a clean build directory and name the chip:

```
idf.py fullclean
rm -f sdkconfig
idf.py -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;profiles/generic-mouse.defaults" set-target esp32s3 build
```

The profile stays in effect for later builds of that build directory. To go
back to the default identity, run `idf.py fullclean`, delete `sdkconfig` and
build without `-D SDKCONFIG_DEFAULTS`.

To make a profile of your own, plug the mouse into a Linux machine and let
`tools/make-profile.sh` read it. It is a plain shell script that needs nothing
installed and no root:

```
# List the connected mice
tools/make-profile.sh

# Write a profile for one of them
tools/make-profile.sh VID:PID -o profiles/my-mouse.defaults
```

When two connected devices share a VID:PID, give the port name from the list
(for example `1-3.2`) in place of VID:PID.

The script copies the vendor and product IDs, the release number and the three
strings, and sets the vendor feature report, the endpoint 0 packet size and
the remote wakeup bit to match the device. It then
compares the device with what the firmware presents and lists the differences
it finds: the HID report descriptor, the HID version and country code, the
number of interfaces and configurations, the endpoint's address, size and
polling interval, the bus speed, the endpoint 0 packet size, the power
attributes, and strings the firmware cannot carry (longer than 31 bytes or not
plain ASCII).

Two limits: the report descriptor is read as the kernel presents it, so the
script warns when a driver has rewritten it; and an ESP32-P4 board runs at
High-Speed, which no Full-Speed mouse matches.

To keep a profile out of git without touching the shared `.gitignore`, list it
in `.git/info/exclude`.

Apart from the optional vendor feature report, the report descriptor stays as
described above, because the firmware generates exactly that input report
layout.

**Known limit:** many wired mice are Low-Speed devices (1.5 Mbps). The ESP32
USB controllers cannot do Low-Speed, so the board always runs at Full-Speed,
12 Mbps (High-Speed, 480 Mbps, on ESP32-P4). The descriptors can match such a
mouse byte for byte, but the host still sees a different bus speed.

## Motion model

The goal is movement that looks like a hand on a mouse rather than a synthetic
pattern.

- **Minimum-jerk velocity profile.** Every phase uses the Flash–Hogan profile
  `u³(10 − 15u + 6u²)`: bell-shaped velocity with zero velocity and
  acceleration at both ends.
- **FITTS** follows the two-submovement model: a ballistic phase to 106–113 %
  of the target (overshoot), a corrective submovement back onto the target, a
  short dwell, then an eased return home.
- **DRIFT** sums two low-frequency sinusoids (X 12–45 px, Y 8–30 px,
  0.6–1.6 cycles) under a `sin²(πt)` window, so the cursor starts and ends at
  home.
- **SCRIBBLE** builds 4–8 waypoints, aiming for at least 12 px between them,
  and allocates time per segment length.
- **BEZIER** is a quintic curve with six control points: the first and last
  are home, the four inner ones are random. Time is warped through the
  minimum-jerk profile.
- **Hand tremor**: ±1 px of per-tick noise on DRIFT, FITTS, SCRIBBLE and BEZIER.
- **Wheel**: 10 % of those gestures also emit one wheel tick. Wheel ticks are
  not undone, so the page may scroll by one notch; the zero-net guarantee
  covers the cursor only.
- **No drift**: the firmware tracks how much movement the host has actually
  accepted. A report the host has not collected yet is carried over to the
  next tick instead of being dropped, and nothing new starts until the net
  movement is back at zero. While the host is suspended, gestures pause
  (and, with `GHOST_WAKE_HOST`, the board asks the host to wake).

Zero net movement is exact in the mouse's own counts. On screen the cursor
lands on its starting pixel when the host's pointer acceleration is off and
the gesture does not hit a screen edge; with acceleration on (the default on
Windows and macOS) it may end a few pixels away.

Reports are emitted every 10 ms (100 Hz). The interrupt endpoint is polled
every 10 ms at Full-Speed (ESP32-S2/S3) and every 8 ms at High-Speed
(ESP32-P4).

## Contributing

When contributing, apply these checks before committing.

### Code formatting

ESP-IDF provides tools and settings to automatically format the source code in
accordance with the "Espressif IoT Development Framework Style Guide".

```
# Prepare the ESP-IDF environment first, so pip installs into its virtualenv
. ~/.espressif/v5.5.3/esp-idf/export.sh

# Install astyle_py
pip install -U astyle_py==1.0.5

# Format the sources (format.sh is on the PATH after export.sh)
git ls-files '*.c' '*.cpp' '*.h' '*.hpp' | xargs format.sh
```

### Testing

1. Run the host unit tests. They need only CMake 3.20 or newer and GCC or
   Clang with C++20 support, no ESP-IDF and no board. They cover the gesture
   shapes, the HID report packing, lossless delivery under a busy endpoint,
   the eased return home and the button debounce, built with
   AddressSanitizer and UndefinedBehaviorSanitizer:

   ```
   cmake -S test/host -B test/host/build
   cmake --build test/host/build
   ctest --test-dir test/host/build --output-on-failure
   ```

2. Build every supported chip and make sure there are no errors or warnings:

   ```
   for t in esp32s2 esp32s3 esp32p4; do idf.py set-target $t build || break; done
   ```

3. Flash your board and watch the console:

   ```
   idf.py set-target esp32s3
   idf.py fullclean build flash monitor -p $PORT
   ```

4. Check the device on the host as described in
   [Verify on the host](#verify-on-the-host), and cycle through the modes.

Building other chips or ESP-IDF versions rewrites `dependencies.lock`; restore
it with `git checkout dependencies.lock` before committing unless the
dependencies were changed on purpose.

GitHub Actions (`.github/workflows/ci.yml`) runs on every push to `master` and
every pull request. It checks the format with ESP-IDF's `format.sh`, runs the
host unit tests with GCC and Clang, builds every chip on ESP-IDF 5.5, 6.0 and
6.1, and builds the generic-mouse profile and the optional identity settings
(vendor feature report, endpoint 0 size, remote wakeup, wake the host).

## Credits

Motion model references:

- T. Flash and N. Hogan, "The coordination of arm movements: an experimentally
  confirmed mathematical model", *Journal of Neuroscience*, 1985.
- P. M. Fitts, "The information capacity of the human motor system in
  controlling the amplitude of movement", *Journal of Experimental
  Psychology*, 1954.

Firmware components: [TinyUSB](https://github.com/hathach/tinyusb) (MIT),
[esp_tinyusb](https://components.espressif.com/components/espressif/esp_tinyusb)
and [led_strip](https://components.espressif.com/components/espressif/led_strip)
(Apache-2.0).

## License

MIT, see [LICENSE](LICENSE). Provided as is, without warranty; you are
responsible for how and where you use it.
