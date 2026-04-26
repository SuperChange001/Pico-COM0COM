# Pico Hardware COM0COM

RP2040 firmware for a USB composite CDC ACM device that behaves like a
hardware-backed `com0com`: bytes written to one virtual serial port are routed
to its paired virtual serial port.

The default build exposes four zero-based CDC ports:

```text
CDC0 <-> CDC1
CDC2 <-> CDC3
```

## Build

```sh
cmake --build build
```

The generated UF2 is:

```text
build/pico_com0com.uf2
```

## Test

Install pyserial:

```sh
python3 -m pip install pyserial
```

List the discovered ports and mapping:

```sh
python3 tools/test_com0com.py --list-only
```

Run the smoke test:

```sh
python3 tools/test_com0com.py
```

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

## Limits And What To Expect

This device is full-speed USB CDC ACM on RP2040. It is good for serial-style
streaming, testing, and hardware-isolated virtual COM pairs, but it is not an
infinite-speed pipe.

Important practical limits:

- USB CDC `baudrate` is only host line-coding metadata here; it does not set the
  real USB transfer speed.
- The firmware deliberately avoids dropping data when the peer cannot keep up.
  Instead, TinyUSB buffers and the firmware route buffer create backpressure.
- If the host writes a very large amount while the paired port is not being
  read, the writer can block or eventually time out. That is expected and is
  preferable to silent data loss.
- For best reliability, open and read the destination port while writing the
  source port.
- The default firmware route buffer is 512 bytes per CDC destination, and
  TinyUSB CDC RX/TX FIFOs are 256 bytes per CDC instance.
- If the stress test reports a data mismatch, treat that as data loss or
  corruption. If it reports a timeout with no mismatch, the data path likely hit
  backpressure before the configured timeout.

Use the measured MiB/s printed by `--stress` as the real limit for your host,
USB hub, OS driver, and firmware configuration. Throughput can vary by Linux vs.
Windows, hub, cable, host load, and whether the test is one-way or full-duplex.

## Linux Port Names

See [docs/linux-identification.md](docs/linux-identification.md) for why Linux
logs `:1.0`, `:1.2`, `:1.4`, and `:1.6`, and for optional udev rules that create
stable names like `/dev/pico-com0com-cdc0-pair-cdc1`.

## Acknowledgement

Code in this repo was co-designed with OpenAI Codex.
