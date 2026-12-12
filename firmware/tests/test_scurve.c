#include "slave_state.h"
#include "slave_config.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void start(slave_state_t *s,const pose_t *p,uint32_t now){
    slave_init(s,7);
    assert(slave_heartbeat(s,7,0,now));
    assert(slave_accept_pose(s,p,true,now));
}

static void curve_and_speed(void){
    slave_state_t s;
    pose_t p={{60,20,20,-30,0,0,0,10},20};
    uint32_t base=UINT32_MAX-100;
    start(&s,&p,base);
    uint32_t duration=(uint32_t)ceilf(60.0f*20.0f/SPEED_SCALE);
    if(duration<150)duration=150;
    assert(s.duration_ms==duration);
    float first_step=0,middle_step=0,last_step=0;
    for(uint32_t dt=15;s.phase==1;dt+=15){
        float before=s.position[0];
        assert(slave_pose(&s,&p,base+dt)); // Repeated CAN goals never reset curve.
        assert(slave_step(&s,base+dt)&1);
        float step=s.position[0]-before;
        if(dt==15)first_step=step;
        if(dt>=duration/2 && middle_step==0)middle_step=step;
        last_step=step;
        assert(step>0 && s.position[0]<=60);
        assert(fabsf(s.position[1]-s.position[0]/3.0f)<0.0001f);
        assert(s.position[1]==s.position[2]);
        assert(fabsf(s.position[3]+s.position[0]/2.0f)<0.0001f);
        assert(s.position[7]==10);
        assert(dt<=duration+15);
    }
    assert(middle_step>first_step*2 && middle_step>last_step*2);
    assert(s.position[0]==60 && s.position[3]==-30);
    assert(s.current[0]==60);
    slave_step(&s,base+duration+16);
    assert(s.phase==0);
}

static void latest_target_and_stop(void){
    slave_state_t s;
    pose_t p={{30,0,0,0,0,0,0,10},20};
    start(&s,&p,0);
    uint32_t duration=s.duration_ms;
    slave_step(&s,15);
    assert(s.position[0]>0 && s.position[0]<1); // Fractional PWM path.
    p.angle[0]=10;assert(slave_pose(&s,&p,20));
    p.angle[0]=-10;assert(slave_pose(&s,&p,21));
    assert(s.segment_goal[0]==30 && s.duration_ms==duration);
    for(uint32_t now=30;s.phase==1;now+=15)slave_step(&s,now);
    assert(s.position[0]==30);
    slave_step(&s,duration+16);
    assert(s.phase==1 && s.segment_goal[0]==-10); // Skip intermediate10.
    slave_step(&s,duration+31);
    float stopped=s.position[0];
    assert(slave_lock(&s,LOCK_STOP));
    assert(!s.phase && slave_step(&s,duration+3000)==0);
    assert(s.position[0]==stopped);
    assert(slave_heartbeat(&s,s.token,0,duration+3001));
    assert(!s.armed && slave_step(&s,duration+4000)==0);
}

static void direct_gripper_and_watchdog(void){
    slave_state_t s;
    pose_t p={{0,0,0,0,0,0,0,20},20};
    start(&s,&p,100);
    assert(s.phase==0);
    assert(slave_step(&s,100)==(1U<<GRIPPER_CHANNEL) && s.position[7]==20);
    assert(slave_step(&s,101)==0);
    p.angle[0]=20;
    assert(slave_pose(&s,&p,2001));
    assert(s.phase==1);
    p.angle[7]=87;assert(slave_pose(&s,&p,2002));
    p.angle[7]=-76;assert(slave_pose(&s,&p,2003));
    assert(slave_step(&s,2003)==(1U<<GRIPPER_CHANNEL) && s.position[7]==-76 && s.position[0]==0);
    slave_step(&s,2016);
    assert(s.position[0]>0 && s.position[7]==-76);
    assert(slave_watchdog(&s,2504));
    float arm=s.position[0];
    assert(slave_step(&s,3000)==0 && s.position[0]==arm && !s.phase);
}

int main(void){
    slave_state_t stream;slave_init(&stream,9);
    pose_t streamed={{20,0,0,0,0,0,0,10},40};
    assert(slave_heartbeat(&stream,9,0,0));
    assert(slave_accept_track(&stream,&streamed,true,0));
    assert(slave_step(&stream,0)==(1U<<GRIPPER_CHANNEL) && stream.position[7]==10);
    assert(slave_step(&stream,15)==1 && stream.position[0]>0);
    streamed.angle[7]=-10;
    assert(slave_accept_track(&stream,&streamed,true,20));
    assert(stream.elapsed_ms==15); // A gripper-only change must not restart the arm path.
    assert(slave_step(&stream,20)==(1U<<GRIPPER_CHANNEL) && stream.position[7]==-10);
    slave_step(&stream,30);slave_step(&stream,45);
    assert(stream.position[0]==20 && stream.position[7]==-10 && stream.streaming);
    assert(slave_step(&stream,100)==0);
    slave_lock(&stream,LOCK_STOP);assert(!stream.streaming && !stream.phase);
    curve_and_speed();latest_target_and_stop();direct_gripper_and_watchdog();
    printf("PASS: quintic curve, SPEED_SCALE=%g, synchronized fractional PWM, latest mailbox, STOP/watchdog, gripper, millis wrap and no stall burst\n",(double)SPEED_SCALE);
}
