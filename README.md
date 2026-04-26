# Pico COM0COM

Pico COM0COM turns a Raspberry Pi Pico / RP2040 board into a small
hardware-backed null-modem adapter. The Pico appears to the host PC as multiple
USB CDC ACM serial ports, and the firmware routes bytes between paired ports:

```text
CDC0 <-> CDC1
CDC2 <-> CDC3
```

This gives you `com0com`-style virtual serial pairs without installing a custom
kernel driver. Modern Linux and Windows systems already include USB CDC serial
drivers, so the board enumerates as normal `/dev/ttyACM*` or `COMx` ports.

## Why This Exists

The classic [com0com project](https://com0com.sourceforge.net/) is a useful
Windows null-modem emulator, but it is a kernel-mode driver. The SourceForge
project page lists its last update as 2018-04-09, and using it still means
installing and trusting a driver on the host system.

Pico COM0COM moves the pairing logic into cheap external hardware instead:

- No custom host driver for normal USB CDC ACM usage.
- No kernel-mode virtual COM driver to install.
- Clear USB descriptors show which CDC ports are paired.
- Simple firmware: read from one CDC channel, buffer, and write to its peer.
- Easy to inspect, modify, and port to other TinyUSB-supported MCUs.

At the moment this repository targets Raspberry Pi Pico / RP2040. The design is
intentionally small, so porting to another MCU with TinyUSB device support should
mostly mean adapting the board/build setup and endpoint choices.

## Features

- One USB composite CDC ACM device with 2 or 4 serial ports.
- Default 4-port route: `CDC0 <-> CDC1`, `CDC2 <-> CDC3`.
- Compile-time route configuration, for example `CDC0 <-> CDC3`.
- Stable USB manufacturer/product/interface strings.
- Python smoke and stress test tool.
- Optional Linux udev rules for readable device names.

## Build

Configure the Pico SDK build in the usual way, then build:

```sh
cmake --build build
```

The generated UF2 is:

```text
build/pico_com0com.uf2
```

Flash it to the Pico using BOOTSEL drag-and-drop or your preferred Pico flashing
workflow.

## Configuration

The main firmware options live in [com0com_config.h](com0com_config.h).

Defaults:

```c
#define COM0COM_CDC_COUNT 4
#define COM0COM_ROUTE_CDC0 1
#define COM0COM_ROUTE_CDC1 0
#define COM0COM_ROUTE_CDC2 3
#define COM0COM_ROUTE_CDC3 2
```

That means:

```text
CDC0 <-> CDC1
CDC2 <-> CDC3
```

To build a different 4-port route with CMake:

```sh
cmake -S . -B build \
  -DCOM0COM_ROUTE_CDC0=3 \
  -DCOM0COM_ROUTE_CDC1=2 \
  -DCOM0COM_ROUTE_CDC2=1 \
  -DCOM0COM_ROUTE_CDC3=0
cmake --build build
```

That produces:

```text
CDC0 <-> CDC3
CDC1 <-> CDC2
```

## Test

Install pyserial:

```sh
python3 -m pip install pyserial
```

List discovered ports and pair mapping:

```sh
python3 tools/test_com0com.py --list-only
```

Run the smoke test:

```sh
python3 tools/test_com0com.py
```

Expected output includes one pass per direction:

```text
PASS CDC0 -> CDC1
PASS CDC1 -> CDC0
PASS CDC2 -> CDC3
PASS CDC3 -> CDC2
```

If auto-detection is not available on your OS, pass ports manually:

```sh
python3 tools/test_com0com.py --ports CDC0=/dev/ttyACM0 CDC1=/dev/ttyACM1 CDC2=/dev/ttyACM2 CDC3=/dev/ttyACM3
```

## Stress Testing

Run a large-transfer stress test:

```sh
python3 tools/test_com0com.py --stress --timeout 10
```

Run a bigger one-way test:

```sh
python3 tools/test_com0com.py --stress --stress-bytes 16777216 --timeout 30
```

Run full-duplex pair stress:

```sh
python3 tools/test_com0com.py --stress --full-duplex --timeout 30
```

How to read results:

- `PASS ... bytes in ... MiB/s` means no data loss or corruption was detected.
- `data mismatch` means actual corruption or data loss.
- `timeout` usually means backpressure: the host, USB stack, or peer reader did
  not keep up within the configured timeout.

## Limits And What To Expect

This device is full-speed USB CDC ACM on RP2040. It is good for serial-style
streaming, testing, and hardware-isolated virtual COM pairs, but it is not an
infinite-speed pipe.

Important practical limits:

- USB CDC `baudrate` is host line-coding metadata here; it does not set the real
  USB transfer speed.
- The firmware avoids intentional data drops when the peer cannot keep up.
  TinyUSB buffers and the firmware route buffer create backpressure instead.
- If the host writes a very large amount while the paired port is not being
  read, the writer can block or eventually time out. That is expected and is
  preferable to silent data loss.
- For best reliability, open and read the destination port while writing the
  source port.
- The default firmware route buffer is 512 bytes per CDC destination, and
  TinyUSB CDC RX/TX FIFOs are 256 bytes per CDC instance.
- Use the MiB/s printed by `--stress` as the practical throughput limit for your
  host, OS driver, USB hub, cable, and firmware configuration.

## Linux Port Names

Linux `dmesg` usually prints CDC control interface numbers instead of the USB
interface strings:

```text
cdc_acm 1-4.2:1.0: ttyACM0: USB ACM device
cdc_acm 1-4.2:1.2: ttyACM1: USB ACM device
cdc_acm 1-4.2:1.4: ttyACM2: USB ACM device
cdc_acm 1-4.2:1.6: ttyACM3: USB ACM device
```

For the default firmware:

```text
1.0 -> CDC0 -> CDC1
1.2 -> CDC1 -> CDC0
1.4 -> CDC2 -> CDC3
1.6 -> CDC3 -> CDC2
```

See [docs/linux-identification.md](docs/linux-identification.md) for more
detail and optional udev rules that create stable names like:

```text
/dev/pico-com0com-cdc0-pair-cdc1
```

## License

This project is licensed under the [MIT License](LICENSE).

## Acknowledgement

Code in this repo was co-designed with OpenAI Codex.
