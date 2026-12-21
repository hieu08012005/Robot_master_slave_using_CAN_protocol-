"""Trajectory persistence, timing and PC session regressions, without hardware."""
import json
import os
import tempfile
import unittest
from types import SimpleNamespace
from pathlib import Path
from unittest.mock import patch

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
import main as r
from tests.test_can_uart import state


def program(name="Gắp thử"):
    return dict(version=1, name=name, created_at="2026-11-28T12:00:00+07:00",
                metadata={"gripper_scale": 3}, samples=[[0, [0]*7], [100, [10, 5, -10, 5, -5, 10, 20]]])


class LibraryTests(unittest.TestCase):
    def test_atomic_save_list_load_delete(self):
        with tempfile.TemporaryDirectory() as directory:
            library = r.TrajectoryLibrary(directory)
            first = library.save(program()); second = library.save(program("Khác"))
            items, invalid = library.list()
            self.assertEqual((len(items), invalid), (2, 0))
            self.assertEqual(library.load(first)["samples"][-1][1][-1], 20)
            library.delete(first)
            self.assertEqual(library.list()[0][0]["id"], second)
            with self.assertRaises(ValueError): library.delete("../outside")
            Path(directory, "invalid.json").write_text("{}")
            self.assertEqual(library.list()[1], 1)
            with patch.object(r.os, "replace", side_effect=OSError("disk failure")):
                with self.assertRaises(OSError): library.save(program())
            self.assertEqual(len(list(Path(directory).glob(".record-*"))), 0)
            self.assertEqual(library.load(second)["name"], "Khác")

    def test_strict_samples_and_limits(self):
        for samples in ([], [[0, [0]*7]], [[1, [0]*7], [20, [0]*7]],
                        [[0, [0]*7], [0, [1]*7]], [[0, [0]*7], [151, [0]*7]],
                        [[0, [0]*7], [20, [999]*7]], [[0, [0]*7], [20, [float('nan')]*7]]):
            data = program(); data["samples"] = samples
            with self.assertRaises(ValueError): r.trajectory_validate(data)
        data = r.trajectory_validate(program())
        self.assertEqual(r.trajectory_pose(data["samples"], [0, 100], 50), (5, 3, -5, 3, -3, 5, 10))
        self.assertEqual(r.trajectory_pose(data["samples"], [0, 100], 10000), data["samples"][-1][1])


class TrajectorySessionTests(unittest.TestCase):
    def session(self):
        session = r.CanSession(); session.connect(True)
        session.update(state(trajectoryVersion=1, slaveTrack=1, recording=0, recordDrops=0,
                             playbackReady=0, gripperScale=3), 10)
        return session

    def sample(self, seq, tick, pose=(0,)*7, epoch=1):
        return r.record_decode(r.can_frame(f"R 123 {epoch} {seq} {tick} " + " ".join(map(str, pose))))

    def test_record_hold_wrap_finish_save_and_no_motion(self):
        s = self.session(); self.assertTrue(s.start_recording(False, 10))
        self.assertIn(b"START RECORD_HOLD", s.commands(10)[1][0])
        s.update(state(t=200, source="RECORD_HOLD", state="RECORDING", trajectoryVersion=1,
                       recording=1, recordDrops=0, gripperScale=3), 10.1)
        self.assertFalse(s.waiting)
        s.accept_record_sample(self.sample(0, 0xfffffff0), 10.1)
        s.accept_record_sample(self.sample(1, 4), 10.12)
        self.assertEqual(s.trajectory_snapshot()[:3], ("RECORDING", 2, 20))
        self.assertFalse(any(b"MOVE" in x or b"TRACK" in x for x in s.commands(10.13)[1]))
        self.assertTrue(s.finish_recording())
        self.assertEqual(s.commands(10.14)[1], [b"!\n"])
        document = r.trajectory_validate(s.recording_document("Đã ghi"))
        self.assertEqual(document["duration_ms"], 20)
        self.assertEqual(document["metadata"]["gripper_scale"], 3)
        s.connect(False); self.assertEqual(s.record_state, "DONE")

    def test_missing_or_bad_sample_aborts_and_cannot_save(self):
        for next_sequence, tick in ((2, 40), (1, 300), (0, 20)):
            s = self.session(); s.start_recording(False, 10); s.commands(10)
            s.accept_record_sample(self.sample(0, 0), 10.02)
            s.accept_record_sample(self.sample(next_sequence, tick), 10.04)
            self.assertEqual(s.record_state, "INTERRUPTED")
            self.assertEqual(s.commands(10.05)[1], [b"!\n"])
            with self.assertRaises(ValueError): s.recording_document("bad")
        line = bytearray(r.can_frame("R 123 1 0 0 0 0 0 0 0 0 0")); line[7] ^= 1
        with self.assertRaises(ValueError): r.record_decode(bytes(line))

    def test_record_timeout_disconnect_and_epoch_do_not_resume(self):
        s = self.session(); s.start_recording(False, 10); s.commands(10)
        s.accept_record_sample(self.sample(0, 0), 10.02)
        self.assertEqual(s.commands(10.23)[1], [b"!\n"])
        self.assertEqual(s.record_state, "INTERRUPTED")
        s.connect(False); s.connect(True)
        s.update(state(t=200, trajectoryVersion=1), 11)
        self.assertEqual(s.commands(11.1)[1], [])
        self.assertFalse(s.set_gripper_scale(3, 11.1))

    def test_playback_lead_timeline_finish_and_stop(self):
        s = self.session(); doc = r.trajectory_validate(program())
        self.assertTrue(s.play_trajectory(doc, 10))
        self.assertIn(b"START PLAYBACK", s.commands(10)[1][0])
        s.update(state(t=200, source="PLAYBACK", state="RUNNING", armed=1,
                       trajectoryVersion=1, slaveTrack=1, playbackReady=0), 10.1)
        self.assertTrue(any(b"TRACK 0 0 0 0 0 0 0 0 40" in x for x in s.commands(10.1)[1]))
        s.update(state(t=300, source="PLAYBACK", state="RUNNING", armed=1,
                       trajectoryVersion=1, slaveTrack=1, playbackReady=1), 10.2)
        self.assertTrue(any(b"TRACK" in x for x in s.commands(10.2)[1]))
        self.assertAlmostEqual(s.play_started, 10.2)
        s.update(state(t=400, source="PLAYBACK", state="RUNNING", armed=1,
                       trajectoryVersion=1, slaveTrack=1, playbackReady=1,
                       angles=[10, 5, 5, -10, 5, -5, 10, 20]), 10.35)
        self.assertEqual(s.commands(10.35)[1], [b"!\n"])
        self.assertIsNone(s.playback)
        self.assertIn("Playback complete", s.trajectory_message)
        s.connect(False); s.connect(True); s.update(state(), 12)
        self.assertEqual(s.commands(12.1)[1], [])

    def test_old_firmware_cannot_start_trajectory(self):
        s = r.CanSession(); s.connect(True); s.update(state(), 10)
        self.assertFalse(s.start_recording(False, 10))
        self.assertFalse(s.play_trajectory(r.trajectory_validate(program()), 10))

    def test_program_permission_preserves_estop_and_manual_modes(self):
        buttons = dict(masterStartCount=0, masterStopCount=0, masterStop=0,
                       masterEstop=0, slaveEstop=0, slavePermit=0, slaveButtonsFresh=1)
        for mode in ("RECORD_FOLLOW", "PLAYBACK"):
            for changes, allowed in (({}, True), ({"programReady": False}, False),
                                     ({"buttons": dict(buttons, slaveEstop=1)}, False),
                                     ({"buttons": dict(buttons, slaveButtonsFresh=0)}, False)):
                s = self.session()
                d = state(t=200, trajectoryVersion=1, slaveTrack=1, permitted=False,
                          programReady=True, slavePanelRequired=1, buttons=buttons)
                d.update(changes); s.update(d, 10.1)
                self.assertEqual(s.start(mode, 10.2), allowed)
        s = self.session()
        s.update(state(t=200, trajectoryVersion=1, slaveTrack=1, permitted=False,
                       programReady=True, slavePanelRequired=1, buttons=buttons), 10.1)
        self.assertFalse(s.start("MANUAL", 10.2))
        self.assertFalse(s.start("ENCODER", 10.2))
        self.assertEqual(s.commands(10.2)[1], [])

    def test_stop_cancels_asynchronous_program_load(self):
        s = self.session()
        gui = SimpleNamespace(closing=False, session=s, library_play_generation=s.generation,
                              log=lambda message: None)
        s.stop()  # STOP while the file worker is still loading a program.
        r.CanWindow.library_result(gui, "load", r.trajectory_validate(program()))
        self.assertFalse(s.lease)
        self.assertIsNone(s.playback)
        self.assertEqual(s.commands(10.1)[1], [b"!\n"])


if __name__ == "__main__": unittest.main()
