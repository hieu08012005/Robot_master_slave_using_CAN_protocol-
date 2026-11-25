#include "test_master.h"
#include "test_config.h"
#include "slave_state.h"
#include "startup_gate.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    test_master_t master;
    slave_state_t slave;
    assembly_t assembly;
    uint8_t accepted;
    uint32_t poses,hbs,stops;
    bool send_status,drop_move;
} rig_t;
static void status(rig_t *r,uint32_t now){
    uint8_t d[8]={PROTOCOL_VERSION,(uint8_t)r->slave.token,(uint8_t)(r->slave.token>>8),
      (uint8_t)r->slave.armed,r->slave.reason,r->accepted,0,1};
    assert(test_master_status(&r->master,d,now));
}
static void init(rig_t *r,uint32_t now){
    memset(r,0,sizeof(*r));r->send_status=true;
    test_master_init(&r->master,now);slave_init(&r->slave,0x2345);assembly_reset(&r->assembly);
    status(r,now);
}
static void send_frame(rig_t *r,const test_frame_t *f,uint32_t now){
    assert(f->length<=8);
    if(f->kind==TEST_SEND_STOP){
        assert(f->id==CAN_STOP && f->length==2 && f->data[0]==0xE5 && f->data[1]==0x7A);
        (void)slave_lock(&r->slave,LOCK_STOP);r->slave.heartbeat_seen=false;
        assembly_reset(&r->assembly);r->stops++;
    }else if(f->kind==TEST_SEND_HEARTBEAT){
        assert(f->id==CAN_HEARTBEAT && f->length==4 && f->data[0]==PROTOCOL_VERSION);
        assert(slave_heartbeat(&r->slave,(uint16_t)f->data[1]|((uint16_t)f->data[2]<<8),f->data[3],now));
        r->hbs++;
    }else{
        assert(f->kind==TEST_SEND_FRAGMENT && f->id==CAN_MOVE);
        assert(r->master.mode==TEST_RUNNING || r->master.mode==TEST_STARTING);
        if(!r->drop_move){
            pose_t p;
            int result=assembly_feed(&r->assembly,f->data,f->length,r->slave.token,now,&p);
            assert(result>=0);
            if(result==1){
                assert(slave_accept_pose(&r->slave,&p,true,now));r->poses++;r->accepted=r->assembly.sequence;
                assert(pose_valid(&p));
                assert(p.angle[1]==p.angle[2]);
            }
        }
    }
}
static void tick(rig_t *r,uint32_t now){
    if(slave_watchdog(&r->slave,now))assembly_reset(&r->assembly);
    if(r->send_status && now%100U==0)status(r,now);
    test_frame_t f;
    if(test_master_next(&r->master,now,&f)){
        send_frame(r,&f,now);test_master_sent(&r->master,&f,now);
    }
    (void)slave_step(&r->slave,now);
}
static void limits_and_profile(void){
    const int16_t zero[8]={83,100,100,83,82,82,82,84};
    const int8_t dir[8]={1,-1,1,1,1,1,1,1};
    const int16_t lo[8]={3,60,40,40,9,5,8,8},hi[8]={200,130,130,150,173,160,171,171};
    assert(test_profile_valid());
    bool positive[8]={false},negative[8]={false};
    pose_t p;
    for(uint8_t step=0;step<TEST_PROFILE_STEPS;step++){
        assert(test_profile_pose(step,&p));assert(pose_valid(&p));
        unsigned logical_moving=0;
        for(uint8_t j=0;j<8;j++){
            int angle=zero[j]+dir[j]*p.angle[j];
            assert(angle>=lo[j] && angle<=hi[j] && angle>=0 && angle<=180);
            int amplitude=j==7?TEST_GRIPPER_DEG:TEST_JOINT_DEG;
            assert(p.angle[j]>=-amplitude && p.angle[j]<=amplitude);
            if(p.angle[j]>0)positive[j]=true;
            if(p.angle[j]<0)negative[j]=true;
            if(p.angle[j] && j!=2)logical_moving++;
        }
        assert(logical_moving==((step&1U)?1U:0U));
        assert(p.angle[2]==p.angle[1]);
    }
    for(uint8_t j=0;j<8;j++)assert(positive[j] && negative[j]);
    assert(!test_profile_pose(TEST_PROFILE_STEPS,&p));
}
static void full_cycle(uint32_t base){
    rig_t r;init(&r,base);
    for(uint32_t t=0;t<1000;t++)tick(&r,base+t);
    assert(r.master.mode==TEST_LOCKED && !r.slave.armed && r.poses==0);
    status(&r,base+1000);assert(test_master_start(&r.master,base+1000));
    for(uint32_t t=1000;t<1200;t++)tick(&r,base+t);
    assert(r.master.mode==TEST_RUNNING && r.slave.armed && r.poses>0);
    bool visited[TEST_PROFILE_STEPS]={false};
    for(uint32_t t=1200;t<1200+TEST_HOLD_MS*(TEST_PROFILE_STEPS+1U);t++){
        tick(&r,base+t);
        assert(r.master.mode==TEST_RUNNING && r.slave.armed);
        uint8_t step=r.master.profile_step;visited[step]=true;
        // Wait 1 second into a step: actual slave interpolation must reach it.
        if((uint32_t)(base+t-r.master.step_at)==1000U){
            pose_t expected;assert(test_profile_pose(step,&expected));
            assert(!memcmp(r.slave.current,expected.angle,sizeof(r.slave.current)));
        }
    }
    for(uint8_t step=0;step<TEST_PROFILE_STEPS;step++)assert(visited[step]);
    assert(r.poses>800 && r.hbs>800); // Exercises sequence wrap at 10 Hz.
    uint32_t now=base+1200+TEST_HOLD_MS*(TEST_PROFILE_STEPS+1U);
    test_master_stop(&r.master,TEST_USER_STOP);
    int16_t held[8];memcpy(held,r.slave.current,sizeof(held));
    uint32_t poses=r.poses;
    for(uint32_t t=0;t<700;t++)tick(&r,now+t);
    assert(r.master.mode==TEST_LOCKED && !r.slave.armed && r.poses==poses);
    assert(!memcmp(held,r.slave.current,sizeof(held)));
    // Fresh status alone never resumes. New START sends HB plus a new valid MOVE.
    status(&r,now+700);assert(test_master_start(&r.master,now+700));
    for(uint32_t t=700;t<950;t++)tick(&r,now+t);
    assert(r.master.mode==TEST_RUNNING && r.slave.armed && r.poses>poses);
    for(uint32_t t=950;t<1200;t++)tick(&r,now+t);
    assert(r.poses>poses && r.master.mode==TEST_RUNNING);
}
static void start_running(rig_t *r){
    init(r,0);assert(test_master_start(&r->master,0));
    for(uint32_t t=0;t<100;t++)tick(r,t);
    assert(r->slave.armed);status(r,100);
    for(uint32_t t=100;t<300;t++)tick(r,t);
    assert(r->master.mode==TEST_RUNNING && r->poses>0);
}
static void faults(void){
    rig_t r;test_frame_t f;
    start_running(&r);r.send_status=false;
    for(uint32_t now=300;now<900;now++)tick(&r,now);
    assert(r.master.mode==TEST_LOCKED && !r.slave.armed);
    assert(r.master.reason==TEST_STATUS_TIMEOUT);
    start_running(&r);r.drop_move=true;
    for(uint32_t now=300;now<1000;now++)tick(&r,now);
    assert(!r.slave.armed && r.master.mode==TEST_LOCKED); // Slave MOVE watchdog, even with HB.
    start_running(&r);
    uint16_t old=r.master.token;slave_init(&r.slave,(uint16_t)(old+1));status(&r,300);
    assert(r.master.mode==TEST_LOCKED && r.master.reason==TEST_SESSION_CHANGED);
    for(uint32_t now=300;now<600;now++)tick(&r,now);
    assert(r.master.mode==TEST_LOCKED);
    start_running(&r);test_master_stop(&r.master,TEST_CAN_FAULT);
    for(uint32_t now=300;now<500;now++)tick(&r,now);
    assert(r.master.mode==TEST_LOCKED && !r.slave.armed);
    init(&r,0);
    uint8_t bad[8]={PROTOCOL_VERSION,0x45,0x23,0,LOCK_PWM,0,0,0};
    assert(test_master_status(&r.master,bad,0));assert(!test_master_start(&r.master,0));
    bad[7]=1;bad[6]=1;assert(test_master_status(&r.master,bad,0));assert(!test_master_start(&r.master,0));
    init(&r,0);assert(!test_master_start(&r.master,300)); // Stale status.
    start_running(&r);
    // A busy SPI/CAN TX queue cannot release a stale packet later.
    bool saw_fragment=false;
    for(uint32_t now=300;now<700;now++){
        if(now%100U==0)status(&r,now);
        if(test_master_next(&r.master,now,&f)){
            if(r.master.mode==TEST_LOCKED)break;
            if(f.kind==TEST_SEND_HEARTBEAT){send_frame(&r,&f,now);test_master_sent(&r.master,&f,now);}
            else if(f.kind==TEST_SEND_FRAGMENT)saw_fragment=true; // Do not accept MOVE into TX.
        }
    }
    assert(saw_fragment);
    assert(r.master.mode==TEST_LOCKED && r.master.reason==TEST_CAN_FAULT);
    assert(r.master.packet_len==0);
}
static void automatic_boot(void){
    rig_t r;init(&r,0);startup_gate_t g;startup_gate_init(&g,true);
    unsigned starts=0;
    for(uint32_t t=0;t<7000;t++){
        bool ready=r.master.has_status && (uint32_t)(t-r.master.status_at)<300
            && !r.master.slave_armed && r.master.pwm_ok && !r.master.slave_error;
        if(startup_gate_tick(&g,ready,t,TEST_AUTO_START_WAIT_MS)){
            assert(test_master_start(&r.master,t));starts++;
        }
        tick(&r,t);
        if(t<3000)assert(!r.slave.armed && r.poses==0);
        if(t>=3200 && t<6000){
            assert(r.slave.armed && r.master.mode==TEST_RUNNING);
            for(unsigned j=0;j<8;j++)assert(r.slave.current[j]==0); // Initial HOME hold.
        }
    }
    assert(starts==1 && r.slave.current[0]==TEST_JOINT_DEG);
    test_master_stop(&r.master,TEST_USER_STOP);startup_gate_cancel(&g);
    for(uint32_t t=7000;t<12000;t++){
        tick(&r,t);assert(!startup_gate_tick(&g,true,t,TEST_AUTO_START_WAIT_MS));
    }
    assert(r.master.mode==TEST_LOCKED && !r.slave.armed);
}
int main(void){
    limits_and_profile();full_cycle(0);full_cycle(UINT32_MAX-2000U);faults();automatic_boot();
    puts("PASS: no-button angle master -> real slave CAN auto-start; all axes +/- within original limits; CRC/session/watchdog/interpolation, STOP/START, busy TX, sequence/millis wrap");
}
