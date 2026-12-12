#include "protocol.h"
#include "slave_state.h"
#include "master_control.h"
#include "app_config.h"
#include "startup_gate.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int transmit(assembly_t *a,const uint8_t *packet,size_t n,uint16_t token,uint8_t seq,uint32_t now,pose_t *out,int missing){
    int result=0;
    for(size_t pos=0;pos<n;pos+=4){
        uint8_t count=n-pos>4?4:(uint8_t)(n-pos),idx=(uint8_t)(pos/4);
        uint8_t d[8]={(uint8_t)token,(uint8_t)(token>>8),seq,(uint8_t)(idx|(pos+count==n?0x80:0))};
        memcpy(d+4,packet+pos,count);
        if(idx==missing)continue;
        int r=assembly_feed(a,d,count+4,token,now+(uint32_t)idx*3,out);
        if(r)result=r;
    }
    return result;
}
static void protocol_tests(void){
    pose_t p={{97,70,70,-70,91,78,-74,87},10},out;
    uint8_t packet[WIRE_CAP];size_t len=pose_packet(&p,packet);assert(len);
    char text[TEXT_CAP];assert(pose_text(&p,text,sizeof(text)));
    assert(!strcmp(text,"MOVE 97 70 70 -70 91 78 -74 87 10\n"));
    assert(text_crc((const uint8_t*)"123456789",9)==0x29B1);
    const char *invalid[]={"MOVE 0 0 1 0 0 0 0 0 10\n","MOVE 98 0 0 0 0 0 0 0 10\n","MOVE 0 0 0 0 0 0 0 0 4\n",
       "MOVE 0 0 0 0 0 0 0 0 10\nX","MOVE 0 0 0 0 0 0 0 0 10","MOVE 999999999999 0 0 0 0 0 0 0 10\n",
       "MOVE 0 0 0 0 0 0 0 0 10 0\n","MOVE 0  0 0 0 0 0 0 0 10\n",
       "MOVE 0 -71 -71 0 0 0 0 0 10\n","MOVE 0 71 71 0 0 0 0 0 10\n",
       "MOVE 0 0 0 -71 0 0 0 0 10\n","MOVE 0 0 0 71 0 0 0 0 10\n"};
    for(size_t i=0;i<sizeof(invalid)/sizeof(*invalid);i++)assert(!pose_parse((const uint8_t*)invalid[i],strlen(invalid[i]),&out));
    assembly_t a;assembly_reset(&a);
    assert(transmit(&a,packet,len,123,255,10,&out,-1)==1);assert(!memcmp(p.angle,out.angle,sizeof(p.angle)));
    assert(transmit(&a,packet,len,123,255,100,&out,-1)==0); // duplicate
    assert(transmit(&a,packet,len,123,0,200,&out,-1)==1); // wrap
    assert(transmit(&a,packet,len,123,254,300,&out,-1)==0); // old
    for(size_t bit=0;bit<len*8;bit++){
        assembly_reset(&a);packet[bit/8]^=(uint8_t)(1U<<(bit%8));
        assert(transmit(&a,packet,len,123,1,0,&out,-1)!=1);
        packet[bit/8]^=(uint8_t)(1U<<(bit%8));
    }
    for(int missing=0;missing<(int)((len+3)/4);missing++){
        assembly_reset(&a);assert(transmit(&a,packet,len,123,1,0,&out,missing)!=1);
        assert(transmit(&a,packet,len,123,2,200,&out,-1)==1);
    }
    assembly_reset(&a);uint8_t d[8]={123,0,1,0};memcpy(d+4,packet,4);
    assert(assembly_feed(&a,d,8,124,0,&out)==0 && !a.active); // previous arm session
    assert(assembly_feed(&a,d,8,123,0,&out)==0 && a.active);
    d[3]=1;memcpy(d+4,packet+4,4);assert(assembly_feed(&a,d,8,123,151,&out)!=1 && !a.active);
    assembly_reset(&a);d[3]=0;memcpy(d+4,packet,4);assembly_feed(&a,d,8,123,0,&out);
    d[3]=2;assert(assembly_feed(&a,d,8,123,3,&out)==-1); // reordered
    assert(!a.active && a.error==RX_FAULT_ORDER);assert(!pose_text(&p,text,4));
    assert(assembly_feed(&a,d,4,123,4,&out)==-1 && a.error==RX_FAULT_DLC);
    assembly_reset(&a);packet[len-1]^=1;
    assert(transmit(&a,packet,len,123,1,0,&out,-1)==-1 && a.error==RX_FAULT_CRC);
    packet[len-1]^=1;
}
static void safety_tests(void){
    slave_state_t s;slave_init(&s,10);pose_t p={{10,10,10,10,10,10,10,20},10};
    assert(!slave_arm(&s,true,0));assert(!slave_pose(&s,&p,0));
    assert(!slave_heartbeat(&s,9,1,0));assert(slave_heartbeat(&s,10,1,0));
    assert(!slave_arm(&s,false,0));assert(slave_arm(&s,true,0));
    assert(slave_pose(&s,&p,0));assert(s.target.delay_ms==20);assert(slave_step(&s,14)==0);
    assert(slave_step(&s,15)==0x7f && s.position[0]>0 && s.position[7]==0);
    float stopped=s.position[0];
    assert(slave_lock(&s,LOCK_STOP));assert(s.token==11);
    assert(slave_step(&s,50)==0 && s.position[0]==stopped && s.current[7]==0);
    assert(s.target.angle[0]==s.current[0] && s.target.angle[7]==0);
    assert(!slave_pose(&s,&p,20));assert(!slave_heartbeat(&s,10,2,20));
    assert(slave_heartbeat(&s,11,0,20));assert(!s.armed); // HB cannot rearm
    assert(!slave_heartbeat(&s,11,0,100));assert(s.heartbeat_at==20);
    assert(slave_arm(&s,true,100));assert(s.target.angle[0]==s.current[0]); // cancel old goal
    assert(slave_watchdog(&s,601));assert(!s.armed && s.reason==LOCK_TIMEOUT);
    assert(slave_heartbeat(&s,s.token,1,700));assert(slave_arm(&s,true,700));
    // Heartbeats alone cannot keep motion permission alive.
    for(uint32_t now=800;now<=1200;now+=100)slave_heartbeat(&s,s.token,(uint8_t)(now/100),now);
    assert(slave_watchdog(&s,1201));
    assert(slave_heartbeat(&s,s.token,100,1300));assert(slave_arm(&s,true,1300));
    p.angle[0]=-5;assert(slave_pose(&s,&p,1300));
    slave_step(&s,1315);assert(s.position[0]<stopped);
    for(uint32_t now=1330;now<=1700;now+=15)slave_step(&s,now);
    assert(s.current[0]==-5 && s.current[7]>0 && s.current[7]<20); // gripper ramps after arm
    for(uint32_t now=1715;now<=2540;now+=15)slave_step(&s,now);
    assert(s.current[7]==20);
    s.heartbeat_at=s.move_at=0xfffffff0U;assert(!slave_watchdog(&s,20));
    assert(slave_watchdog(&s,600));
}
static void auto_can_tests(void){
    slave_state_t s;slave_init(&s,42);
    pose_t p={{10,10,10,10,10,10,10,5},20},bad=p;
    assert(!slave_accept_pose(&s,&p,true,0) && !s.armed); // MOVE alone is insufficient.
    assert(!slave_heartbeat(&s,41,1,0));
    assert(slave_heartbeat(&s,42,1,0) && !s.armed); // HB alone never starts motion.
    bad.angle[2]=0;
    assert(!slave_accept_pose(&s,&bad,true,0) && !s.armed);
    assert(!slave_accept_pose(&s,&p,false,0) && !s.armed); // PWM/CAN/optional STOP guard.
    assert(!slave_accept_pose(&s,&p,true,301) && !s.armed); // Fresh heartbeat required.
    assert(slave_heartbeat(&s,42,2,302));
    assert(slave_accept_pose(&s,&p,true,302) && s.armed);
    assert(s.target.angle[0]==10 && s.move_at==302);
    (void)slave_step(&s,342);assert(s.position[0]>0 && s.position[0]<1);
    assert(slave_lock(&s,LOCK_STOP) && s.token==43);
    assert(!slave_accept_pose(&s,&p,true,323) && !s.armed);
    assert(!slave_heartbeat(&s,42,3,323));
    assert(slave_heartbeat(&s,43,0,324) && !s.armed);
    bad=p;bad.angle[1]=71;bad.angle[2]=71;
    assert(!slave_accept_pose(&s,&bad,true,324) && !s.armed);
    assert(slave_accept_pose(&s,&p,true,325) && s.armed); // Current-session valid pose resumes.
    assert(slave_watchdog(&s,826) && !s.armed);
    assert(!slave_accept_pose(&s,&p,true,827));
}
static void calibration_tests(void){
    master_control_t m;master_init(&m);as5600_sample_t s[7]={{0}};
    for(unsigned i=0;i<7;i++)s[i].raw=4090;
    for(unsigned i=0;i<ZERO_SAMPLES;i++)master_sample(&m,s,i*20);
    assert(m.mode==MASTER_RUN && m.zero[6]==4090);
    const int directions[7]=ENCODER_DIRECTIONS;
    for(unsigned i=0;i<7;i++)s[i].raw=(uint16_t)((4090+directions[i]*1024+4096)%4096);
    master_sample(&m,s,1000);
    assert(m.pose[0]==90 && m.pose[1]==70 && m.pose[2]==70 && m.pose[3]==70 && m.pose[7]==87);
    for(unsigned i=1;i<=2;i++)s[i].raw=(uint16_t)((4090-directions[i]*1024+4096)%4096);
    master_sample(&m,s,1010);
    assert(m.pose[1]==-70 && m.pose[2]==-70 && m.pose[3]==-70);
    s[6].result=AS5600_MAGNET_WEAK;master_sample(&m,s,1020);assert(m.mode==MASTER_FAULT);
    s[6].result=AS5600_OK;master_sample(&m,s,1040);assert(m.mode==MASTER_FAULT);
    assert(master_rearm(&m,s,1040));assert(m.zero[6]==4090);
}
static void smooth_motion_tests(void){
    for(unsigned requested=5;requested<=40;requested+=35){
    slave_state_t s;slave_init(&s,1);
    pose_t p={{5,5,5,-5,5,-5,5,5},requested};
    uint32_t base=UINT32_MAX-100U;
    assert(slave_heartbeat(&s,1,0,base));assert(slave_accept_pose(&s,&p,true,base));
    for(uint32_t dt=1;dt<=1000;dt++){
        // Frequent newest targets must not reset or accelerate the step timer.
        if(dt%10==0)assert(slave_pose(&s,&p,base+dt));
        float before[8];memcpy(before,s.position,sizeof(before));
        uint8_t change=slave_step(&s,base+dt);
        if(change)assert((uint32_t)(s.step_at-base)==dt);
        for(unsigned j=0;j<8;j++)assert(s.position[j]-before[j]>=-1.0f && s.position[j]-before[j]<=1.0f);
        assert(s.position[1]==s.position[2]);
        if(s.phase==1)assert(s.position[7]==0);
    }
    assert(!memcmp(s.current,p.angle,sizeof(s.current)));
    p.angle[7]=-5;assert(slave_pose(&s,&p,base+1000));
    slave_step(&s,base+2000);assert(s.position[7]>4.0f && s.position[7]<5.0f); // One tick after stall.
    float stopped=s.position[7];
    slave_lock(&s,LOCK_STOP);slave_step(&s,base+3000);assert(s.position[7]==stopped);
    }
}
static void startup_tests(void){
    startup_gate_t g;startup_gate_init(&g,true);
    assert(!startup_gate_tick(&g,false,0,3000));
    assert(!startup_gate_tick(&g,true,100,3000));
    assert(!startup_gate_tick(&g,true,3099,3000));
    assert(!startup_gate_tick(&g,false,3100,3000));
    assert(!startup_gate_tick(&g,true,4000,3000));
    assert(startup_gate_tick(&g,true,7000,3000));
    assert(!startup_gate_tick(&g,true,10000,3000)); // Never auto-rearm after first attempt.
    startup_gate_init(&g,true);startup_gate_cancel(&g);
    assert(!startup_gate_tick(&g,true,100,3000));
    assert(!startup_gate_tick(&g,true,10000,3000)); // STOP before readiness cancels.
    startup_gate_init(&g,false);assert(!startup_gate_tick(&g,true,10000,0));
    startup_gate_init(&g,true);
    assert(!startup_gate_tick(&g,true,UINT32_MAX-1000U,3000));
    assert(startup_gate_tick(&g,true,1999,3000));
}
int main(void){protocol_tests();safety_tests();auto_can_tests();calibration_tests();smooth_motion_tests();startup_tests();puts("PASS: protocol/calibration/STOP/watchdog, quintic arm+gripper, newest target, one-shot boot auto-start and wrap");}
