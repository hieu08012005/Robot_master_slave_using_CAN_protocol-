"""Protocol and real loopback UDP integration tests; no physical robot needed."""
import os
os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
import socket
import struct
import threading
import time
import unittest
from unittest.mock import patch

import main as robot


def wait_until(predicate, timeout=2):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if predicate():
            return True
        time.sleep(0.005)
    return False


class ProtocolTests(unittest.TestCase):
    def test_uart_roundtrip_and_real_checksum(self):
        angles = (0, 45.5, -30.2, 90, 0, 15)
        wire = robot.encode_uart("DAT", angles)
        self.assertEqual(wire, b"$DAT,0.00,45.50,-30.20,90.00,0.00,15.00*74\n")
        self.assertEqual(robot.decode_uart(wire), ("DAT", angles))
        self.assertEqual(robot.decode_uart(wire.replace(b"\n", b"\r\n")), ("DAT", angles))
        for kind in ("HB", "EMG"):
            self.assertEqual(robot.decode_uart(robot.encode_uart(kind)), (kind, robot.ZERO))

    def test_uart_rejects_bad_checksum_nonfinite_wrong_fields(self):
        payloads = [b"DAT,1,2,3,4,5,nan", b"DAT,1,2,3,4,5,inf",
                    b"DAT,1,2,3,4,5,361", b"DAT,1,2", b"XYZ,0,0,0,0,0,0"]
        for body in payloads:
            wire = b"$" + body + f"*{robot.xor_checksum(body):02X}\n".encode()
            with self.subTest(body=body), self.assertRaises(ValueError):
                robot.decode_uart(wire)
        for wire in [b"$DAT,0,0,0,0,0,0*00\n", b"$DAT,0,0,0,0,0,0*GG\n",
                     robot.encode_uart("DAT")[:-1]]:
            with self.assertRaises(ValueError):
                robot.decode_uart(wire)

    def test_uart_partial_lines_noise_and_resync(self):
        parser = robot.UartFramer()
        frame = robot.encode_uart("DAT", (1, 2, 3, 4, 5, 6))
        self.assertEqual(parser.feed(b"noise" + frame[:9]), [])
        self.assertEqual(parser.feed(frame[9:]), [frame])
        self.assertEqual(parser.feed(b"$" + b"x" * 1000 + frame), [frame])
        self.assertLessEqual(len(parser.buffer), robot.SERIAL_LIMIT)

    def test_control_binary_strict_validation(self):
        packet = robot.decode_control(robot.encode_control(robot.DAT, b"x" * 16, 3, 99, (1, 2, 3, 4, 5, 6)))
        self.assertEqual((packet.sequence, packet.nonce, packet.angles), (3, 99, (1, 2, 3, 4, 5, 6)))
        self.assertEqual(robot.CONTROL.size, 70)
        for wire in [b"", b"z" * 70, robot.encode_control(robot.HB, b"x"*16, 1) + b"x"]:
            with self.assertRaises(ValueError):
                robot.decode_control(wire)

    def test_video_reordered_duplicate_corrupt_expired(self):
        jpeg = b"fake-jpeg" * 700
        session = b"v" * 16
        chunks = list(robot.video_chunks(jpeg, session, 10))
        assembler = robot.VideoAssembler()
        self.assertIsNone(assembler.feed(chunks[-1], b"z" * 16, 1))
        self.assertIsNone(assembler.feed(chunks[-1], session, 1))
        self.assertIsNone(assembler.feed(chunks[-1], session, 1.01))
        result = None
        for chunk in reversed(chunks[:-1]):
            result = assembler.feed(chunk, session, 1.05)
        self.assertEqual(result, jpeg)
        self.assertIsNone(assembler.feed(chunks[0], session, 1.06))
        broken = list(robot.video_chunks(jpeg, session, 11))
        broken[0] = broken[0][:-1] + bytes([broken[0][-1] ^ 1])
        for chunk in broken:
            self.assertIsNone(assembler.feed(chunk, session, 1.1))
        late = list(robot.video_chunks(jpeg, session, 12))
        assembler.feed(late[0], session, 2)
        for chunk in late[1:]:
            self.assertIsNone(assembler.feed(chunk, session, 2.5))
        for frame in range(20, 30):
            assembler.feed(next(robot.video_chunks(jpeg, session, frame)), session, 3)
        self.assertLessEqual(len(assembler.frames), 3)

    def test_real_jpeg_roundtrip_to_qimage(self):
        frame = robot.np.zeros((120, 160, 3), dtype=robot.np.uint8)
        frame[:, :, 2] = 200
        ok, encoded = robot.cv2.imencode(".jpg", frame, [robot.cv2.IMWRITE_JPEG_QUALITY, 65])
        self.assertTrue(ok)
        assembler = robot.VideoAssembler()
        session = b"j" * 16
        jpeg = None
        for chunk in reversed(list(robot.video_chunks(encoded.tobytes(), session, 1))):
            candidate = assembler.feed(chunk, session, 1)
            if candidate is not None:
                jpeg = candidate
        self.assertIsNotNone(jpeg)
        decoded = robot.cv2.imdecode(robot.np.frombuffer(jpeg, dtype=robot.np.uint8), robot.cv2.IMREAD_COLOR)
        image = robot.bgr_to_image(decoded)
        self.assertEqual((image.width(), image.height()), (160, 120))
        self.assertGreater(image.pixelColor(50, 50).red(), 190)

    def test_limits_latch_and_manual_rearm(self):
        state = robot.SharedState("Slave")
        now = time.monotonic()
        state.serial_online = state.network_running = True
        state.peer_seen = now
        state.accept_angles((1, 2, 3, 4, 5, 6), now)
        self.assertFalse(state.motion_allowed(now))
        self.assertTrue(state.arm(now)[0])
        self.assertTrue(state.motion_allowed(now))
        self.assertFalse(state.accept_angles((181, 0, 0, 0, 0, 0), now))
        self.assertFalse(state.motion_allowed(now))
        self.assertFalse(state.arm(now + 0.6)[0])

    def test_network_rejects_replay_old_challenge_foreign_sender(self):
        class FakeSocket:
            def sendto(self, *_):
                pass
        state = robot.SharedState("Slave")
        net = robot.NetworkThread(state, "127.0.0.1", 5050)
        net.sock = FakeSocket()
        session = b"c" * 16
        net.challenges[55] = 10
        net.receive(robot.encode_control(robot.DAT, session, 1, 55, (1, 2, 3, 4, 5, 6)),
                    ("127.0.0.1", 5050), 10.1)
        self.assertEqual(state.revision, 1)
        for sequence, nonce, address, now in [
            (1, 55, ("127.0.0.1", 5050), 10.2),
            (2, 99, ("127.0.0.1", 5050), 10.2),
            (3, 55, ("127.0.0.1", 5050), 10.6),
            (4, 55, ("127.0.0.2", 5050), 10.2),
        ]:
            net.receive(robot.encode_control(robot.DAT, session, sequence, nonce), address, now)
        self.assertEqual(state.revision, 1)
        # HB cannot refresh the control watchdog.
        net.receive(robot.encode_control(robot.HB, session, 5), ("127.0.0.1", 5050), 10.7)
        self.assertEqual(state.updated, 10.1)


class FakeSerial:
    """Captures real SerialThread writes; no MCU echo that could manufacture data."""
    def __init__(self):
        self.in_waiting = 0
        self.writes = []
        self.lock = threading.Lock()
        self.input = robot.deque()

    def reset_input_buffer(self):
        pass

    def read(self, _):
        time.sleep(0.003)
        with self.lock:
            if self.input:
                return self.input.popleft()
        return b""

    def feed(self, data):
        with self.lock:
            self.input.append(data)

    def write(self, frame):
        with self.lock:
            self.writes.append((time.monotonic(), frame))
        return len(frame)

    def close(self):
        pass

    def frames_after(self, moment, kind):
        with self.lock:
            return [t for t, wire in self.writes if t >= moment and robot.decode_uart(wire)[0] == kind]


class ThreadIntegrationTests(unittest.TestCase):
    def test_master_reads_uart_validates_checksum_and_latches_emg(self):
        state = robot.SharedState("Master")
        uart = FakeSerial()
        worker = robot.SerialThread("fake", state)
        with patch.object(robot.serial, "serial_for_url", return_value=uart):
            try:
                worker.start()
                self.assertTrue(wait_until(lambda: state.snapshot()["serial_online"]))
                valid = robot.encode_uart("DAT", (1, 2, 3, 4, 5, 6))
                invalid = valid[:-3] + b"00\n"
                uart.feed(b"noise" + invalid + valid[:10])
                uart.feed(valid[10:])
                self.assertTrue(wait_until(lambda: state.snapshot()["revision"] == 1))
                self.assertEqual(state.snapshot()["angles"], (1, 2, 3, 4, 5, 6))
                self.assertEqual(state.snapshot()["uart_bad"], 1)
                updated = state.snapshot()["updated"]
                uart.feed(robot.encode_uart("HB"))
                uart.feed(robot.encode_uart("EMG"))
                self.assertTrue(wait_until(lambda: state.snapshot()["estop"]))
                self.assertEqual(state.snapshot()["updated"], updated)
                self.assertFalse(state.snapshot()["armed"])
            finally:
                worker.stop()
                self.assertTrue(worker.wait(2000))

    def test_50hz_uart_failsafe_no_auto_resume_and_peer_shutdown(self):
        # Same port on two local addresses reproduces the two-laptop topology.
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
            probe.bind(("127.0.0.1", 0))
            port = probe.getsockname()[1]
        master, slave = robot.SharedState("Master"), robot.SharedState("Slave")
        master.serial_online = True
        master_net = robot.NetworkThread(master, "127.0.0.2", port, "127.0.0.1")
        slave_net = robot.NetworkThread(slave, "127.0.0.1", port, "127.0.0.2")
        uart = FakeSerial()
        serial_worker = robot.SerialThread("fake", slave)
        pump_stop, pump_pause = threading.Event(), threading.Event()

        def pump():
            while not pump_stop.wait(0.01):
                if not pump_pause.is_set():
                    master.accept_angles((12, -20, 30, 40, 50, 60), time.monotonic())

        pump_thread = threading.Thread(target=pump)
        workers = [master_net, slave_net, serial_worker]
        with patch.object(robot.serial, "serial_for_url", return_value=uart):
            try:
                serial_worker.start()
                slave_net.start()
                master_net.start()
                pump_thread.start()
                self.assertTrue(wait_until(lambda: slave.snapshot()["revision"] > 5),
                                f"Master: {master.snapshot()}, Slave: {slave.snapshot()}")
                self.assertTrue(slave.arm(time.monotonic())[0])
                armed_at = time.monotonic()
                self.assertTrue(wait_until(lambda: len(uart.frames_after(armed_at, "DAT")) >= 40))
                times = uart.frames_after(armed_at, "DAT")
                hz = (len(times) - 1) / (times[-1] - times[0])
                self.assertGreater(hz, 40)
                self.assertLess(hz, 60)
                # A local E-stop is latched even while healthy DAT continues.
                slave.trip("Test E-stop", True)
                stopped_at = time.monotonic()
                self.assertTrue(wait_until(lambda: uart.frames_after(stopped_at, "EMG")))
                self.assertFalse(slave.snapshot()["armed"])
                self.assertTrue(slave.arm(time.monotonic())[0])
                # Stop Master I/O while serial source remains healthy: watchdog <=~550ms.
                master_net.stop()
                self.assertTrue(master_net.wait(2000))
                self.assertTrue(wait_until(lambda: not slave.snapshot()["armed"], 0.7))
                self.assertTrue(uart.frames_after(stopped_at, "EMG"))
                # No live network worker to update this date; HB cannot keep it alive.
                self.assertFalse(slave.arm(time.monotonic() + 0.6)[0])
                print(f"Loopback control/UART measured: {hz:.1f} Hz")
            finally:
                pump_stop.set()
                if pump_thread.is_alive():
                    pump_thread.join(2)
                for worker in workers:
                    worker.stop()
                for worker in workers:
                    self.assertTrue(worker.wait(3000), "I/O thread failed to stop")

    def test_watchdog_without_gui_and_without_emg_packet(self):
        state = robot.SharedState("Slave")
        state.network_running = True
        uart = FakeSerial()
        worker = robot.SerialThread("fake", state)
        with patch.object(robot.serial, "serial_for_url", return_value=uart):
            try:
                worker.start()
                self.assertTrue(wait_until(lambda: state.snapshot()["serial_online"]))
                now = time.monotonic()
                state.peer_seen = now
                state.accept_angles((10, 20, 30, 40, 50, 60), now)
                self.assertTrue(state.arm(now)[0])
                self.assertTrue(wait_until(lambda: uart.frames_after(now, "DAT")))
                self.assertTrue(wait_until(lambda: uart.frames_after(now + 0.45, "EMG"), 0.7))
                first_emg = uart.frames_after(now + 0.45, "EMG")[0]
                self.assertGreaterEqual(first_emg - now, 0.5)
                self.assertLess(first_emg - now, 0.57)
                self.assertFalse(state.snapshot()["armed"])
                # Fresh input after a disconnect must not restart the robot.
                state.accept_angles((1, 2, 3, 4, 5, 6), time.monotonic())
                self.assertFalse(state.motion_allowed(time.monotonic()))
                print(f"Serial watchdog measured: {(first_emg-now)*1000:.1f} ms")
            finally:
                worker.stop()
                self.assertTrue(worker.wait(2000))


if __name__ == "__main__":
    unittest.main(verbosity=2)
