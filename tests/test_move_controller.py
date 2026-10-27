"""Direct MOVE protocol, worker failure paths and operator controls; no robot."""
import os
os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
import hashlib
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
        time.sleep(0.004)
    return False


class MoveProtocolTests(unittest.TestCase):
    def test_move_exact_order_duplicate_shoulder_and_home(self):
        self.assertEqual(robot.encode_move(robot.MOVE_HOME), b"MOVE 0 0 0 0 0 0 0 0 20\n")
        self.assertEqual(robot.encode_move((-80, -30, -43, -73, -77, -74, -76), 5),
                         b"MOVE -80 -30 -30 -43 -73 -77 -74 -76 5\n")
        self.assertEqual(robot.encode_move((97, 40, 67, 91, 78, 89, 87), 40),
                         b"MOVE 97 40 40 67 91 78 89 87 40\n")

    def test_move_rejects_each_limit_bad_count_and_invalid_numbers(self):
        for index, (_, _, lo, hi) in enumerate(robot.MOVE_JOINTS):
            for bad in [lo-1, hi+1, 0.5, float("nan"), float("inf"), True, "0"]:
                angles = list(robot.MOVE_HOME)
                angles[index] = bad
                with self.subTest(index=index, bad=bad), self.assertRaises(ValueError):
                    robot.encode_move(angles)
        for angles in [(), (0,)*6, (0,)*8]:
            with self.assertRaises(ValueError):
                robot.encode_move(angles)
        for delay in [4, 41, 10.5, float("nan"), float("inf"), True, "20"]:
            with self.subTest(delay=delay), self.assertRaises(ValueError):
                robot.encode_move(robot.MOVE_HOME, delay)

    def test_latest_only_and_no_replay_after_disconnect(self):
        box = robot.MoveMailbox()
        a = robot.encode_move(robot.MOVE_HOME)
        b = robot.encode_move((0, 4, 0, 0, 0, 0, 87))
        self.assertFalse(box.submit(a))
        box.set_online(True)
        self.assertTrue(box.submit(a))
        self.assertTrue(box.submit(b))
        self.assertEqual(box.take(), b)
        self.assertIsNone(box.take())
        box.submit(a)
        box.set_online(False)
        box.set_online(True)
        self.assertIsNone(box.take())

    def test_embedded_html_provenance_and_gripper_extension(self):
        original = robot.gzip.decompress(robot.base64.b85decode(robot._VIEWER_GZIP_B85))
        self.assertEqual(hashlib.sha256(original).hexdigest(), robot.VIEWER_SOURCE_SHA256)
        html = robot.build_move_viewer_html().decode("utf-8")
        self.assertIn("J7_Left_Finger", html)
        self.assertIn("J7_Right_Finger", html)
        self.assertIn("window.moveViewer=", html)
        self.assertIn("limits=[97,40,67,91,78,89],q=[0,0,0,0,0,0]", html)
        self.assertIn("window.moveViewer.setPose([0,0,0,0,0,0,0])", html)
        self.assertNotIn("<script src=", html)
        self.assertEqual(html.count("window.masterViewer={"), 1)


class FakeMoveSerial:
    def __init__(self):
        self.lock = threading.Lock()
        self.writes = []
        self.input = bytearray()
        self.closed = False
        self.fail_read = False
        self.short_write = False

    @property
    def in_waiting(self):
        with self.lock:
            return len(self.input)

    def feed(self, text):
        with self.lock:
            self.input.extend(text)

    def read(self, size):
        if self.fail_read:
            raise robot.serial.SerialException("USB disconnected")
        time.sleep(0.003)
        with self.lock:
            result = bytes(self.input[:size])
            del self.input[:size]
            return result

    def write(self, wire):
        with self.lock:
            if self.short_write:
                return 1
            self.writes.append(wire)
            return len(wire)

    def close(self):
        self.closed = True


class MoveWorkerTests(unittest.TestCase):
    def test_115200_8n1_no_startup_motion_and_raw_responses(self):
        uart, box = FakeMoveSerial(), robot.MoveMailbox()
        worker = robot.MoveSerialThread("fake", box)
        replies = []
        worker.received.connect(replies.append, robot.Qt.DirectConnection)
        with patch.object(robot.serial, "serial_for_url", return_value=uart) as factory:
            try:
                worker.start()
                self.assertTrue(wait_until(lambda: box.online))
                time.sleep(0.06)
                self.assertEqual(uart.writes, [])   # neither auto HOME nor legacy HB/EMG
                command = robot.encode_move((1, 2, 3, 4, 5, 6, 7), 25)
                box.submit(command)
                self.assertTrue(wait_until(lambda: uart.writes == [command]))
                uart.feed(b"OK <not-html>\r\npartial-no-lf")
                self.assertTrue(wait_until(lambda: "partial-no-lf" in " ".join(replies)))
                self.assertIn("OK <not-html>", " ".join(replies))
                kwargs = factory.call_args.kwargs
                self.assertEqual((kwargs["baudrate"], kwargs["bytesize"], kwargs["parity"], kwargs["stopbits"]),
                                 (115200, 8, "N", 1))
            finally:
                worker.stop()
                self.assertTrue(worker.wait(2000))
        self.assertTrue(uart.closed)
        self.assertFalse(box.online)

    def test_short_write_disconnects_without_reporting_tx_success(self):
        uart, box = FakeMoveSerial(), robot.MoveMailbox()
        uart.short_write = True
        worker = robot.MoveSerialThread("fake", box)
        transmitted = []
        worker.transmitted.connect(transmitted.append, robot.Qt.DirectConnection)
        with patch.object(robot.serial, "serial_for_url", return_value=uart):
            try:
                worker.start()
                self.assertTrue(wait_until(lambda: box.online))
                box.submit(robot.encode_move(robot.MOVE_HOME))
                self.assertTrue(worker.wait(2000))
                self.assertEqual(transmitted, [])
                self.assertFalse(box.online)
                self.assertIsNone(box.take())
                self.assertTrue(uart.closed)
            finally:
                worker.stop()
                worker.wait(2000)


class MoveGuiTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = robot.QApplication.instance() or robot.QApplication([])
        cls.app.setQuitOnLastWindowClosed(False)

    def wait_for(self, predicate, timeout=2):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            self.app.processEvents()
            if predicate():
                return True
            time.sleep(0.004)
        return False

    def pump(self, seconds):
        self.wait_for(lambda: False, seconds)

    def setUp(self):
        self.uart = FakeMoveSerial()
        self.factory = patch.object(robot.serial, "serial_for_url", return_value=self.uart)
        self.factory.start()
        self.window = robot.MoveWindow(load_viewer=False)
        self.window.scan_timer.stop()
        self.window.show()
        self.pump(0.03)
        self.assertTrue(self.wait_for(lambda: self.window.scan_worker is None))
        self.window.set_ports([("fake", "MCU test")])

    def tearDown(self):
        w = self.window
        w.close()
        self.assertTrue(self.wait_for(lambda: all(not x.isRunning() for x in w.workers_to_close)))
        w.shutdown_timer.stop()
        w.hide()
        self.app.processEvents()
        self.factory.stop()

    def connect_uart(self):
        self.window.connect_button.click()
        self.assertTrue(self.wait_for(lambda: self.window.online))

    def test_ranges_sync_manual_send_and_no_automatic_motion(self):
        w = self.window
        self.assertEqual(w.pose(), robot.MOVE_HOME)
        self.assertEqual(w.speed_spin.value(), 20)
        for slider, spin, (_, _, lo, hi) in zip(w.joint_sliders, w.joint_spins, robot.MOVE_JOINTS):
            self.assertEqual((slider.minimum(), slider.maximum(), spin.minimum(), spin.maximum()), (lo, hi, lo, hi))
        self.connect_uart()
        w.joint_sliders[1].setValue(22)
        self.assertEqual(w.joint_spins[1].value(), 22)
        w.joint_spins[6].setValue(87)
        self.assertEqual(w.joint_sliders[6].value(), 87)
        self.pump(0.16)
        self.assertEqual(self.uart.writes, [])
        w.send_button.click()
        expected = b"MOVE 0 22 22 0 0 0 0 87 20\n"
        self.assertTrue(self.wait_for(lambda: self.uart.writes == [expected]))
        self.assertTrue(self.wait_for(lambda: w.last_tx == expected))
        self.uart.feed(b"OK <servo-ready>\n")
        self.assertTrue(self.wait_for(lambda: "RX < OK <servo-ready>" in w.log_view.toPlainText()))

    def test_realtime_debounce_and_delay_send_only_latest_pose(self):
        w = self.window
        self.connect_uart()
        w.realtime_check.setChecked(True)
        self.pump(0.12)
        self.assertEqual(self.uart.writes, [])     # enabling checkbox itself cannot send
        for value in range(1, 19):
            w.joint_sliders[1].setValue(value)
            self.pump(0.008)
        w.speed_slider.setValue(32)
        self.pump(0.07)
        self.assertEqual(self.uart.writes, [])
        expected = b"MOVE 0 18 18 0 0 0 0 0 32\n"
        self.assertTrue(self.wait_for(lambda: self.uart.writes == [expected]))
        self.pump(0.12)
        self.assertEqual(len(self.uart.writes), 1)
        w.realtime_check.setChecked(False)
        w.joint_sliders[0].setValue(20)
        self.pump(0.15)
        self.assertEqual(len(self.uart.writes), 1)

    def test_quick_limits_gripper_and_atomic_reset(self):
        w = self.window
        self.connect_uart()
        expected_count = 0
        for index, (_, _, lo, hi) in enumerate(robot.MOVE_JOINTS):
            for button, angle in zip(w.quick_buttons[index], [lo, 0, hi]):
                button.click()
                expected_count += 1
                self.assertTrue(self.wait_for(lambda: len(self.uart.writes) == expected_count))
                self.assertEqual(w.pose()[index], angle)
                self.assertEqual(self.uart.writes[-1], robot.encode_move(w.pose(), w.speed_spin.value()))
        w.open_grip_button.click()
        expected_count += 1
        self.assertTrue(self.wait_for(lambda: len(self.uart.writes) == expected_count))
        self.assertEqual(w.pose()[6], 87)
        w.close_grip_button.click()
        expected_count += 1
        self.assertTrue(self.wait_for(lambda: len(self.uart.writes) == expected_count))
        self.assertEqual(w.pose()[6], -76)
        w.realtime_check.setChecked(True)
        w.speed_spin.setValue(5)
        w.home_button.click()
        expected_count += 1
        self.assertTrue(self.wait_for(lambda: len(self.uart.writes) == expected_count))
        self.pump(0.15)
        self.assertEqual(len(self.uart.writes), expected_count)
        self.assertEqual(self.uart.writes[-1], b"MOVE 0 0 0 0 0 0 0 0 20\n")
        self.assertEqual(w.pose(), robot.MOVE_HOME)
        self.assertEqual((w.speed_slider.value(), w.speed_spin.value()), (20, 20))

    def test_unplug_cancels_debounce_and_reconnect_never_replays(self):
        w = self.window
        self.connect_uart()
        w.realtime_check.setChecked(True)
        w.joint_sliders[0].setValue(50)
        self.uart.fail_read = True
        self.assertTrue(self.wait_for(lambda: w.serial_worker is None))
        self.pump(0.15)
        self.assertFalse(w.online)
        self.assertFalse(w.realtime_check.isChecked())
        self.assertFalse(w.send_button.isEnabled())
        self.assertEqual(self.uart.writes, [])
        self.assertIn("USB disconnected", w.log_view.toPlainText())
        new_uart = FakeMoveSerial()
        with patch.object(robot.serial, "serial_for_url", return_value=new_uart):
            w.home_button.click()         # offline HOME only changes controls
            self.connect_uart()
            self.pump(0.15)
            self.assertEqual(new_uart.writes, [])
            w.send_button.click()
            self.assertTrue(self.wait_for(lambda: len(new_uart.writes) == 1))
            w.connect_button.click()
            self.assertTrue(self.wait_for(lambda: w.serial_worker is None))

    def test_port_scan_uses_worker_and_preserves_selected_port(self):
        w = self.window
        discovery_threads = []

        def discover():
            discovery_threads.append(robot.QThread.currentThread())
            from serial.tools.list_ports_common import ListPortInfo
            result = []
            for device in ["COM91", "COM92"]:
                info = ListPortInfo(device)
                info.description = "UART test"
                result.append(info)
            return result

        with patch.object(robot.list_ports, "comports", side_effect=discover):
            w.scan_ports()
            self.assertTrue(self.wait_for(lambda: w.scan_worker is None))
            self.assertEqual(w.com_combo.count(), 2)
            w.com_combo.setCurrentIndex(1)
            w.scan_ports()
            self.assertTrue(self.wait_for(lambda: w.scan_worker is None))
            self.assertEqual(w.com_combo.currentData(), "COM92")
        self.assertTrue(discovery_threads)
        self.assertTrue(all(thread != self.app.thread() for thread in discovery_threads))


if __name__ == "__main__":
    unittest.main(verbosity=2)
