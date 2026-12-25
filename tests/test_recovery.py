"""Explicit fault recovery: no HOME/replay until the operator chooses an action."""
import os
os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
import unittest
import main as r
from tests.test_can_uart import state


def document():
    return r.trajectory_validate(dict(version=1, name="Recovery", created_at="2026-12-22",
        metadata={}, samples=[[t, [t//20, 0, 0, 0, 0, 0, 0]] for t in range(0, 1001, 100)]))


def ready(**changes):
    d=state(trajectoryVersion=1, slaveTrack=1, resumeV1=1, slaveReason=2)
    d.update(changes)
    return d


class RecoveryTests(unittest.TestCase):
    def playback(self):
        s=r.CanSession(); s.connect(True); s.update(ready(),10)
        self.assertTrue(s.play_trajectory(document(),10))
        s.commands(10)
        s.update(ready(t=200, state="RUNNING", source="PLAYBACK", armed=1, playbackReady=1),10.2)
        s.commands(10.2)
        s.commands(10.46)
        s.update(ready(t=300, state="RUNNING", source="PLAYBACK", armed=1, playbackReady=1,
                       ack=s.seq, angles=[15,0,0,0,0,0,0,0]),10.5)
        return s

    def test_playback_freezes_confirmed_cursor_and_waits_for_new_start(self):
        s=self.playback()
        self.assertTrue(s.begin_recovery("Mất mạng",11.1))
        checkpoint=s.recovery_snapshot()
        self.assertEqual(checkpoint["elapsed_ms"],300)
        self.assertEqual(s.commands(20)[1],[])
        self.assertFalse(s.play_trajectory(document(),20))
        s.connect(False); s.connect(True)
        s.update(ready(t=400, epoch=2, angles=[16,0,0,0,0,0,0,0]),21)
        self.assertEqual(s.commands(21)[1],[])
        self.assertTrue(s.resume_recovery(21.1))
        commands=s.commands(21.1)[1]
        self.assertIn(b"START RESUME PLAYBACK",commands[0])
        self.assertIsNone(s.play_started)
        s.update(ready(t=500, epoch=2, state="RUNNING",source="PLAYBACK",armed=1,playbackReady=0),21.2)
        commands=s.commands(21.2)[1]
        self.assertTrue(any(b"TRACK 15 0 0 0 0 0 0 0 40" in c for c in commands))
        s.update(ready(t=600, epoch=2,state="RUNNING",source="PLAYBACK",armed=1,playbackReady=1),25)
        s.commands(25)
        self.assertEqual(s.play_started,25)
        self.assertEqual(s.play_offset_ms,300)
        self.assertIsNone(s.recovery_snapshot())

    def test_home_is_separate_and_does_not_require_healthy_master_encoders(self):
        s=self.playback();s.begin_recovery("MAG_WEAK",10.6)
        s.update(ready(t=400,epoch=2,valid=[3,0,0,0,0,0,0]),12)
        self.assertFalse(s.resume_recovery(12))
        self.assertTrue(s.home_recovery(12))
        self.assertEqual(s.selected,"HOME")
        self.assertIn(b"START HOME",s.commands(12)[1][0])
        self.assertIsNone(s.playback)
        self.assertFalse(any(b"TRACK" in c or b"MOVE" in c for c in s.commands(12.1)[1]))
        s.update(ready(t=500,epoch=3,source="HOME",why="HOME_COMPLETE",angles=[0]*8),13)
        self.assertFalse(s.lease)
        self.assertIsNone(s.recovery_snapshot())
        self.assertEqual(s.commands(13)[1],[])

    def test_encoder_error_latches_and_requires_manual_slave_permission(self):
        s=r.CanSession();s.connect(True);s.update(ready(),10)
        self.assertTrue(s.start("ENCODER",10));s.commands(10)
        s.update(ready(t=200,state="RUNNING",source="ENCODER",armed=1,valid=[3,0,0,0,0,0,0]),10.1)
        self.assertEqual(s.recovery_snapshot()["mode"],"ENCODER")
        self.assertEqual(s.commands(10.2)[1],[b"!\n"])
        buttons=dict(masterStartCount=0,masterStopCount=0,masterStop=0,masterEstop=0,
                     slaveEstop=0,slavePermit=0,slaveButtonsFresh=1)
        s.update(ready(t=300,epoch=2,permitted=False,programReady=False,buttons=buttons),11)
        self.assertFalse(s.resume_recovery(11.1))
        self.assertEqual(s.commands(11.1)[1],[])
        s.update(ready(t=400,epoch=2,permitted=True,buttons=dict(buttons,slavePermit=1)),11.2)
        self.assertTrue(s.resume_recovery(11.2))
        self.assertIn(b"START RESUME ENCODER",s.commands(11.2)[1][0])

    def test_new_controller_boot_blocks_resume_but_allows_explicit_home(self):
        s=self.playback();s.begin_recovery("UART",11)
        s.update(ready(boot=999,t=400),12)
        self.assertFalse(s.resume_recovery(12))
        self.assertTrue(s.home_recovery(12))

    def test_old_firmware_stays_paused_and_stop_discards_checkpoint(self):
        s=self.playback();s.begin_recovery("UART",11)
        s.update(ready(t=400,resumeV1=0),12)
        self.assertFalse(s.resume_recovery(12));self.assertFalse(s.home_recovery(12))
        s.stop(rearm=False)
        self.assertIsNone(s.recovery_snapshot())
        self.assertEqual(s.commands(12)[1],[b"!\n"])
        self.assertEqual(s.commands(12.1)[1],[])

    def test_repeated_network_snapshot_cannot_advance_playback_checkpoint(self):
        s=self.playback()
        s.update(ready(t=400,state="RUNNING",source="PLAYBACK",armed=1,playbackReady=1,motionStamp=123),10.6)
        cursor=s.play_checkpoint_ms
        s.update(ready(t=500,state="RUNNING",source="PLAYBACK",armed=1,playbackReady=1,motionStamp=123),10.9)
        self.assertEqual(s.play_checkpoint_ms,cursor)


if __name__=="__main__":unittest.main()
