"""Two real UDP endpoints, fake USB boards. No hardware or tailnet required."""
import json
import socket
import time
import unittest
from unittest.mock import Mock

import main as r
from tests.test_can_uart import state


class Board:
    def __init__(self, gateway):
        self.gateway=gateway
        self.buf=bytearray()
        self.last=self.count=self.seq=0
        self.op=None
        self.ep=1
        self.writes=[]
        self.q=[0]*8
        self.online=True
        self.scale=1
        self.ready=False
        self.zero_revision=0
        self.button_flags=None
        self.master_stop_count=0
        self.encoder_pose=[5,-4,3,-2,1,0,9]
        self.encoder_valid=[0]*7
        self.home_started=None
        self.reason=0

    @property
    def in_waiting(self):
        now=time.monotonic()
        if self.online and now-self.last>=.02:
            self.last=now
            self.count+=20
            if self.gateway:
                if self.op=="HOME" and now-self.home_started>.2:
                    self.op=None;self.ep+=1;self.q=[0]*8;self.reason=1
                    if self.button_flags is not None:self.button_flags &= 13
                values=[11,self.ep,self.count,2 if self.op else 0,int(self.op=="HOME"),int(self.ready),22,1,0,1,1,
                        int(bool(self.op)),0,1,1,self.reason,r.NET_MODES.index(self.op or "MANUAL")]+self.q
                if self.button_flags is not None:
                    values.extend((1,self.button_flags))
                self.buf.extend(r.can_frame("G1 "+" ".join(map(str,values))))
            else:
                d=state(t=self.count,epoch=self.ep,encoderSourceV1=1,gripperScale=self.scale,
                        masterZero=2 if self.zero_revision else 0,masterZeroRevision=self.zero_revision,
                        state="RECORDING" if self.op else "LOCKED",source="SOURCE" if self.op else "ENCODER",
                        valid=list(self.encoder_valid))
                if self.button_flags is not None:
                    d["buttons"]=dict(masterStartCount=0,masterStopCount=self.master_stop_count,
                                      masterStop=0,masterEstop=self.button_flags,slaveEstop=0,
                                      slavePermit=0,slaveButtonsFresh=0)
                self.buf.extend(r.can_frame(json.dumps(d)))
                if self.op:
                    self.buf.extend(r.can_frame(f"R 123 {self.ep} {self.seq} {self.count} " + " ".join(map(str,self.encoder_pose))))
                    self.seq+=1
        return len(self.buf)

    def read(self,n):
        data=bytes(self.buf[:n]);del self.buf[:n]
        return data

    def write(self,data):
        self.writes.append(data)
        if data.startswith(b"!"):
            self.ep+=1;self.op=None;self.ready=False
            if self.gateway and self.button_flags is not None:
                self.button_flags &= 13  # Keep program readiness and the physical E-stop contact.
        else:
            parts=r.can_payload(data).decode().split()
            if int(parts[2])!=self.ep:return len(data)
            if parts[4]=="START":
                self.op=parts[6] if parts[5]=="RESUME" else parts[5];self.seq=0
                self.reason=0
                if self.op=="HOME":self.home_started=time.monotonic()
                if self.gateway and self.button_flags is not None and self.button_flags & 4:
                    self.button_flags |= 2
            if parts[4]=="FAULT" and self.gateway and self.button_flags is not None:
                self.button_flags &= 9; self.op=None; self.ep+=1
            if parts[4] in ("MOVE","TRACK"):
                self.q=list(map(int,parts[5:13]));self.ready=parts[4]=="TRACK"
            if parts[4]=="GRIP_SCALE":self.scale=float(parts[5])
            if parts[4]=="ZERO_MASTER" and not self.op:self.zero_revision+=1
        return len(data)

    def close(self):pass


class InternetTests(unittest.TestCase):
    def until(self,fn):
        end=time.monotonic()+3
        while not fn():
            if time.monotonic()>=end:
                self.fail(f"Timeout: master={self.m.last_reason}/{self.m.op}, slave={self.s.last_reason}/{self.s.op}")
            time.sleep(.01)

    def setUp(self):
        with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as sock:
            sock.bind(("127.0.0.1",0));port=sock.getsockname()[1]
        self.esp,self.gateway=Board(False),Board(True)
        self.port=port
        self.app=r.CanSession()
        self.s=r.InternetRobotThread("slave","B","127.0.0.2","127.0.0.1",port,r.CanSession(),lambda:self.gateway)
        self.m=r.InternetRobotThread("master","A","127.0.0.1","127.0.0.2",port,self.app,lambda:self.esp)
        self.s.start();self.m.start()
        self.addCleanup(self.shutdown)
        self.until(lambda:self.m.src and self.m.g and self.s.partner)

    def shutdown(self):
        self.m.stop();self.s.stop()
        self.assertTrue(self.m.wait(2000));self.assertTrue(self.s.wait(2000))

    def grant(self):
        self.s.permit_request.set()
        self.until(lambda:self.app.data and self.app.data["permitted"])

    def test_record_follow_and_link_loss(self):
        self.assertFalse(self.app.start("ENCODER"))
        self.assertEqual(self.gateway.writes,[])
        self.grant()
        self.assertTrue(self.app.start_recording(True))
        self.until(lambda:self.app.trajectory_snapshot()[1]>=4)
        self.until(lambda:self.gateway.q==[5,-4,-4,3,-2,1,0,9])
        # Lose only Master -> Slave data. The slave watchdog is independent.
        self.m.packet=Mock(return_value=0)
        self.until(lambda:not self.gateway.op and not self.s.permit)
        self.assertIn(b"!\n",self.gateway.writes)
        self.until(lambda:not self.app.lease)

    def test_record_without_peer(self):
        self.s.stop()
        self.assertTrue(self.s.wait(2000))
        self.until(lambda:self.app.data and not self.app.data["slave"])
        self.assertTrue(self.app.start_recording(False))
        self.until(lambda:self.app.trajectory_snapshot()[1]>=5)
        self.assertFalse(any(b"START " in w for w in self.gateway.writes))
        self.assertTrue(self.app.finish_recording())

    def test_zero_master_stays_on_master_uart(self):
        self.until(lambda:self.app.master_zero_status()[0])
        self.assertTrue(self.app.request_master_zero())
        self.until(lambda:self.app.data.get("masterZero") == 2)
        self.assertEqual(len(self.esp.writes), 1)
        self.assertIn(b" ZERO_MASTER*", self.esp.writes[0])
        self.assertFalse(self.app.lease)
        self.assertEqual(self.gateway.writes, [])

    def test_physical_slave_permission_and_master_stop_over_internet(self):
        self.esp.button_flags=0
        self.gateway.button_flags=0
        self.until(lambda:self.app.data.get("buttons", {}).get("slaveButtonsFresh"))
        self.assertFalse(self.app.start("AUTO"))
        self.gateway.button_flags=2
        self.until(lambda:self.app.data.get("permitted"))
        self.assertTrue(self.app.start("AUTO"))
        self.until(lambda:self.gateway.op=="AUTO" and self.m.remote_started)
        self.esp.button_flags=1
        self.until(lambda:not self.gateway.op and not self.app.lease)
        self.esp.button_flags=0
        self.until(lambda:not self.app.data["buttons"]["masterEstop"])
        self.assertFalse(self.app.start("AUTO"))

    def test_nano_estop_blocks_start_while_video_continues(self):
        self.gateway.button_flags=1
        self.until(lambda:self.app.data.get("buttons", {}).get("slaveEstop") == 1)
        video_port=self.port+1
        received=r.FrameMailbox()
        receiver=r.VideoReceiveThread(self.m.video_state,received,"127.0.0.2",video_port,"127.0.0.1")
        camera=r.CameraThread(self.s.video_state,r.FrameMailbox(),"127.0.0.1",video_port,
                              bytes.fromhex(self.s.nonce),-1,82,12,1280,"127.0.0.2",capture_height=720)
        for worker in (receiver,camera):
            worker.start()
            self.addCleanup(worker.wait,2000)
            self.addCleanup(worker.stop)
        self.until(lambda:received.updated>0)
        frame, timestamp=received.take()
        self.assertEqual((frame.width(),frame.height()), (1280,720))
        self.assertFalse(self.app.start("AUTO"))
        self.assertFalse(self.gateway.op)
        self.s.session.stop()
        self.until(lambda:self.s.last_reason=="STOP requested on this app")
        self.until(lambda:received.updated>timestamp)
        self.assertEqual(self.gateway.writes.count(b"!\n"),1)
        self.assertEqual(self.gateway.button_flags,1)
        self.gateway.button_flags=0
        self.until(lambda:self.app.data.get("buttons", {}).get("slaveEstop") == 0)
        self.assertFalse(self.app.start("AUTO"))
        self.gateway.button_flags=2
        self.until(lambda:self.app.data.get("permitted"))
        self.assertTrue(self.app.start("AUTO"))
        self.until(lambda:self.gateway.op=="AUTO" and self.m.remote_started)
        self.gateway.button_flags=1
        self.until(lambda:not self.gateway.op and not self.app.lease)
        self.assertIn("A4 open", self.s.last_reason)
        self.assertFalse(self.app.start("AUTO"))

    def test_hold_without_grant_and_playback(self):
        self.assertTrue(self.app.start_recording(False))
        self.until(lambda:self.app.trajectory_snapshot()[1]>=5)
        self.assertTrue(self.app.finish_recording())
        doc=r.trajectory_validate(self.app.recording_document("Internet"))
        self.assertFalse(any(b"START " in w for w in self.gateway.writes))
        self.app.discard_recording(True)
        self.until(lambda:not self.m.op and self.m.src["state"]=="LOCKED")
        self.until(lambda:self.app.data.get("programReady") and self.app.data["state"]=="LOCKED")
        self.assertTrue(self.app.play_trajectory(doc), self.app.start_block_reason("PLAYBACK"))
        self.until(lambda:any(b" TRACK " in w for w in self.gateway.writes))
        self.until(lambda:not self.gateway.op and not self.app.lease)

    def test_manual_stop_revokes_old_session(self):
        self.grant();self.assertTrue(self.app.start("MANUAL"))
        self.until(lambda:self.gateway.op=="MANUAL" and self.m.remote_started)
        self.assertTrue(self.app.set_pose([1, 70, -70, 4, 5, 6, 7]))
        self.until(lambda:self.gateway.q==[1, 70, 70, -70, 4, 5, 6, 7])
        sid=self.s.sid
        self.s.halt_request.set()
        self.until(lambda:not self.app.lease and not self.gateway.op)
        self.assertNotEqual(self.s.sid,sid)
        self.assertFalse(self.app.start("MANUAL"))

    def test_programs_without_app_or_nano_permit_and_repeat(self):
        self.esp.button_flags=0; self.gateway.button_flags=4
        self.until(lambda:self.app.data.get("programReady") and self.app.data.get("buttons",{}).get("slaveButtonsFresh"))
        self.assertFalse(self.app.data["permitted"])
        self.assertFalse(self.app.start("MANUAL"))
        self.assertTrue(self.app.start_recording(True))
        self.until(lambda:self.app.trajectory_snapshot()[1]>=5)
        self.assertTrue(self.app.finish_recording())
        doc=r.trajectory_validate(self.app.recording_document("Không cần cho phép"))
        self.app.discard_recording(True)
        for _ in range(2):
            self.until(lambda:self.app.data["state"]=="LOCKED" and self.app.data.get("programReady") and not self.app.stop_requested)
            self.assertTrue(self.app.play_trajectory(doc), self.app.start_block_reason("PLAYBACK"))
            self.until(lambda:self.m.remote_started)
            self.until(lambda:not self.app.lease and not self.gateway.op)
        self.assertEqual(self.gateway.button_flags,4)
        self.assertFalse(self.s.permit)
        self.assertFalse(self.app.start("MANUAL"))

    def test_program_link_loss_and_estop_require_fresh_rearm(self):
        self.esp.button_flags=0; self.gateway.button_flags=4
        self.until(lambda:self.app.data.get("programReady") and self.app.data.get("buttons",{}).get("slaveButtonsFresh"))
        self.assertTrue(self.app.start_recording(True))
        self.until(lambda:self.app.trajectory_snapshot()[1]>=5)
        packet=self.m.packet; self.m.packet=Mock(return_value=0)
        self.until(lambda:not self.gateway.op and self.s.program_blocked)
        self.m.packet=packet
        self.until(lambda:not self.app.lease and not self.app.data.get("programReady"))
        self.assertFalse(self.app.start_recording(True))
        self.gateway.button_flags=6  # A new physical PERMIT press clears Nano's fault latch.
        self.until(lambda:self.app.data.get("programReady") and self.app.data.get("permitted"))
        self.assertFalse(self.gateway.op)
        self.assertTrue(self.app.start_recording(True))
        self.until(lambda:self.gateway.op=="RECORD_FOLLOW" and self.m.remote_started)
        self.gateway.button_flags=1
        self.until(lambda:not self.app.lease and not self.gateway.op)
        self.gateway.button_flags=0
        self.until(lambda:self.app.data["buttons"]["slaveEstop"]==0)
        self.assertFalse(self.app.start_recording(True))
        self.assertFalse(self.app.data.get("programReady"))

    def test_auto_stops_when_gateway_status_disappears(self):
        self.grant()
        self.assertTrue(self.app.start("AUTO"))
        self.until(lambda:self.gateway.op=="AUTO" and self.m.remote_started)
        self.assertFalse(any(b" MOVE " in w for w in self.gateway.writes))
        self.gateway.online=False
        self.until(lambda:not self.gateway.op and not self.app.lease)
        self.assertFalse(self.s.permit)

    def test_encoder_resume_rebases_changed_master_without_home(self):
        self.esp.button_flags=0;self.gateway.button_flags=14
        self.until(lambda:self.app.data.get("resumeV1") and self.app.data.get("permitted"))
        self.assertTrue(self.app.start("ENCODER"))
        self.until(lambda:self.gateway.q==[5,-4,-4,3,-2,1,0,9])
        packet=self.m.packet;self.m.packet=Mock(return_value=0)
        self.until(lambda:not self.gateway.op and self.s.program_blocked)
        self.m.packet=packet
        self.until(lambda:self.app.recovery_snapshot() is not None and not self.app.lease)
        held=list(self.gateway.q)
        self.esp.encoder_pose=[25,-4,3,-2,1,0,9]
        self.assertFalse(self.app.resume_recovery())
        before=len(self.gateway.writes)
        time.sleep(.15)
        self.assertFalse(any(b"START " in c for c in self.gateway.writes[before:]))
        self.gateway.button_flags=14
        self.s.permit_request.set()
        self.until(lambda:self.app.data.get("permitted") and not self.app.recovery_block_reason())
        self.assertTrue(self.app.resume_recovery())
        self.until(lambda:self.m.remote_started and self.gateway.op=="ENCODER")
        self.until(lambda:self.m.mapping_offset is not None)
        self.assertEqual(self.gateway.q,held)
        self.assertTrue(any(b"START RESUME ENCODER" in c for c in self.gateway.writes[before:]))
        self.assertFalse(any(b"START HOME" in c for c in self.gateway.writes[before:]))
        self.esp.encoder_pose[0]=30
        self.until(lambda:self.gateway.q[0]==held[0]+5)
        self.esp.encoder_valid[0]=3
        self.until(lambda:self.app.recovery_snapshot() is not None and not self.gateway.op and
                   self.m.op is None and self.m.stop_sid is None and self.m.src["state"]=="LOCKED" and
                   self.app.data["state"]=="LOCKED")
        self.gateway.button_flags=14
        self.s.permit_request.set()
        self.until(lambda:self.app.data.get("permitted") and not self.app.recovery_block_reason(home=True))
        self.assertFalse(self.app.resume_recovery())
        self.assertTrue(self.app.home_recovery())
        self.until(lambda:any(b"START HOME" in c for c in self.gateway.writes[before:]))
        self.until(lambda:not self.gateway.op and not self.app.lease)
        self.assertEqual(self.gateway.q,[0]*8)
        self.assertIsNone(self.app.recovery_snapshot())

    def test_playback_outage_resumes_without_starting_from_zero(self):
        from tests.test_recovery import document
        self.esp.button_flags=0;self.gateway.button_flags=12
        self.until(lambda:self.app.data.get("resumeV1") and self.app.data.get("programReady"))
        self.assertTrue(self.app.play_trajectory(document()))
        self.until(lambda:self.app.play_checkpoint_ms>=200)
        packet=self.m.packet;self.m.packet=Mock(return_value=0)
        self.until(lambda:not self.gateway.op and self.s.program_blocked)
        self.m.packet=packet
        self.until(lambda:self.app.recovery_snapshot() is not None and not self.app.lease)
        cursor=self.app.recovery_snapshot()["elapsed_ms"]
        self.assertGreaterEqual(cursor,200)
        time.sleep(.15)
        self.assertEqual(self.app.recovery_snapshot()["elapsed_ms"],cursor)
        before=len(self.gateway.writes)
        self.gateway.button_flags=14
        self.s.permit_request.set()
        self.until(lambda:self.app.data.get("permitted") and not self.app.recovery_block_reason())
        self.assertTrue(self.app.resume_recovery())
        self.until(lambda:any(b"START RESUME PLAYBACK" in c for c in self.gateway.writes[before:]))
        self.until(lambda:not self.gateway.op and not self.app.lease)
        self.assertEqual(self.gateway.q[0],50)
        self.assertIsNone(self.app.recovery_snapshot())
        self.assertFalse(any(b"START HOME" in c or b"START PLAYBACK" in c for c in self.gateway.writes[before:]))


class DatagramTests(unittest.TestCase):
    def test_pending_pose_is_latest_and_stop_invalidates_replays(self):
        worker=r.InternetRobotThread("slave","test","127.0.0.2","127.0.0.1",15060,r.CanSession())
        worker.partner="a"*32
        worker.uart=Board(True)
        worker.op="MANUAL"
        worker.permit=True
        worker.challenges={9:10.0}
        fields=dict(p="R6NET",v=1,type="POSE",nonce=worker.partner,sid=worker.sid,
                    echo=9,mode="MANUAL")
        def deliver(seq,angle,now,**override):
            packet=dict(fields,seq=seq,n=seq,q=[angle]*7)
            packet.update(override)
            worker.receive_packet(json.dumps(packet).encode(),now)
        deliver(10,1,10.1)
        deliver(11,2,10.2)
        deliver(10,1,10.25)
        deliver(12,3,10.51)  # expired challenge
        self.assertEqual(worker.target,(2,)*7)
        self.assertEqual(worker.uart.writes,[])
        self.assertIn("MOVE 2 2 2 2 2 2 2 2",worker.pending_board_pose)
        deliver(3,0,10.52,type="STOP")  # STOP takes precedence over sequence
        self.assertIsNone(worker.pending_board_pose)
        self.assertFalse(worker.permit)
        deliver(13,4,10.53)
        self.assertFalse(worker.op)
        self.assertIsNone(worker.pending_board_pose)
