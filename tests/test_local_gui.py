"""Exercise the operator's one-laptop test flow with two real GUI instances."""
import os
os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
import socket
import subprocess
import sys
import time
import unittest
from unittest.mock import patch

import main as robot


class LocalGuiTests(unittest.TestCase):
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

    def test_two_modes_video_link_loss_manual_rearm_and_camera_restart(self):
        master = robot.MainWindow("master")
        slave = robot.MainWindow("slave")
        for window in [master, slave]:
            self.assertEqual(window.port_spin.value(), robot.DEFAULT_PORT)
            window.show()
        with patch.object(robot.serial, "serial_for_url") as hardware_uart:
            try:
                self.assertTrue(self.wait_for(lambda: slave.state.snapshot()["revision"] > 5))
                self.assertEqual(master.bind_ip, "127.0.0.1")
                self.assertEqual(slave.bind_ip, "127.0.0.2")
                self.assertEqual(master.state.mode, "Master")
                self.assertEqual(slave.state.mode, "Slave")
                self.assertFalse(master.mode_combo.isEnabled())
                self.assertEqual(master.com_combo.currentData(), "SIMULATED")
                self.assertTrue(self.wait_for(lambda: master.last_image is not None))
                self.assertFalse(slave.state.snapshot()["armed"])
                slave.arm_button.click()
                self.assertTrue(slave.state.motion_allowed(time.monotonic()))
                self.assertTrue(self.wait_for(lambda: slave.serial_worker.simulator.snapshot()["dat_tx"] > 5))
                # A real lack of packets: EMG is also suppressed at the Master.
                master.local_pause_button.click()
                paused_at = time.monotonic()
                self.assertTrue(master.network_worker.test_drop_packets.is_set())
                self.assertTrue(self.wait_for(lambda: not slave.state.snapshot()["armed"], 0.7))
                elapsed = time.monotonic() - paused_at
                self.assertLess(elapsed, 0.65)
                self.assertIn("Watchdog", slave.state.snapshot()["reason"])
                self.assertTrue(self.wait_for(lambda: slave.serial_worker.simulator.snapshot()["wire_tx"]
                                             == robot.encode_uart("EMG")))
                stopped_dat_count = slave.serial_worker.simulator.snapshot()["dat_tx"]
                revision = slave.state.snapshot()["revision"]
                master.local_pause_button.click()
                self.assertTrue(self.wait_for(lambda: slave.state.snapshot()["revision"] > revision + 3))
                self.assertFalse(slave.state.snapshot()["armed"])
                self.assertEqual(slave.serial_worker.simulator.snapshot()["dat_tx"], stopped_dat_count)
                slave.arm_button.click()
                self.assertTrue(slave.state.motion_allowed(time.monotonic()))
                self.assertTrue(self.wait_for(lambda: slave.serial_worker.simulator.snapshot()["dat_tx"]
                                             > stopped_dat_count))
                # Same video session, restarted camera: the first new frame must display.
                slave.camera_button.click()
                self.assertTrue(self.wait_for(lambda: slave.camera_worker is None))
                frame_before = master.frame_time
                slave.camera_button.click()
                self.assertTrue(self.wait_for(lambda: master.frame_time > frame_before, 0.5))
                hardware_uart.assert_not_called()
                print(f"GUI local UDP outage watchdog: {elapsed*1000:.1f} ms; synthetic video passed")
            finally:
                for window in [master, slave]:
                    window.close()
                self.assertTrue(self.wait_for(lambda: all(not w.isRunning()
                    for window in [master, slave] for w in window.workers_to_close), 3))
                self.app.processEvents()
                for window in [master, slave]:
                    window.shutdown_timer.stop()
                    window.timer.stop()
                    window.hide()

    def test_udp_bind_failure_is_visible_and_smoke_test_fails(self):
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as blocker:
            if hasattr(socket, 'SO_EXCLUSIVEADDRUSE'):
                blocker.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
            blocker.bind(("127.0.0.1", 0))
            port = blocker.getsockname()[1]
            window = robot.MainWindow("master", port=port)
            window.show()
            try:
                self.assertTrue(self.wait_for(lambda: "Lỗi UDP control" in window.state.snapshot()["reason"]))
                self.assertFalse(window.state.snapshot()["network_running"])
                self.assertTrue(self.wait_for(lambda: window.network_worker is None))
                self.assertIsNone(window.video_worker)
                self.assertTrue(self.wait_for(lambda: str(port) in window.warning.text()))
                self.assertIn("Port khác", window.warning.text())
                result = subprocess.run(
                    [sys.executable, robot.__file__, "--local-test", "master", "--port", str(port), "--smoke-test"],
                    capture_output=True, timeout=15,
                )
                self.assertEqual(result.returncode, 1, result.stderr.decode(errors='replace'))
            finally:
                window.close()
                self.assertTrue(self.wait_for(lambda: all(not w.isRunning() for w in window.workers_to_close), 3))
                self.app.processEvents()
                window.shutdown_timer.stop()
                window.timer.stop()
                window.hide()


if __name__ == "__main__":
    unittest.main(verbosity=2)
