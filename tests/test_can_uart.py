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
                        dict(angles=[0, 71, 71, 0, 0, 0, 0, 0]), dict(raw=[4096]*7),
                        dict(valid=[9]*7), dict(target=[float('nan')]*8), dict(boot=-1)]:
            with self.assertRaises(ValueError): r.can_decode(r.can_frame(json.dumps(state(**changes))))
        for limit in (-70, 70):
            angles = (0, limit, limit, 0, 0, 0, 0)
            self.assertEqual(r.can_pose(angles), angles)
        for value in (-71, 71):
            for joint_index in (1, 2):
                angles = [0] * 7
                angles[joint_index] = value
                with self.assertRaises(ValueError):
                    r.can_pose(angles)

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
        self.assertTrue(s.set_pose((1, -70, 70, 4, 5, 6, 7)))
        cmds = s.commands(1.3)[1]
        self.assertIn(b"MOVE 1 -70 -70 70 4 5 6 7 40", cmds[1])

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

    def test_gripper_scale_backward_compatibility_and_validation(self):
        self.assertNotIn("gripperScale", r.can_decode(r.can_frame(json.dumps(state()))))
        for value in (0.1, 1, 3.25, 10):
            self.assertEqual(r.can_decode(r.can_frame(json.dumps(state(gripperScale=value))))["gripperScale"], value)
        for value in (0, 11, True, "3", float('nan'), float('inf')):
            with self.assertRaises(ValueError):
                r.can_decode(r.can_frame(json.dumps(state(gripperScale=value))))
        self.assertFalse(self.session().set_gripper_scale(3, 1.1))

    def test_master_zero_is_explicit_locked_and_confirmed_without_motion(self):
        s = self.session()
        self.assertFalse(s.request_master_zero(1.1))
        s.update(state(t=200, masterZero=0, masterZeroRevision=0), 1.1)
        self.assertTrue(s.request_master_zero(1.2))
        self.assertFalse(s.start("AUTO", 1.2))
        commands = s.commands(1.2)[1]
        self.assertEqual(commands, [r.can_frame("C 123 1 1 ZERO_MASTER")])
        self.assertFalse(s.lease)
        s.update(state(t=300, masterZero=1, masterZeroRevision=1, zero=12), 1.3)
        self.assertFalse(s.start("AUTO", 1.4))
        self.assertFalse(s.request_master_zero(1.4))
        self.assertEqual(s.commands(1.4)[1], [])
        s.update(state(t=400, masterZero=2, masterZeroRevision=1), 2.3)
        self.assertTrue(s.master_zero_status(2.4)[0])
        self.assertEqual(s.commands(2.4)[1], [])
        self.assertTrue(s.request_master_zero(2.4))
        s.stop()
        self.assertEqual(s.commands(2.4)[1], [b"!\n"])
        s.connect(False); s.connect(True)
        self.assertEqual(s.commands(2.5)[1], [])
        with self.assertRaises(ValueError):
            r.can_decode(r.can_frame(json.dumps(state(masterZero=1))))

    def test_physical_start_is_a_fresh_edge_and_requires_permission(self):
        s = self.session()
        buttons = dict(masterStartCount=3, masterStopCount=0, masterStop=0, masterEstop=0,
                       slaveEstop=0, slavePermit=0, slaveButtonsFresh=1)
        initial = r.can_decode(r.can_frame(json.dumps(state(t=200, buttons=buttons))))
        s.update(initial, 1.1)
        self.assertFalse(s.take_physical_start(1.1))
        s.update(state(t=300, buttons=dict(buttons, masterStartCount=4)), 1.2)
        self.assertTrue(s.take_physical_start(1.21))
        self.assertFalse(s.start("AUTO", 1.21))
        s.update(state(t=400, buttons=dict(buttons, masterStartCount=5, slavePermit=1)), 1.3)
        self.assertTrue(s.take_physical_start(1.32))
        self.assertFalse(s.take_physical_start(1.33))
        self.assertTrue(s.start("AUTO", 1.34))
        s.connect(False); s.connect(True)
        s.update(state(t=500, buttons=dict(buttons, masterStartCount=9)), 1.5)
        self.assertFalse(s.take_physical_start(1.5))

    def test_scale_latest_mailbox_and_start_remains_explicit(self):
        s = self.session(); s.update(state(t=200, gripperScale=1), 1.1)
        self.assertTrue(s.set_gripper_scale(2, 1.2))
        self.assertTrue(s.set_gripper_scale(3, 1.2))
        commands = s.commands(1.2)[1]
        self.assertEqual(len(commands), 1)
        self.assertIn(b"GRIP_SCALE 3.00", commands[0])
        self.assertFalse(s.lease)
        self.assertEqual(s.commands(1.3)[1], [])
        self.assertTrue(s.set_gripper_scale(4, 1.3))
        self.assertTrue(s.start("ENCODER", 1.3))
        commands = s.commands(1.3)[1]
        self.assertIn(b"GRIP_SCALE 4.00", commands[0])
        self.assertIn(b"START ENCODER", commands[1])

    def test_pending_scale_canceled_on_stop_reconnect_epoch_and_stale(self):
        for action in ("stop", "reconnect", "epoch", "stale"):
            s = self.session(); s.update(state(t=200, gripperScale=1), 1.1)
            self.assertTrue(s.set_gripper_scale(3, 1.2))
            if action == "stop": s.stop()
            elif action == "reconnect": s.connect(False); s.connect(True)
            elif action == "epoch": s.update(state(t=300, epoch=2, gripperScale=1), 1.3)
            commands = s.commands(2 if action == "stale" else 1.4)[1]
            self.assertFalse(any(b"GRIP_SCALE" in c for c in commands))
            self.assertIsNone(s.pending_scale)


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
