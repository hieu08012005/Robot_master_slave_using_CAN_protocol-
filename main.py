"""6-DOF Master/Slave controller. Python 3.10+, PyQt5, UART 115200 8N1.

Sections: wire protocols -> shared mailboxes -> I/O QThreads -> GUI -> entry point.
Only run() methods touch serial/camera/sockets. The GUI polls bounded mailboxes;
there is no unbounded queue of old motion commands or video frames.
"""
from __future__ import annotations

import argparse
from collections import deque
import ctypes
from dataclasses import dataclass
import ipaddress
import logging
from logging.handlers import RotatingFileHandler
import math
import os
from pathlib import Path
import secrets
import select
import socket
import struct
import sys
import threading
import time
import uuid
import zlib

import cv2
import numpy as np
import serial
from serial.tools import list_ports
from PyQt5.QtCore import Qt, QThread, QTimer, pyqtSignal, QSettings
from PyQt5.QtGui import QImage, QPixmap
from PyQt5.QtWidgets import (
    QApplication, QComboBox, QDoubleSpinBox, QFormLayout, QFrame, QGridLayout,
    QGroupBox, QHBoxLayout, QLabel, QLineEdit, QMainWindow, QMessageBox,
    QPushButton, QSlider, QSpinBox, QTextEdit, QVBoxLayout, QWidget,
)

BAUDRATE = 115200
DEFAULT_PORT = 15050             # UDP 5050 is commonly used by Windows CDPSvc
CONTROL_HZ = 50
WATCHDOG = 0.500
SERIAL_LIMIT = 256
ZERO = (0.0,) * 6
LOG = logging.getLogger("robot6dof")


# ------------------------- Wire protocols (pure functions) ------------------
def validate_angles(values) -> tuple[float, ...]:
    angles = tuple(float(v) for v in values)
    if len(angles) != 6 or not all(math.isfinite(v) and abs(v) <= 360 for v in angles):
        raise ValueError("Cần 6 góc hữu hạn trong khoảng -360..360 độ")
    return angles


def xor_checksum(payload: bytes) -> int:
    checksum = 0
    for byte in payload:
        checksum ^= byte
    return checksum


def encode_uart(kind: str, angles=ZERO) -> bytes:
    if kind not in {"DAT", "HB", "EMG"}:
        raise ValueError("TYPE UART không hợp lệ")
    values = validate_angles(angles)
    fields = [f"{v:.2f}" for v in values] if kind == "DAT" else ["0"] * 6
    payload = (kind + "," + ",".join(fields)).encode("ascii")
    return b"$" + payload + f"*{xor_checksum(payload):02X}\n".encode("ascii")


def decode_uart(line: bytes) -> tuple[str, tuple[float, ...]]:
    """Strict checksum and field validation; accept LF or CRLF terminator."""
    if len(line) > SERIAL_LIMIT or not line.endswith(b"\n"):
        raise ValueError("Khung UART quá dài hoặc thiếu LF")
    wire = line[:-1].removesuffix(b"\r")
    if not wire.startswith(b"$") or wire.count(b"*") != 1:
        raise ValueError("Thiếu ký hiệu $ / *")
    payload, checksum = wire[1:].split(b"*")
    if len(checksum) != 2 or any(c not in b"0123456789abcdefABCDEF" for c in checksum):
        raise ValueError("Checksum phải có 2 ký tự hex")
    if xor_checksum(payload) != int(checksum, 16):
        raise ValueError("Checksum UART sai")
    fields = payload.decode("ascii").split(",")
    if len(fields) != 7 or fields[0] not in {"DAT", "HB", "EMG"}:
        raise ValueError("Sai TYPE hoặc số lượng trường UART")
    return fields[0], validate_angles(fields[1:])


class UartFramer:
    """Bounded incremental parser; recover at the next '$' after corrupt bytes."""
    def __init__(self):
        self.buffer = bytearray()

    def feed(self, data: bytes):
        frames = []
        for byte in data:
            if byte == ord("$"):
                self.buffer.clear()
            if self.buffer or byte == ord("$"):
                self.buffer.append(byte)
                if len(self.buffer) > SERIAL_LIMIT:
                    self.buffer.clear()
                elif byte == 10:
                    frames.append(bytes(self.buffer))
                    self.buffer.clear()
        return frames


DAT, HB, EMG, PING, PONG = range(1, 6)
# Network byte order: magic, version, kind, session UUID, seq, Unix timestamp,
# echoed freshness challenge, then six float32 angles. Exactly 70 bytes.
CONTROL = struct.Struct("!4sBB16sQdQ6f")


@dataclass(frozen=True)
class Packet:
    kind: int
    session: bytes
    sequence: int
    timestamp: float
    nonce: int
    angles: tuple[float, ...]


def encode_control(kind, session, sequence, nonce=0, angles=ZERO) -> bytes:
    return CONTROL.pack(b"R6CT", 1, kind, session, sequence, time.time(), nonce,
                        *validate_angles(angles))


def decode_control(data: bytes) -> Packet:
    if len(data) != CONTROL.size:
        raise ValueError("Sai kích thước gói control")
    magic, version, kind, session, seq, stamp, nonce, *angles = CONTROL.unpack(data)
    if magic != b"R6CT" or version != 1 or kind not in {DAT, HB, EMG, PING, PONG}:
        raise ValueError("Sai magic / version / TYPE control")
    if not math.isfinite(stamp) or stamp <= 0:
        raise ValueError("Timestamp không hợp lệ")
    return Packet(kind, session, seq, stamp, nonce, validate_angles(angles))


VIDEO_HEADER = struct.Struct("!4sB16sIHHII")
CHUNK_BYTES = 1100                       # datagrams < typical VPN MTU
MAX_JPEG_BYTES = 256_000
FRAME_TTL = 0.200


def video_chunks(jpeg: bytes, session: bytes, frame_id: int):
    if not 0 < len(jpeg) <= MAX_JPEG_BYTES:
        raise ValueError("JPEG vượt giới hạn kích thước")
    count = math.ceil(len(jpeg) / CHUNK_BYTES)
    crc = zlib.crc32(jpeg)
    for index in range(count):
        header = VIDEO_HEADER.pack(b"R6VF", 1, session, frame_id, index, count, len(jpeg), crc)
        yield header + jpeg[index * CHUNK_BYTES:(index + 1) * CHUNK_BYTES]


class VideoAssembler:
    """At most 3 incomplete frames; duplicates/corruption/late frames are dropped."""
    def __init__(self):
        self.frames = {}
        self.last_frame = -1
        self.session = None

    def feed(self, data: bytes, expected_session: bytes, now: float) -> bytes | None:
        if len(data) <= VIDEO_HEADER.size or expected_session is None:
            return None
        magic, ver, session, frame, index, count, size, crc = VIDEO_HEADER.unpack_from(data)
        chunk = data[VIDEO_HEADER.size:]
        if (magic != b"R6VF" or ver != 1 or session != expected_session
                or not 0 < size <= MAX_JPEG_BYTES or count != math.ceil(size / CHUNK_BYTES)
                or index >= count or len(chunk) != min(CHUNK_BYTES, size - index * CHUNK_BYTES)):
            return None
        if self.session != session:
            self.frames.clear()
            self.last_frame = -1
            self.session = session
        for old_id in list(self.frames):
            if now - self.frames[old_id][0] > FRAME_TTL:
                del self.frames[old_id]
        if frame <= self.last_frame:
            return None
        if frame not in self.frames:
            if len(self.frames) >= 3:
                del self.frames[min(self.frames)]
            self.frames[frame] = (now, count, size, crc, {})
        _, original_count, original_size, original_crc, chunks = self.frames[frame]
        if (count, size, crc) != (original_count, original_size, original_crc):
            return None
        chunks[index] = chunk
        if len(chunks) != count:
            return None
        jpeg = b"".join(chunks[i] for i in range(count))
        del self.frames[frame]
        if len(jpeg) != size or zlib.crc32(jpeg) != crc:
            return None
        self.last_frame = frame
        self.frames = {k: v for k, v in self.frames.items() if k > frame}
        return jpeg


# ------------------------ Shared state and bounded mailboxes ----------------
class SharedState:
    """All changes affecting motion share one lock; I/O never waits for the GUI."""
    def __init__(self, mode: str):
        self.lock = threading.RLock()
        self.mode = mode
        self.angles = ZERO
        self.updated = 0.0
        self.revision = 0
        self.serial_online = False
        self.network_running = False
        self.peer_seen = 0.0
        self.peer_session = None
        self.armed = False
        self.estop = False
        self.reason = "Chưa khởi động mạng; robot đang dừng"
        self.limits = [(-180.0, 180.0)] * 6
        self.uart_bad = 0
        self.video_sequence = 0

    def next_video_frame(self) -> int:
        # Continue numbering when the camera stops/restarts within one session.
        with self.lock:
            self.video_sequence = (self.video_sequence + 1) & 0xFFFFFFFF
            return self.video_sequence

    def snapshot(self):
        with self.lock:
            return {
                "angles": self.angles, "updated": self.updated, "revision": self.revision,
                "serial_online": self.serial_online, "network_running": self.network_running,
                "peer_seen": self.peer_seen, "peer_session": self.peer_session,
                "armed": self.armed, "estop": self.estop, "reason": self.reason,
                "uart_bad": self.uart_bad,
            }

    def trip(self, reason: str, latch_master=False):
        with self.lock:
            self.armed = False
            if latch_master:
                self.estop = True
            changed = self.reason != reason
            self.reason = reason
            if changed:
                LOG.warning("STOP: %s", reason)

    def accept_angles(self, angles, now: float) -> bool:
        with self.lock:
            if any(not lo <= a <= hi for a, (lo, hi) in zip(angles, self.limits)):
                self.trip("Góc vượt giới hạn khớp", latch_master=self.mode == "Master")
                return False
            self.angles = tuple(angles)
            self.updated = now
            self.revision += 1
            return True

    def arm(self, now: float) -> tuple[bool, str]:
        with self.lock:
            if not self.serial_online or not self.network_running:
                return False, "Cần kết nối UART và khởi động mạng"
            if now - self.updated >= WATCHDOG or now - self.peer_seen >= WATCHDOG:
                return False, "Cần dữ liệu DAT và kết nối đối tác còn mới (<500 ms)"
            self.estop = False
            self.armed = self.mode == "Slave"
            self.reason = "Đã cho phép điều khiển"
            return True, self.reason

    def motion_allowed(self, now: float) -> bool:
        with self.lock:
            return (self.armed and self.serial_online and self.network_running
                    and now - self.updated < WATCHDOG and not self.estop)


class FrameMailbox:
    def __init__(self):
        self.lock = threading.Lock()
        self.value = None
        self.updated = 0.0

    def put(self, image: QImage):
        with self.lock:
            self.value = image
            self.updated = time.monotonic()

    def take(self):
        with self.lock:
            image, self.value = self.value, None
            return image, self.updated


def bgr_to_image(frame) -> QImage:
    rgb = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
    height, width, _ = rgb.shape
    return QImage(rgb.data, width, height, rgb.strides[0], QImage.Format_RGB888).copy()


def network_error_text(channel: str, operation: str, bind_ip: str, port: int, exc) -> str:
    message = f"Lỗi {channel} ({operation}, {bind_ip}:{port}): {exc}"
    code = getattr(exc, "winerror", None) or getattr(exc, "errno", None)
    if code in {13, 10013, 10048, 98}:
        message += (f". Cổng có thể đang bị dịch vụ/app khác chiếm hoặc Windows chặn. "
                    f"Đặt cùng Port khác trên hai máy (ví dụ {DEFAULT_PORT}); "
                    "video dùng Port+1. Không cần dừng dịch vụ Windows.")
    return message


# ----------------------------- I/O QThreads --------------------------------
class IoThread(QThread):
    message = pyqtSignal(str)

    def __init__(self):
        super().__init__()
        self.stop_event = threading.Event()

    def stop(self):
        self.stop_event.set()


class PortScanner(IoThread):
    ports = pyqtSignal(object)

    def run(self):
        try:
            self.ports.emit([(p.device, p.description) for p in list_ports.comports()])
        except Exception as exc:
            self.message.emit(f"Không quét được COM: {exc}")


class SimulatedUart:
    """Local-test MCU adapter. SerialThread still uses the real UART codec/parser.

    Master generates DAT at 50 Hz; Slave validates/captures written DAT/EMG.
    No operating-system COM device is ever opened by this adapter.
    """
    in_waiting = 0

    def __init__(self, mode: str):
        self.mode = mode
        self.started = time.monotonic()
        self.next_read = self.started
        self.lock = threading.Lock()
        self.dat_count = self.emg_count = 0
        self.received_count = 0
        self.last_frame = b""
        self.last_received = b""

    def reset_input_buffer(self):
        pass

    def read(self, _size: int) -> bytes:
        now = time.monotonic()
        if self.mode == "Master" and now >= self.next_read:
            elapsed = now - self.started
            angles = [30 * math.sin(elapsed * 0.65 + i * 0.4) for i in range(6)]
            self.next_read = now + 1 / CONTROL_HZ
            frame = encode_uart("DAT", angles)
            with self.lock:
                self.received_count += 1
                self.last_received = frame
            return frame
        time.sleep(0.005)
        return b""

    def write(self, frame: bytes) -> int:
        kind, _angles = decode_uart(frame)
        with self.lock:
            self.last_frame = frame
            self.dat_count += kind == "DAT"
            self.emg_count += kind == "EMG"
        return len(frame)

    def snapshot(self):
        with self.lock:
            return {"dat_tx": self.dat_count, "emg_tx": self.emg_count, "wire_tx": self.last_frame,
                    "dat_rx": self.received_count, "wire_rx": self.last_received}

    def close(self):
        pass


class SerialThread(IoThread):
    connection = pyqtSignal(bool)

    def __init__(self, port: str, state: SharedState):
        super().__init__()
        self.port, self.state = port, state
        self.simulator = None

    def run(self):
        uart = None
        parser = UartFramer()
        last_revision, next_emg, next_hb, last_bad_log = -1, 0.0, 0.0, 0.0
        try:
            if self.port == "SIMULATED":
                self.simulator = SimulatedUart(self.state.mode)
                uart = self.simulator
            else:
                uart = serial.serial_for_url(self.port, baudrate=BAUDRATE, timeout=0.01,
                                             write_timeout=0.05)
            uart.reset_input_buffer()
            with self.state.lock:
                self.state.serial_online = True
                self.state.updated = 0.0
            self.connection.emit(True)
            self.message.emit(f"UART {self.port}: 115200 / 8N1")
            while not self.stop_event.is_set():
                now = time.monotonic()
                if self.state.mode == "Slave":
                    snap = self.state.snapshot()
                    if snap["armed"] and now - snap["updated"] >= WATCHDOG:
                        self.state.trip("Watchdog: mất DAT quá 500 ms")
                    if self.state.motion_allowed(now):
                        if snap["revision"] != last_revision:
                            # Re-check immediately before writing; keep only the latest DAT.
                            with self.state.lock:
                                if self.state.motion_allowed(time.monotonic()):
                                    command = encode_uart("DAT", self.state.angles)
                                    last_revision = self.state.revision
                                else:
                                    command = encode_uart("EMG")
                            uart.write(command)
                    elif now >= next_emg:
                        uart.write(encode_uart("EMG"))
                        next_emg = now + 0.1
                if now >= next_hb:
                    # HB carries no motion permission. Firmware must never clear EMG on HB.
                    if self.state.mode == "Master" or self.state.motion_allowed(now):
                        uart.write(encode_uart("HB"))
                    next_hb = now + 0.2
                data = uart.read(min(max(uart.in_waiting, 1), 4096))
                for line in parser.feed(data):
                    try:
                        kind, angles = decode_uart(line)
                    except (ValueError, UnicodeError):
                        with self.state.lock:
                            self.state.uart_bad += 1
                        if now - last_bad_log > 1:
                            self.message.emit("Bỏ khung UART sai checksum/định dạng/giới hạn")
                            last_bad_log = now
                        continue
                    if kind == "EMG":
                        self.state.trip("MCU yêu cầu E-stop", latch_master=True)
                    elif kind == "DAT" and self.state.mode == "Master":
                        self.state.accept_angles(angles, time.monotonic())
        except (serial.SerialException, OSError, ValueError) as exc:
            LOG.exception("Serial error")
            self.message.emit(f"Lỗi UART: {exc}")
        finally:
            with self.state.lock:
                self.state.serial_online = False
                self.state.updated = 0.0
            self.state.trip("UART đã ngắt")
            if uart is not None:
                try:
                    if self.state.mode == "Slave":
                        uart.write(encode_uart("EMG"))
                    uart.close()
                except (serial.SerialException, OSError):
                    LOG.exception("Serial close error")
            self.connection.emit(False)


class NetworkThread(IoThread):
    ready = pyqtSignal()
    metrics = pyqtSignal(float, float, int)    # RTT ms (-1 unknown), DAT Hz, drops

    def __init__(self, state: SharedState, target: str, port: int, bind_ip="0.0.0.0"):
        super().__init__()
        self.state, self.target, self.port, self.bind_ip = state, target, port, bind_ip
        self.session = uuid.uuid4().bytes
        self.sequence = 0
        self.peer_session = None
        self.peer_sequence = -1
        self.challenges = {}
        self.echo_nonce = 0
        self.echo_updated = 0.0
        self.rtt = -1.0
        self.dropped = 0
        self.rate_times = deque()
        self.sock = None
        self.test_drop_packets = threading.Event()

    def send(self, kind, nonce=0, angles=ZERO):
        if self.test_drop_packets.is_set():
            return False                # local-test link outage, including EMG/HB/PING
        self.sequence += 1
        self.sock.sendto(encode_control(kind, self.session, self.sequence, nonce, angles),
                         (self.target, self.port))
        return True

    def receive(self, wire: bytes, address, now: float):
        if self.test_drop_packets.is_set():
            return
        if address != (self.target, self.port):
            self.dropped += 1
            return
        try:
            packet = decode_control(wire)
        except (ValueError, struct.error):
            self.dropped += 1
            return
        if self.peer_session != packet.session:
            if self.peer_session is not None:
                self.state.trip("Đối tác khởi động lại; cần cho phép chạy lại",
                                latch_master=self.state.mode == "Master")
            self.peer_session, self.peer_sequence = packet.session, -1
            self.echo_nonce, self.echo_updated = 0, 0.0
            with self.state.lock:
                self.state.peer_session = packet.session
                if self.state.mode == "Slave":
                    self.state.updated = 0.0
        if packet.sequence <= self.peer_sequence:
            self.dropped += 1
            return
        self.peer_sequence = packet.sequence
        with self.state.lock:
            self.state.peer_seen = now
        if packet.kind == PING:
            self.echo_nonce, self.echo_updated = packet.nonce, now
            self.send(PONG, packet.nonce)
        elif packet.kind == PONG:
            sent = self.challenges.get(packet.nonce)
            if sent is not None:
                self.rtt = (now - sent) * 1000
        elif packet.kind == EMG:
            self.state.trip("Đối tác yêu cầu E-stop", latch_master=self.state.mode == "Master")
        elif packet.kind == DAT and self.state.mode == "Slave":
            issued = self.challenges.get(packet.nonce)
            # No clock synchronization needed: age is measured on the Slave clock.
            if issued is None or now - issued >= WATCHDOG:
                self.dropped += 1
                return
            if self.state.accept_angles(packet.angles, now):
                self.rate_times.append(now)

    def run(self):
        next_send = next_ping = next_metric = next_emg = time.monotonic()
        timer_active = False
        bound = False
        operation, failure_reason = "tạo socket", None
        try:
            if sys.platform == "win32":
                # Avoid the default ~15.6ms sleep granularity at a 20ms cadence.
                timer_active = ctypes.windll.winmm.timeBeginPeriod(1) == 0
            self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 16_384)
            operation = "bind UDP"
            self.sock.bind((self.bind_ip, self.port))
            bound = True
            self.sock.setblocking(False)
            with self.state.lock:
                self.state.network_running = True
                self.state.updated = 0.0
                self.state.peer_seen = 0.0
            self.message.emit(f"UDP control :{self.port} → {self.target}:{self.port} / 50 Hz")
            self.ready.emit()
            operation = "nhận/gửi UDP"
            while not self.stop_event.is_set():
                now = time.monotonic()
                self.challenges = {n: t for n, t in self.challenges.items() if now - t < WATCHDOG}
                # Bounded drain: newest sequence wins; video never shares this socket.
                for _ in range(128):
                    try:
                        wire, address = self.sock.recvfrom(2048)
                    except BlockingIOError:
                        break
                    except ConnectionResetError:
                        break                        # Windows UDP ICMP unreachable
                    self.receive(wire, address, time.monotonic())
                now = time.monotonic()
                if now >= next_ping:
                    nonce = secrets.randbits(64)
                    self.challenges[nonce] = now
                    self.send(PING, nonce)
                    next_ping = now + 0.1
                snap = self.state.snapshot()
                if self.state.mode == "Slave":
                    if now - snap["updated"] >= WATCHDOG:
                        self.state.trip("Watchdog: mất DAT quá 500 ms")
                    if now >= next_send:
                        self.send(HB)
                elif now >= next_send:
                    fresh = (snap["serial_online"] and now - snap["updated"] < WATCHDOG
                             and not snap["estop"] and now - self.echo_updated < WATCHDOG)
                    if fresh:
                        if self.send(DAT, self.echo_nonce, snap["angles"]):
                            self.rate_times.append(now)
                    else:
                        self.send(HB)
                        if now >= next_emg:
                            self.send(EMG)
                            next_emg = now + 0.1
                if now >= next_send:
                    # Do not burst old commands after a scheduling delay.
                    next_send += 1 / CONTROL_HZ
                    if next_send <= now:
                        next_send = now + 1 / CONTROL_HZ
                if now >= next_metric:
                    while self.rate_times and now - self.rate_times[0] >= 1:
                        self.rate_times.popleft()
                    rtt = self.rtt if now - snap["peer_seen"] < WATCHDOG else -1.0
                    self.metrics.emit(rtt, float(len(self.rate_times)), self.dropped)
                    next_metric = now + 1
                timeout = max(0.0, min(0.01, next_send - time.monotonic()))
                select.select([self.sock], [], [], timeout)
        except (OSError, ValueError) as exc:
            failure_reason = network_error_text("UDP control", operation, self.bind_ip, self.port, exc)
            LOG.exception("Network error at %s:%s (%s)", self.bind_ip, self.port, operation)
            self.message.emit(failure_reason)
        finally:
            self.state.trip(failure_reason or "Mạng đã dừng")
            with self.state.lock:
                self.state.network_running = False
                self.state.updated = 0.0
                self.state.peer_seen = 0.0
                self.state.peer_session = None
            if self.sock:
                try:
                    if self.state.mode == "Master" and bound:
                        for _ in range(3):
                            self.send(EMG)
                except OSError:
                    pass
                self.sock.close()
            if timer_active:
                ctypes.windll.winmm.timeEndPeriod(1)


class VideoReceiveThread(IoThread):
    def __init__(self, state: SharedState, mailbox: FrameMailbox, target: str, port: int,
                 bind_ip="0.0.0.0"):
        super().__init__()
        self.state, self.mailbox, self.target, self.port = state, mailbox, target, port
        self.bind_ip = bind_ip

    def run(self):
        sock = None
        assembler = VideoAssembler()
        operation = "bind video UDP"
        try:
            sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            sock.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 512_000)
            sock.bind((self.bind_ip, self.port))
            sock.setblocking(False)
            self.message.emit(f"Video UDP đang nghe :{self.port}")
            operation = "nhận/giải mã video"
            while not self.stop_event.is_set():
                if not select.select([sock], [], [], 0.02)[0]:
                    continue
                newest = None
                for _ in range(512):
                    try:
                        data, address = sock.recvfrom(2048)
                    except (BlockingIOError, ConnectionResetError):
                        break
                    if address != (self.target, self.port):
                        continue
                    snap = self.state.snapshot()
                    if time.monotonic() - snap["peer_seen"] >= WATCHDOG:
                        continue
                    jpeg = assembler.feed(data, snap["peer_session"], time.monotonic())
                    if jpeg is not None:
                        newest = jpeg
                if newest is not None:
                    frame = cv2.imdecode(np.frombuffer(newest, dtype=np.uint8), cv2.IMREAD_COLOR)
                    if frame is not None:
                        self.mailbox.put(bgr_to_image(frame))
        except (OSError, cv2.error, ValueError) as exc:
            LOG.exception("Video receive error")
            self.message.emit(network_error_text("video", operation, self.bind_ip, self.port, exc))
        finally:
            if sock:
                sock.close()


class CameraThread(IoThread):
    def __init__(self, state, mailbox, target, port, session, camera_id, quality, fps, width,
                 bind_ip="0.0.0.0"):
        super().__init__()
        self.state, self.mailbox, self.target, self.port = state, mailbox, target, port
        self.session, self.camera_id = session, camera_id
        self.quality, self.fps, self.width = quality, fps, width
        self.bind_ip = bind_ip

    def test_frame(self, now):
        frame = np.full((self.width * 3 // 4, self.width, 3), (38, 24, 12), dtype=np.uint8)
        x = int(self.width * (0.5 + 0.35 * math.sin(now)))
        cv2.circle(frame, (x, frame.shape[0] // 2), max(12, self.width // 12), (220, 200, 30), -1)
        cv2.putText(frame, "SLAVE - LOCAL TEST", (12, 30), cv2.FONT_HERSHEY_SIMPLEX,
                    self.width / 800, (255, 255, 255), 1, cv2.LINE_AA)
        cv2.putText(frame, time.strftime("%H:%M:%S"), (12, frame.shape[0] - 20),
                    cv2.FONT_HERSHEY_SIMPLEX, self.width / 800, (255, 255, 255), 1, cv2.LINE_AA)
        return frame

    def run(self):
        cap = sock = None
        operation = "mở camera"
        try:
            # DirectShow tends to be predictable for Windows USB webcams.
            if self.camera_id != -1:
                backend = cv2.CAP_DSHOW if sys.platform == "win32" else cv2.CAP_ANY
                cap = cv2.VideoCapture(self.camera_id, backend)
                if not cap.isOpened():
                    raise RuntimeError(f"Không mở được camera {self.camera_id}")
                cap.set(cv2.CAP_PROP_FRAME_WIDTH, self.width)
                cap.set(cv2.CAP_PROP_FRAME_HEIGHT, self.width * 3 // 4)
                cap.set(cv2.CAP_PROP_FPS, self.fps)
                cap.set(cv2.CAP_PROP_BUFFERSIZE, 1)
            sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            operation = "bind video UDP"
            sock.bind((self.bind_ip, self.port))
            sock.setblocking(False)
            self.message.emit(f"Camera {self.camera_id}: JPEG {self.quality}% / {self.fps} FPS")
            operation = "capture/gửi video"
            failures = 0
            while not self.stop_event.is_set():
                started = time.monotonic()
                ok, frame = cap.read() if cap is not None else (True, self.test_frame(started))
                if not ok:
                    failures += 1
                    if failures >= 10:
                        raise RuntimeError("Camera không trả về khung hình")
                    self.stop_event.wait(0.05)
                    continue
                failures = 0
                if frame.shape[1] > self.width:
                    height = round(frame.shape[0] * self.width / frame.shape[1])
                    frame = cv2.resize(frame, (self.width, height))
                self.mailbox.put(bgr_to_image(frame))
                snap = self.state.snapshot()
                if snap["network_running"] and started - snap["peer_seen"] < WATCHDOG:
                    encoded, jpeg = cv2.imencode(".jpg", frame, [cv2.IMWRITE_JPEG_QUALITY, self.quality])
                    if encoded and len(jpeg) <= MAX_JPEG_BYTES:
                        frame_id = self.state.next_video_frame()
                        for chunk in video_chunks(jpeg.tobytes(), self.session, frame_id):
                            if self.stop_event.is_set():
                                break
                            try:
                                sock.sendto(chunk, (self.target, self.port))
                            except (BlockingIOError, ConnectionResetError):
                                break                # discard frame; never queue video
                self.stop_event.wait(max(0, 1 / self.fps - (time.monotonic() - started)))
        except (OSError, RuntimeError, cv2.error, ValueError) as exc:
            LOG.exception("Camera error")
            self.message.emit(network_error_text("camera", operation, self.bind_ip, self.port, exc))
        finally:
            if cap:
                cap.release()
            if sock:
                sock.close()


# --------------------------------- GUI -------------------------------------
class MainWindow(QMainWindow):
    def __init__(self, local_test: str | None = None, port: int | None = None):
        super().__init__()
        self.local_test = local_test.title() if local_test else None
        self.bind_ip = {"Master": "127.0.0.1", "Slave": "127.0.0.2"}.get(self.local_test, "0.0.0.0")
        self.setWindowTitle("Robot 6-DOF • " + (f"TEST LOCAL / {self.local_test}" if self.local_test
                                               else "Master / Slave"))
        self.resize(1140, 850)
        self.settings = QSettings("Robot6DOF", "Controller")
        if self.local_test:
            self.settings.beginGroup(f"LocalTest/{self.local_test}")
        self.state = SharedState("Master")
        self.frames = FrameMailbox()
        self.serial_worker = self.network_worker = self.video_worker = self.camera_worker = None
        self.scan_worker = None
        self.closing = False
        self.exit_code = 0
        self.frame_time = 0.0
        self.last_image = None
        self.frame_count = 0
        self.fps_started = time.monotonic()
        self._build_ui()
        self._load_settings()
        if self.local_test:
            self.mode_combo.setCurrentIndex(1 if self.local_test == "Slave" else 0)
            self.target_edit.setText("127.0.0.2" if self.local_test == "Master" else "127.0.0.1")
            self.port_spin.setValue(DEFAULT_PORT)
            self.camera_combo.setCurrentIndex(self.camera_combo.findData(-1))
            self.set_ports([])
            self.lock_configuration()
        if port is not None:
            self.port_spin.setValue(port)
        self.timer = QTimer(self)
        self.timer.timeout.connect(self.refresh)
        self.timer.start(33)
        QTimer.singleShot(0, self.start_local_test if self.local_test else self.scan_ports)

    def _build_ui(self):
        central = QWidget()
        self.setCentralWidget(central)
        root = QVBoxLayout(central)
        title = QLabel("ROBOT 6-DOF   /   MASTER — SLAVE")
        title.setStyleSheet("font-size:24px; font-weight:700; color:#67e8f9; padding:8px")
        root.addWidget(title)
        self.local_group = QGroupBox("TEST LOCAL • UART giả lập, không kết nối MCU")
        local_layout = QVBoxLayout(self.local_group)
        local_top = QHBoxLayout()
        local_info = QLabel(f"Chỉ trên laptop này • Bind IP {self.bind_ip} • "
                            "Góc tự thay đổi • Dữ liệu đi qua UDP và UART codec thật")
        local_info.setWordWrap(True)
        local_top.addWidget(local_info, 1)
        self.local_pause_button = QPushButton("Ngắt UDP để test watchdog")
        self.local_pause_button.clicked.connect(self.toggle_test_link)
        self.local_pause_button.setVisible(self.local_test == "Master")
        local_top.addWidget(self.local_pause_button)
        local_layout.addLayout(local_top)
        self.sim_uart_label = QLabel("UART giả lập đang khởi động…")
        self.sim_uart_label.setWordWrap(True)
        local_layout.addWidget(self.sim_uart_label)
        self.local_group.setVisible(bool(self.local_test))
        root.addWidget(self.local_group)
        header = QHBoxLayout()
        self.mode_combo = QComboBox()
        self.mode_combo.addItems(["Mode Master", "Mode Slave"])
        self.mode_combo.currentIndexChanged.connect(self.change_mode)
        header.addWidget(self.mode_combo)
        self.status = QLabel("● DISCONNECTED")
        header.addWidget(self.status, 1)
        self.arm_button = QPushButton("Cho phép chạy / Reset E-stop")
        self.arm_button.clicked.connect(self.arm_robot)
        header.addWidget(self.arm_button)
        emergency = QPushButton("DỪNG KHẨN CẤP")
        emergency.setStyleSheet("background:#b91c1c; color:white; font-weight:bold; padding:12px")
        emergency.clicked.connect(lambda: self.state.trip("Người vận hành nhấn E-stop", True))
        header.addWidget(emergency)
        root.addLayout(header)
        connections = QHBoxLayout()
        uart_box = QGroupBox("UART • 115200 baud / 8N1")
        uart_layout = QHBoxLayout(uart_box)
        self.com_combo = QComboBox()
        self.com_combo.setMinimumWidth(200)
        self.scan_button = QPushButton("Quét COM")
        self.scan_button.clicked.connect(self.scan_ports)
        self.serial_button = QPushButton("Connect")
        self.serial_button.clicked.connect(self.toggle_serial)
        for widget in [self.com_combo, self.scan_button, self.serial_button]:
            uart_layout.addWidget(widget)
        self.serial_label = QLabel("● OFF")
        uart_layout.addWidget(self.serial_label)
        connections.addWidget(uart_box)
        net_box = QGroupBox("Mạng • IP Tailscale của máy đối tác")
        net_layout = QHBoxLayout(net_box)
        self.target_edit = QLineEdit()
        self.target_edit.setPlaceholderText("100.x.y.z")
        self.port_spin = QSpinBox()
        self.port_spin.setRange(1024, 65534)
        self.port_spin.setValue(DEFAULT_PORT)
        self.network_button = QPushButton("Start Network")
        self.network_button.clicked.connect(self.toggle_network)
        for widget in [self.target_edit, QLabel("Port"), self.port_spin, self.network_button]:
            net_layout.addWidget(widget)
        connections.addWidget(net_box)
        root.addLayout(connections)
        middle = QHBoxLayout()
        joints_box = QGroupBox("Góc nhận từ MCU Master")
        self.joints_box = joints_box
        joint_layout = QGridLayout(joints_box)
        self.joint_sliders, self.joint_labels, self.limit_spins = [], [], []
        joint_layout.addWidget(QLabel("Khớp / góc (°)"), 0, 0, 1, 2)
        joint_layout.addWidget(QLabel("Min (°)"), 0, 2)
        joint_layout.addWidget(QLabel("Max (°)"), 0, 3)
        for i in range(6):
            label = QLabel(f"J{i+1}   +0.00°")
            slider = QSlider(Qt.Horizontal)
            slider.setRange(-36000, 36000)
            slider.setEnabled(False)          # indicators; no manual motion injection
            minimum, maximum = QDoubleSpinBox(), QDoubleSpinBox()
            for spin, value in [(minimum, -180), (maximum, 180)]:
                spin.setRange(-360, 360)
                spin.setDecimals(1)
                spin.setValue(value)
            joint_layout.addWidget(label, i*2+1, 0, 1, 2)
            joint_layout.addWidget(slider, i*2+2, 0, 1, 2)
            joint_layout.addWidget(minimum, i*2+1, 2)
            joint_layout.addWidget(maximum, i*2+1, 3)
            self.joint_labels.append(label)
            self.joint_sliders.append(slider)
            self.limit_spins.append((minimum, maximum))
        joint_layout.setRowStretch(13, 1)
        middle.addWidget(joints_box, 2)
        video_box = QGroupBox("Video • webcam Slave → Master")
        video_layout = QVBoxLayout(video_box)
        self.video_label = QLabel("Chưa có video\nKhởi động mạng trên cả hai máy")
        self.video_label.setAlignment(Qt.AlignCenter)
        self.video_label.setMinimumSize(460, 300)
        self.video_label.setFrameShape(QFrame.StyledPanel)
        self.video_label.setStyleSheet("background:#080f1e; color:#94a3b8; font-size:16px")
        video_layout.addWidget(self.video_label, 1)
        self.camera_box = QWidget()
        camera_layout = QHBoxLayout(self.camera_box)
        camera_layout.setContentsMargins(0, 0, 0, 0)
        self.camera_combo = QComboBox()
        if self.local_test:
            self.camera_combo.addItem("Ảnh test", -1)
        for i in range(10):
            self.camera_combo.addItem(str(i), i)
        self.quality_spin = QSpinBox()
        self.quality_spin.setRange(30, 90)
        self.quality_spin.setValue(65)
        self.fps_spin = QSpinBox()
        self.fps_spin.setRange(5, 30)
        self.fps_spin.setValue(20)
        self.width_combo = QComboBox()
        self.width_combo.addItems(["320", "640", "960"])
        self.width_combo.setCurrentText("640")
        self.camera_button = QPushButton("Start Camera")
        self.camera_button.clicked.connect(self.toggle_camera)
        for widget in [QLabel("Cam"), self.camera_combo, QLabel("JPEG %"), self.quality_spin,
                       QLabel("FPS"), self.fps_spin, self.width_combo, self.camera_button]:
            camera_layout.addWidget(widget)
        video_layout.addWidget(self.camera_box)
        self.metrics_label = QLabel("RTT: —   |   DAT: 0 Hz   |   Video: 0 FPS")
        video_layout.addWidget(self.metrics_label)
        self.rtt, self.control_rate, self.drops, self.video_fps = -1, 0, 0, 0
        middle.addWidget(video_box, 3)
        root.addLayout(middle, 1)
        self.warning = QLabel()
        self.warning.setWordWrap(True)
        root.addWidget(self.warning)
        self.log_view = QTextEdit()
        self.log_view.setReadOnly(True)
        self.log_view.setMaximumHeight(115)
        self.log_view.document().setMaximumBlockCount(250)
        root.addWidget(self.log_view)
        footer = QLabel("Control UDP: Port  •  Video UDP: Port+1  •  Watchdog: 500 ms  •  "
                        "Sau E-stop, cần cho phép chạy lại ở Slave")
        root.addWidget(footer)
        self.setStyleSheet("""
            QMainWindow, QWidget { background:#111c30; color:#e2e8f0; font-size:13px; }
            QGroupBox { border:1px solid #334155; border-radius:7px; margin-top:14px; padding:12px; }
            QGroupBox::title { subcontrol-origin:margin; left:12px; color:#67e8f9; }
            QPushButton { background:#263c57; border:1px solid #49627c; border-radius:5px; padding:8px; }
            QPushButton:hover { background:#345773; }
            QPushButton:disabled { color:#64748b; border-color:#334155; }
            QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox, QTextEdit { background:#0b1424; padding:4px; }
            QSlider::groove:horizontal { height:5px; background:#334155; }
            QSlider::handle:horizontal { width:12px; background:#38bdf8; margin:-4px 0; border-radius:5px; }
        """)
        self.change_mode()

    def log(self, message):
        LOG.info(message)
        self.log_view.append(f"{time.strftime('%H:%M:%S')}  {message}")

    def _load_settings(self):
        self.target_edit.setText(self.settings.value("target", ""))
        saved_port = int(self.settings.value("port", DEFAULT_PORT))
        self.port_spin.setValue(DEFAULT_PORT if saved_port == 5050 else saved_port)
        camera_id = int(self.settings.value("camera", -1 if self.local_test else 0))
        self.camera_combo.setCurrentIndex(max(0, self.camera_combo.findData(camera_id)))
        self.quality_spin.setValue(int(self.settings.value("quality", 65)))
        self.fps_spin.setValue(int(self.settings.value("fps", 20)))
        self.width_combo.setCurrentText(str(self.settings.value("width", "640")))
        for i, (lo, hi) in enumerate(self.limit_spins):
            lo.setValue(float(self.settings.value(f"j{i}/min", -180)))
            hi.setValue(float(self.settings.value(f"j{i}/max", 180)))

    def save_settings(self):
        for key, value in [("target", self.target_edit.text().strip()), ("port", self.port_spin.value()),
                           ("camera", self.camera_combo.currentData()), ("quality", self.quality_spin.value()),
                           ("fps", self.fps_spin.value()), ("width", self.width_combo.currentText())]:
            self.settings.setValue(key, value)
        for i, (lo, hi) in enumerate(self.limit_spins):
            self.settings.setValue(f"j{i}/min", lo.value())
            self.settings.setValue(f"j{i}/max", hi.value())

    def change_mode(self, *_):
        self.state = SharedState("Slave" if self.mode_combo.currentIndex() else "Master")
        slave = self.state.mode == "Slave"
        self.camera_box.setVisible(slave)
        self.joints_box.setTitle("Góc Master nhận / trạng thái UART Slave" if slave else "Góc nhận từ MCU Master")
        self.arm_button.setText("Cho phép chạy lại (Slave)" if slave else "Reset E-stop (Master)")
        self.clear_video()

    def clear_video(self):
        self.frames = FrameMailbox()
        self.last_image = None
        self.frame_time = 0.0
        self.video_label.clear()
        self.video_label.setText("Chưa có video\nKhởi động mạng trên cả hai máy")

    def lock_configuration(self):
        serial_busy = self.serial_worker is not None
        network_busy = self.network_worker is not None
        self.mode_combo.setEnabled(not self.local_test and not serial_busy and not network_busy)
        self.com_combo.setEnabled(not serial_busy)
        self.target_edit.setEnabled(not self.local_test and not network_busy)
        self.port_spin.setEnabled(not network_busy)
        self.scan_button.setEnabled(not self.local_test and self.scan_worker is None)
        self.local_pause_button.setEnabled(network_busy and self.network_worker.isRunning())
        for pair in self.limit_spins:
            for spin in pair:
                spin.setEnabled(not serial_busy and not network_busy)

    def copy_limits(self):
        limits = [(lo.value(), hi.value()) for lo, hi in self.limit_spins]
        if any(lo >= hi for lo, hi in limits):
            raise ValueError("Mỗi khớp cần Min < Max")
        with self.state.lock:
            self.state.limits = limits

    def track(self, worker):
        worker.message.connect(self.log)
        return worker

    def scan_ports(self):
        if self.local_test:
            self.set_ports([])
            return
        if self.scan_worker is not None:
            return
        self.scan_button.setEnabled(False)
        self.scan_worker = self.track(PortScanner())
        self.scan_worker.ports.connect(self.set_ports)
        self.scan_worker.finished.connect(self.scan_done)
        self.scan_worker.start()

    def set_ports(self, ports):
        selected = self.com_combo.currentData() or self.settings.value("com", "")
        self.com_combo.clear()
        if self.local_test:
            self.com_combo.addItem("UART giả lập (không MCU)", "SIMULATED")
            return
        for device, description in ports:
            self.com_combo.addItem(f"{device} — {description}", device)
        index = self.com_combo.findData(selected)
        if index >= 0:
            self.com_combo.setCurrentIndex(index)
        if not ports:
            self.log("Chưa tìm thấy COM; cắm MCU rồi bấm Quét COM")

    def scan_done(self):
        if not self.closing:
            self.scan_worker.deleteLater()
        self.scan_worker = None
        self.scan_button.setEnabled(True)

    def toggle_serial(self):
        if self.serial_worker is not None:
            self.state.trip("Đang ngắt UART")
            self.serial_button.setEnabled(False)
            self.serial_worker.stop()
            return
        port = self.com_combo.currentData()
        if not port:
            QMessageBox.information(self, "UART", "Hãy cắm MCU, quét và chọn cổng COM")
            return
        try:
            self.copy_limits()
        except ValueError as exc:
            QMessageBox.warning(self, "Giới hạn khớp", str(exc))
            return
        self.settings.setValue("com", port)
        self.serial_worker = self.track(SerialThread(port, self.state))
        self.serial_worker.connection.connect(self.serial_connection)
        self.serial_worker.finished.connect(self.serial_done)
        self.serial_button.setEnabled(False)
        self.lock_configuration()
        self.serial_worker.start()

    def serial_connection(self, online):
        self.serial_label.setText("● ON" if online else "● OFF")
        self.serial_label.setStyleSheet(f"color:{'#4ade80' if online else '#f87171'}")
        self.serial_button.setText("Disconnect" if online else "Connect")
        self.serial_button.setEnabled(True)

    def serial_done(self):
        if not self.closing:
            self.serial_worker.deleteLater()
        self.serial_worker = None
        self.serial_button.setText("Connect")
        self.serial_button.setEnabled(True)
        self.lock_configuration()

    def toggle_network(self):
        if self.network_worker is not None:
            self.stop_network()
            return
        try:
            target = str(ipaddress.IPv4Address(self.target_edit.text().strip()))
            ip = ipaddress.IPv4Address(target)
            if ip.is_multicast or ip.is_unspecified or target == "255.255.255.255":
                raise ValueError("Cần IP unicast của đối tác")
            self.copy_limits()
        except ValueError as exc:
            QMessageBox.warning(self, "Cấu hình mạng", f"Nhập IPv4 Tailscale/LAN hợp lệ.\n{exc}")
            return
        self.save_settings()
        self.clear_video()
        self.network_worker = self.track(NetworkThread(self.state, target, self.port_spin.value(), self.bind_ip))
        self.network_worker.metrics.connect(self.set_metrics)
        self.network_worker.ready.connect(self.network_ready)
        self.network_worker.finished.connect(self.network_done)
        self.network_button.setText("Stop Network")
        self.lock_configuration()
        self.network_worker.start()
        self.local_pause_button.setEnabled(True)
        self.local_pause_button.setText("Ngắt UDP để test watchdog")
    def network_ready(self):
        if (self.closing or not self.network_worker or self.network_worker.stop_event.is_set()
                or not self.state.snapshot()["network_running"]):
            return
        if self.state.mode == "Master":
            target = self.target_edit.text().strip()
            self.video_worker = self.track(VideoReceiveThread(self.state, self.frames, target,
                                                            self.port_spin.value() + 1, self.bind_ip))
            self.video_worker.finished.connect(self.video_done)
            self.video_worker.start()
        elif self.local_test:
            self.start_test_video()

    def stop_network(self):
        self.state.trip("Người vận hành dừng mạng")
        self.network_button.setEnabled(False)
        for worker in [self.camera_worker, self.video_worker, self.network_worker]:
            if worker:
                worker.stop()

    def network_done(self):
        # Keep the network reference until camera/receiver releases the video port.
        if self.camera_worker:
            self.camera_worker.stop()
        if self.video_worker:
            self.video_worker.stop()
        self.network_button.setEnabled(False)
        QTimer.singleShot(30, self.finish_network_stop)

    def finish_network_stop(self):
        if self.closing:
            return
        if self.camera_worker or self.video_worker:
            QTimer.singleShot(30, self.finish_network_stop)
            return
        if self.network_worker and not self.network_worker.isRunning():
            self.network_worker.deleteLater()
            self.network_worker = None
        self.network_button.setText("Start Network")
        self.network_button.setEnabled(True)
        self.control_rate, self.rtt = 0, -1
        self.lock_configuration()

    def video_done(self):
        if not self.closing:
            self.video_worker.deleteLater()
        self.video_worker = None

    def toggle_camera(self):
        if self.camera_worker:
            self.camera_button.setEnabled(False)
            self.camera_worker.stop()
            return
        if not self.network_worker or not self.state.snapshot()["network_running"]:
            QMessageBox.information(self, "Camera", "Hãy khởi động mạng trước")
            return
        self.save_settings()
        self.camera_worker = self.track(CameraThread(
            self.state, self.frames, self.target_edit.text().strip(), self.port_spin.value()+1,
            self.network_worker.session, self.camera_combo.currentData(), self.quality_spin.value(),
            self.fps_spin.value(), int(self.width_combo.currentText()), self.bind_ip))
        self.camera_worker.finished.connect(self.camera_done)
        self.camera_button.setText("Stop Camera")
        for widget in [self.camera_combo, self.quality_spin, self.fps_spin, self.width_combo]:
            widget.setEnabled(False)
        self.camera_worker.start()

    def camera_done(self):
        if not self.closing:
            self.camera_worker.deleteLater()
        self.camera_worker = None
        self.camera_button.setText("Start Camera")
        self.camera_button.setEnabled(True)
        for widget in [self.camera_combo, self.quality_spin, self.fps_spin, self.width_combo]:
            widget.setEnabled(True)

    def arm_robot(self):
        ok, reason = self.state.arm(time.monotonic())
        if ok:
            self.log(reason)
        else:
            QMessageBox.information(self, "Chưa thể cho phép chạy", reason)

    def start_local_test(self):
        self.log(f"TEST LOCAL {self.local_test}: UART giả lập, bind {self.bind_ip}, không cần Tailscale")
        self.toggle_serial()
        self.toggle_network()

    def start_test_video(self):
        if (not self.closing and self.network_worker and self.state.snapshot()["network_running"]
                and self.camera_combo.currentData() == -1 and not self.camera_worker):
            self.toggle_camera()

    def toggle_test_link(self):
        if not self.local_test or self.state.mode != "Master" or not self.network_worker:
            return
        paused = self.network_worker.test_drop_packets.is_set()
        if paused:
            self.network_worker.test_drop_packets.clear()
            self.local_pause_button.setText("Ngắt UDP để test watchdog")
            self.log("Đã khôi phục UDP; Slave vẫn dừng đến khi bấm Cho phép chạy lại")
        else:
            self.network_worker.test_drop_packets.set()
            self.local_pause_button.setText("Khôi phục UDP")
            self.log("Đã ngắt UDP giả lập; Slave sẽ watchdog sau 500 ms không có DAT")

    def set_metrics(self, rtt, hz, drops):
        self.rtt, self.control_rate, self.drops = rtt, hz, drops

    def refresh(self):
        now = time.monotonic()
        snap = self.state.snapshot()
        for i, angle in enumerate(snap["angles"]):
            self.joint_labels[i].setText(f"J{i+1}   {angle:+.2f}°")
            self.joint_sliders[i].setValue(round(angle * 100))
        if self.state.mode == "Slave":
            ready = self.state.motion_allowed(now)
            receiving = now - snap["updated"] < WATCHDOG
            status = "● CONNECTED / ĐANG GỬI DAT" if ready else "● FAILSAFE / ROBOT ĐANG DỪNG"
            explanation = ("Đang gửi góc tới MCU Slave" if ready else
                           "Đã nhận DAT; bấm Cho phép chạy lại" if receiving and not snap["estop"]
                           else snap["reason"])
        else:
            ready = (snap["serial_online"] and snap["network_running"] and not snap["estop"]
                     and now - snap["updated"] < WATCHDOG and now - snap["peer_seen"] < WATCHDOG)
            status = "● CONNECTED / MASTER" if ready else "● DISCONNECTED / E-STOP"
            explanation = "Đang truyền góc Master ở 50 Hz" if ready else snap["reason"]
        self.status.setText(status)
        color = "#4ade80" if ready else "#f87171"
        self.status.setStyleSheet(f"color:{color}; font-weight:700; padding:8px")
        self.warning.setText(f"{explanation}  |  Khung UART lỗi: {snap['uart_bad']}")
        self.warning.setStyleSheet(f"color:{color}; padding:6px")
        image, updated = self.frames.take()
        if image is not None:
            self.last_image, self.frame_time = image, updated
            self.frame_count += 1
        if self.last_image is not None:
            if now - self.frame_time <= 1:
                pixmap = QPixmap.fromImage(self.last_image).scaled(
                    self.video_label.size(), Qt.KeepAspectRatio, Qt.SmoothTransformation)
                self.video_label.setPixmap(pixmap)
            else:
                self.video_label.clear()
                self.video_label.setText("Mất video / camera đã dừng")
        elapsed = now - self.fps_started
        if elapsed >= 1:
            self.video_fps = self.frame_count / elapsed
            self.frame_count, self.fps_started = 0, now
        rtt_text = f"{self.rtt:.1f} ms" if self.rtt >= 0 else "—"
        self.metrics_label.setText(f"RTT: {rtt_text}  |  DAT: {self.control_rate:.0f} Hz  |  "
                                   f"Video: {self.video_fps:.0f} FPS  |  Bỏ gói: {self.drops}")
        if self.local_test:
            simulator = self.serial_worker.simulator if self.serial_worker else None
            if simulator:
                simulated = simulator.snapshot()
                if self.state.mode == "Master":
                    description = f"MCU giả lập phát DAT: {simulated['dat_rx']}"
                    frame = simulated["wire_rx"]
                else:
                    description = (f"UART giả lập • DAT gửi xuống MCU: {simulated['dat_tx']} • "
                                   f"EMG gửi xuống MCU: {simulated['emg_tx']}")
                    frame = simulated["wire_tx"]
                self.sim_uart_label.setText(f"{description}\nKhung cuối: {frame.decode('ascii').strip()}")
            else:
                self.sim_uart_label.setText("UART giả lập chưa kết nối")

    def closeEvent(self, event):
        # Never terminate a QThread or destroy it while a driver call is running.
        event.ignore()
        if self.closing:
            return
        self.closing = True
        self.save_settings()
        self.setEnabled(False)
        self.state.trip("Đang đóng ứng dụng", True)
        self.workers_to_close = [w for w in [self.serial_worker, self.network_worker,
                                            self.video_worker, self.camera_worker, self.scan_worker] if w]
        for worker in self.workers_to_close:
            worker.stop()
        self.close_started = time.monotonic()
        self.shutdown_timer = QTimer(self)
        self.shutdown_timer.timeout.connect(self.finish_close)
        self.shutdown_timer.start(50)

    def finish_close(self):
        if any(worker.isRunning() for worker in self.workers_to_close):
            if time.monotonic() - self.close_started > 3:
                self.warning.setText("Đang chờ driver camera/UART đóng; vui lòng đợi…")
            return
        self.shutdown_timer.stop()
        self.timer.stop()
        QApplication.instance().exit(self.exit_code)


def configure_logging(local_test: str | None = None) -> Path:
    base = Path(os.environ.get("LOCALAPPDATA", str(Path.home()))) / "Robot6DOF"
    base.mkdir(parents=True, exist_ok=True)
    logfile = base / (f"local-{local_test.lower()}.log" if local_test else "controller.log")
    handler = RotatingFileHandler(logfile, maxBytes=1_000_000, backupCount=3, encoding="utf-8")
    handler.setFormatter(logging.Formatter("%(asctime)s %(levelname)s %(threadName)s %(message)s"))
    LOG.setLevel(logging.INFO)
    LOG.addHandler(handler)
    return logfile


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--smoke-test", action="store_true", help="Offscreen GUI startup and clean shutdown")
    parser.add_argument("--local-test", type=str.lower, choices=["master", "slave"],
                        help="Run a local-only mode with simulated UART; no MCU or Tailscale needed")
    parser.add_argument("--port", type=int, help=f"Control UDP port (default {DEFAULT_PORT}); video uses port+1")
    args = parser.parse_args()
    if args.port is not None and not 1024 <= args.port <= 65534:
        parser.error("--port must be between 1024 and 65534")
    if args.smoke_test:
        os.environ["QT_QPA_PLATFORM"] = "offscreen"
    logfile = configure_logging(args.local_test)
    QApplication.setAttribute(Qt.AA_EnableHighDpiScaling, True)
    app = QApplication(sys.argv[:1])
    app.setApplicationName("Robot6DOF")
    window = MainWindow(args.local_test, args.port)

    def exception_hook(kind, value, traceback):
        LOG.critical("Unhandled exception", exc_info=(kind, value, traceback))
        window.state.trip("Lỗi ứng dụng", True)
        for worker in [window.network_worker, window.camera_worker]:
            if worker:
                worker.stop()
        QMessageBox.critical(window, "Lỗi ứng dụng", f"{value}\nLog: {logfile}")

    sys.excepthook = exception_hook
    window.show()
    if args.smoke_test:
        def finish_smoke_test():
            checks = {"GUI": True}
            if args.local_test:
                snapshot = window.state.snapshot()
                checks["UART simulation"] = snapshot["serial_online"]
                checks["UDP bound"] = snapshot["network_running"]
                if args.local_test == "master":
                    checks["video receiver bound"] = bool(window.video_worker and window.video_worker.isRunning())
                else:
                    checks["test video generated"] = window.frame_time > 0
                # Peer connection is deliberately not required for a single-role smoke run.
            window.exit_code = 0 if all(checks.values()) else 1
            LOG.info("SMOKE_TEST %s: %s", "PASS" if window.exit_code == 0 else "FAIL", checks)
            window.close()
        QTimer.singleShot(600, finish_smoke_test)
    return app.exec_()


if __name__ == "__main__":
    raise SystemExit(main())
