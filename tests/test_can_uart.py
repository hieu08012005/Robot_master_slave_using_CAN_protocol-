"""CAN desktop protocol, latch/reconnect and serial fragmentation; no robot."""
import os
os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
import json
import time
import unittest
import main as r


def state(**changes):
    d = dict(v=1, kind="state", boot=123, epoch=1, t=100, ack=0, reply="OK", why="BOOT",
             source="MANUAL", state="LOCKED", can=1, err=0, slave=1, pwm=1, armed=0,
             slaveReason=1, zero=50, home=0, anglesFresh=1, valid=[0]*7, raw=[100]*7,
             target=[0]*8, angles=[0]*8)
    d.update(changes); return d


class CanProtocolTests(unittest.TestCase):
    def test_checksum_and_all_angles(self):
        d = state(); frame = r.can_frame(json.dumps(d))
        self.assertEqual(r.can_decode(frame), d)
        bad = bytearray(frame); bad[10] ^= 1
        with self.assertRaises(ValueError): r.can_decode(bytes(bad))
        for changes in [dict(angles=[0]*7), dict(angles=[0, 1, 0, 0, 0, 0, 0, 0]),
                        dict(angles=[0, 31, 31, 0, 0, 0, 0, 0]), dict(raw=[4096]*7),
                        dict(valid=[9]*7), dict(target=[float('nan')]*8), dict(boot=-1)]:
            with self.assertRaises(ValueError): r.can_decode(r.can_frame(json.dumps(state(**changes))))
        self.assertEqual(r.can_pose((0, 30, 0, 0, 0, 0, 0))[1], 30)
        with self.assertRaises(ValueError): r.can_pose((0, 31, 0, 0, 0, 0, 0))

    def session(self):
        s = r.CanSession(); s.connect(True); s.update(state(), 1); return s

    def test_no_transmit_connect_and_requires_start(self):
        s = self.session()
        self.assertEqual(s.commands(1.1)[1], [])
        self.assertFalse(s.set_pose((1,)*7))
        self.assertTrue(s.start("MANUAL", 1.1))
        cmds = s.commands(1.1)[1]; self.assertEqual(len(cmds), 1)
        self.assertIn(b"START MANUAL", cmds[0])
        s.update(state(t=200, state="RUNNING", armed=1), 1.2)
        self.assertTrue(s.set_pose((1, 2, 3, 4, 5, 6, 7)))
        cmds = s.commands(1.3)[1]
        self.assertIn(b"MOVE 1 2 2 3 4 5 6 7 40", cmds[1])

    def test_stop_priority_cancels_start_and_no_replay(self):
        s = self.session(); s.start("AUTO", 1.1); s.stop()
        self.assertEqual(s.commands(1.2)[1], [b"!\n"])
        s.update(state(t=200), 1.3)
        self.assertEqual(s.commands(1.4)[1], [])
        s.connect(False); s.connect(True); s.update(state(t=300), 2)
        self.assertEqual(s.commands(2.1)[1], [])

    def test_stale_epoch_fault_and_rejected_start(self):
        for changes in (dict(epoch=2), dict(boot=999), dict(state="LOCKED", ack=1, reply="REJECTED")):
            s = self.session(); s.start("MANUAL", 1.1); s.commands(1.1)
            s.update(state(t=200, **changes), 1.2)
            self.assertFalse(s.snapshot()[2])
        s = self.session(); s.start("AUTO", 1.1); s.commands(1.1)
        self.assertEqual(s.commands(1.6)[1], [b"!\n"])
        self.assertFalse(s.snapshot()[2])
        s = self.session()
        self.assertFalse(s.update(state(), 1.4))  # replay cannot keep status fresh
        self.assertFalse(s.start("AUTO", 1.6))

    def test_encoder_fault_blocks_encoder_but_allows_test(self):
        s = self.session(); s.update(state(t=200, zero=0, valid=[1]*7), 1.1)
        self.assertFalse(s.start("ENCODER", 1.2))
        self.assertTrue(s.start("AUTO", 1.2))


class CanWorkerTests(unittest.TestCase):
    def test_worker_and_disconnect_stop(self):
        s = r.CanSession(); mock = r.CanDemoUart()
        worker = r.CanSerialThread('test-only', s, lambda: mock); worker.start()
        deadline = time.monotonic()+2
        while s.snapshot()[0] is None and time.monotonic()<deadline: time.sleep(.01)
        self.assertIsNotNone(s.snapshot()[0]); self.assertEqual(mock.writes, [])
        self.assertTrue(s.start('MANUAL'))
        deadline = time.monotonic()+2
        while s.snapshot()[0]['state'] != 'RUNNING' and time.monotonic()<deadline: time.sleep(.01)
        self.assertEqual(s.snapshot()[0]['state'], 'RUNNING')
        worker.stop(); self.assertTrue(worker.wait(2000))
        self.assertTrue(any(x.startswith(b'!') for x in mock.writes))
        self.assertFalse(s.online); self.assertFalse(s.lease)

    def test_fragmented_frames_not_treated_as_partial_lines(self):
        class Fragmented(r.CanDemoUart):
            def read(self, n): return super().read(min(n, 7))
        s = r.CanSession(); mock = Fragmented(); worker = r.CanSerialThread('test-only', s, lambda: mock)
        worker.start(); deadline = time.monotonic()+2
        while s.snapshot()[0] is None and time.monotonic()<deadline: time.sleep(.01)
        self.assertIsNotNone(s.snapshot()[0])
        worker.stop(); self.assertTrue(worker.wait(2000))
        self.assertGreater(mock.t, 0)
        # Disconnect clears snapshot; validated frames must have advanced seq time before close.
        self.assertTrue(mock.writes and mock.writes[-1].startswith(b'!'))


if __name__ == '__main__': unittest.main()
