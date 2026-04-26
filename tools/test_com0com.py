#!/usr/bin/env python3
"""Discover and test a Pico Hardware COM0COM composite CDC device."""

from __future__ import annotations

import argparse
import os
import re
import sys
import threading
import time
from dataclasses import dataclass

try:
    import serial
    from serial.tools import list_ports
except ImportError as exc:  # pragma: no cover - host dependency message
    raise SystemExit("pyserial is required: python3 -m pip install pyserial") from exc


DEFAULT_VID = 0xCAFE
DEFAULT_PID = 0x4014
DEFAULT_ROUTE = (1, 0, 3, 2)
DEFAULT_STRESS_BYTES = 1024 * 1024
DEFAULT_STRESS_CHUNK = 4096


@dataclass(frozen=True)
class CdcPort:
    index: int
    device: str
    description: str
    interface: str
    kernel_interface: str
    serial_number: str
    location: str


def parse_route_map(value: str) -> tuple[int, ...]:
    route = tuple(int(part.strip()) for part in value.split(",") if part.strip())
    if len(route) not in (2, 4):
        raise argparse.ArgumentTypeError("route map must contain 2 or 4 comma-separated indexes")
    for index, peer in enumerate(route):
        if peer < 0 or peer >= len(route):
            raise argparse.ArgumentTypeError(f"route target {peer} for CDC{index} is out of range")
        if peer == index:
            raise argparse.ArgumentTypeError(f"CDC{index} cannot route to itself")
        if route[peer] != index:
            raise argparse.ArgumentTypeError(f"CDC{index} -> CDC{peer} is not symmetric")
    return route


def parse_manual_ports(values: list[str] | None) -> dict[int, str]:
    ports: dict[int, str] = {}
    if not values:
        return ports

    for value in values:
        if "=" not in value:
            raise SystemExit(f"Invalid --ports entry {value!r}; expected CDC0=/dev/ttyACM0")
        name, device = value.split("=", 1)
        match = re.fullmatch(r"CDC([0-3])", name.strip().upper())
        if not match:
            raise SystemExit(f"Invalid CDC name {name!r}; expected CDC0, CDC1, CDC2, or CDC3")
        ports[int(match.group(1))] = device.strip()
    return ports


def cdc_index_from_metadata(port) -> int | None:
    fields = [
        getattr(port, "interface", "") or "",
        getattr(port, "description", "") or "",
        getattr(port, "product", "") or "",
        getattr(port, "hwid", "") or "",
    ]
    text = " ".join(fields)
    match = re.search(r"\bCDC\s*([0-3])\b", text, flags=re.IGNORECASE)
    return int(match.group(1)) if match else None


def kernel_interface_from_metadata(port) -> int | None:
    fields = [
        getattr(port, "location", "") or "",
        getattr(port, "hwid", "") or "",
    ]
    text = " ".join(fields)
    match = re.search(r":1\.([0-9]+)\b", text)
    return int(match.group(1)) if match else None


def cdc_index_from_kernel_interface(port) -> int | None:
    interface_number = kernel_interface_from_metadata(port)
    if interface_number is None or interface_number % 2 != 0:
        return None
    index = interface_number // 2
    return index if 0 <= index <= 3 else None


def sort_key(port) -> tuple[str, str, str]:
    return (
        getattr(port, "serial_number", "") or "",
        getattr(port, "location", "") or "",
        getattr(port, "device", "") or "",
    )


def discover_ports(vid: int, pid: int, route: tuple[int, ...], manual: dict[int, str]) -> list[CdcPort]:
    discovered: dict[int, CdcPort] = {}
    all_ports = list(list_ports.comports())
    matching = [port for port in all_ports if port.vid == vid and port.pid == pid]

    for index, device in manual.items():
        discovered[index] = CdcPort(index, device, "manual", "manual", "manual", "", "")

    unassigned = []
    for port in sorted(matching, key=sort_key):
        index = cdc_index_from_metadata(port)
        if index is None:
            index = cdc_index_from_kernel_interface(port)
        if index is None or index in discovered:
            unassigned.append(port)
            continue
        discovered[index] = CdcPort(
            index,
            port.device,
            port.description or "",
            port.interface or "",
            kernel_interface_label(port),
            port.serial_number or "",
            port.location or "",
        )

    for port in sorted(unassigned, key=sort_key):
        for index in range(len(route)):
            if index not in discovered:
                discovered[index] = CdcPort(
                    index,
                    port.device,
                    port.description or "",
                    port.interface or "",
                    kernel_interface_label(port),
                    port.serial_number or "",
                    port.location or "",
                )
                break

    missing = [f"CDC{index}" for index in range(len(route)) if index not in discovered]
    if missing:
        print(f"Missing ports: {', '.join(missing)}", file=sys.stderr)
        print("Detected matching USB serial ports:", file=sys.stderr)
        for port in matching:
            print(f"  {port.device}: {port.description} [{port.hwid}]", file=sys.stderr)
        raise SystemExit(2)

    return [discovered[index] for index in range(len(route))]


def kernel_interface_label(port) -> str:
    interface_number = kernel_interface_from_metadata(port)
    if interface_number is None:
        return ""
    return f"1.{interface_number}"


def read_exact(ser: serial.Serial, expected_len: int, timeout_s: float) -> bytes:
    deadline = time.monotonic() + timeout_s
    received = bytearray()

    while len(received) < expected_len and time.monotonic() < deadline:
        chunk = ser.read(expected_len - len(received))
        if chunk:
            received.extend(chunk)

    return bytes(received)


def make_payload(source: int, peer: int, length: int) -> bytes:
    header = f"pico-com0com-stress CDC{source}->CDC{peer}\n".encode("ascii")
    if length <= len(header):
        return header[:length]

    body_len = length - len(header)
    body = bytes(((source * 17 + peer * 31 + offset) % 251) for offset in range(body_len))
    return header + body


def test_routes(ports: list[CdcPort], route: tuple[int, ...], baudrate: int, timeout_s: float) -> None:
    handles = [
        serial.Serial(port.device, baudrate=baudrate, timeout=0.05, write_timeout=timeout_s)
        for port in ports
    ]

    try:
        for handle in handles:
            handle.reset_input_buffer()
            handle.reset_output_buffer()

        for source, peer in enumerate(route):
            payload = (
                f"pico-com0com CDC{source}->CDC{peer} "
                f"{time.time_ns()} {os.urandom(16).hex()}\n"
            ).encode("ascii")

            handles[source].write(payload)
            handles[source].flush()
            received = read_exact(handles[peer], len(payload), timeout_s)
            if received != payload:
                raise AssertionError(
                    f"CDC{source} -> CDC{peer} failed: expected {payload!r}, got {received!r}"
                )

            for other, handle in enumerate(handles):
                if other in (source, peer):
                    continue
                stray = handle.read(1)
                if stray:
                    raise AssertionError(f"CDC{other} received unexpected data {stray!r}")

            print(f"PASS CDC{source} -> CDC{peer}: {len(payload)} bytes")
    finally:
        for handle in handles:
            handle.close()


def open_serial_ports(ports: list[CdcPort], baudrate: int, timeout_s: float) -> list[serial.Serial]:
    return [
        serial.Serial(port.device, baudrate=baudrate, timeout=0.05, write_timeout=timeout_s)
        for port in ports
    ]


def clear_serial_buffers(handles: list[serial.Serial]) -> None:
    for handle in handles:
        handle.reset_input_buffer()
        handle.reset_output_buffer()


def run_one_stress_transfer(
    handles: list[serial.Serial],
    source: int,
    peer: int,
    byte_count: int,
    chunk_size: int,
    timeout_s: float,
) -> float:
    payload = make_payload(source, peer, byte_count)
    received = bytearray()
    errors: list[BaseException] = []

    def reader() -> None:
        deadline = time.monotonic() + timeout_s
        try:
            while len(received) < byte_count and time.monotonic() < deadline:
                chunk = handles[peer].read(min(chunk_size, byte_count - len(received)))
                if chunk:
                    received.extend(chunk)
            if len(received) != byte_count:
                raise AssertionError(
                    f"CDC{peer} received {len(received)} of {byte_count} bytes from CDC{source}"
                )
        except BaseException as exc:
            errors.append(exc)

    def writer() -> None:
        view = memoryview(payload)
        try:
            for offset in range(0, byte_count, chunk_size):
                handles[source].write(view[offset:offset + chunk_size])
            handles[source].flush()
        except BaseException as exc:
            errors.append(exc)

    start = time.monotonic()
    reader_thread = threading.Thread(target=reader, name=f"read-cdc{peer}", daemon=True)
    writer_thread = threading.Thread(target=writer, name=f"write-cdc{source}", daemon=True)
    reader_thread.start()
    writer_thread.start()
    writer_thread.join(timeout_s)
    reader_thread.join(timeout_s)
    elapsed = time.monotonic() - start

    if writer_thread.is_alive() or reader_thread.is_alive():
        raise TimeoutError(f"CDC{source} -> CDC{peer} stress test timed out")
    if errors:
        raise errors[0]
    if bytes(received) != payload:
        mismatch_at = next(
            (index for index, (actual, expected) in enumerate(zip(received, payload)) if actual != expected),
            min(len(received), len(payload)),
        )
        raise AssertionError(f"CDC{source} -> CDC{peer} data mismatch at byte {mismatch_at}")

    return elapsed


def unique_pairs(route: tuple[int, ...]) -> list[tuple[int, int]]:
    pairs = []
    seen = set()
    for source, peer in enumerate(route):
        pair_key = tuple(sorted((source, peer)))
        if pair_key in seen:
            continue
        seen.add(pair_key)
        pairs.append((source, peer))
    return pairs


def stress_routes(
    ports: list[CdcPort],
    route: tuple[int, ...],
    baudrate: int,
    timeout_s: float,
    byte_count: int,
    chunk_size: int,
    full_duplex: bool,
) -> None:
    handles = open_serial_ports(ports, baudrate, timeout_s)
    try:
        clear_serial_buffers(handles)

        if full_duplex:
            for source, peer in unique_pairs(route):
                clear_serial_buffers(handles)
                payload_a = make_payload(source, peer, byte_count)
                payload_b = make_payload(peer, source, byte_count)
                received_a = bytearray()
                received_b = bytearray()
                errors: list[BaseException] = []

                def reader(handle: serial.Serial, received: bytearray, expected_len: int) -> None:
                    deadline = time.monotonic() + timeout_s
                    try:
                        while len(received) < expected_len and time.monotonic() < deadline:
                            chunk = handle.read(min(chunk_size, expected_len - len(received)))
                            if chunk:
                                received.extend(chunk)
                        if len(received) != expected_len:
                            raise AssertionError(f"received {len(received)} of {expected_len} bytes")
                    except BaseException as exc:
                        errors.append(exc)

                def writer(handle: serial.Serial, payload: bytes) -> None:
                    view = memoryview(payload)
                    try:
                        for offset in range(0, len(payload), chunk_size):
                            handle.write(view[offset:offset + chunk_size])
                        handle.flush()
                    except BaseException as exc:
                        errors.append(exc)

                threads = [
                    threading.Thread(target=reader, args=(handles[peer], received_a, byte_count), daemon=True),
                    threading.Thread(target=reader, args=(handles[source], received_b, byte_count), daemon=True),
                    threading.Thread(target=writer, args=(handles[source], payload_a), daemon=True),
                    threading.Thread(target=writer, args=(handles[peer], payload_b), daemon=True),
                ]
                start = time.monotonic()
                for thread in threads:
                    thread.start()
                for thread in threads:
                    thread.join(timeout_s)
                elapsed = time.monotonic() - start

                if any(thread.is_alive() for thread in threads):
                    raise TimeoutError(f"CDC{source} <-> CDC{peer} full-duplex stress test timed out")
                if errors:
                    raise errors[0]
                if bytes(received_a) != payload_a:
                    raise AssertionError(f"CDC{source} -> CDC{peer} full-duplex data mismatch")
                if bytes(received_b) != payload_b:
                    raise AssertionError(f"CDC{peer} -> CDC{source} full-duplex data mismatch")

                mib = (2 * byte_count) / (1024 * 1024)
                print(f"PASS CDC{source} <-> CDC{peer}: {2 * byte_count} bytes in {elapsed:.2f}s ({mib / elapsed:.2f} MiB/s)")
        else:
            for source, peer in enumerate(route):
                clear_serial_buffers(handles)
                elapsed = run_one_stress_transfer(handles, source, peer, byte_count, chunk_size, timeout_s)
                mib = byte_count / (1024 * 1024)
                print(f"PASS CDC{source} -> CDC{peer}: {byte_count} bytes in {elapsed:.2f}s ({mib / elapsed:.2f} MiB/s)")
    finally:
        for handle in handles:
            handle.close()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vid", type=lambda value: int(value, 0), default=DEFAULT_VID)
    parser.add_argument("--pid", type=lambda value: int(value, 0), default=DEFAULT_PID)
    parser.add_argument("--route-map", type=parse_route_map, default=DEFAULT_ROUTE)
    parser.add_argument("--ports", nargs="*", help="Manual mapping, e.g. CDC0=/dev/ttyACM0 CDC1=/dev/ttyACM1")
    parser.add_argument("--baudrate", type=int, default=115200)
    parser.add_argument("--timeout", type=float, default=10.0)
    parser.add_argument("--list-only", action="store_true", help="Only print discovered CDC mapping; do not open or test ports")
    parser.add_argument("--stress", action="store_true", help="Run large-transfer stress tests instead of the short smoke test")
    parser.add_argument("--stress-bytes", type=int, default=DEFAULT_STRESS_BYTES, help="Bytes to send per tested direction")
    parser.add_argument("--stress-chunk", type=int, default=DEFAULT_STRESS_CHUNK, help="Host write/read chunk size for stress mode")
    parser.add_argument("--full-duplex", action="store_true", help="In stress mode, test both directions of each pair at the same time")
    args = parser.parse_args()

    route = tuple(args.route_map)
    ports = discover_ports(args.vid, args.pid, route, parse_manual_ports(args.ports))

    print("Discovered Pico Hardware COM0COM ports:")
    for port in ports:
        print(
            f"  CDC{port.index} -> CDC{route[port.index]}: {port.device} "
            f"usb_if={port.kernel_interface or '?'} "
            f"interface={port.interface!r} serial={port.serial_number!r}"
        )

    if args.list_only:
        return 0

    if args.stress:
        stress_routes(
            ports,
            route,
            args.baudrate,
            args.timeout,
            args.stress_bytes,
            args.stress_chunk,
            args.full_duplex,
        )
    else:
        test_routes(ports, route, args.baudrate, args.timeout)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
