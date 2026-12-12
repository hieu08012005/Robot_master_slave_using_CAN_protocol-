#include "pc_protocol.h"
#include "test_master.h"
#include "slave_state.h"
#include "master_control.h"
#include "app_config.h"
#include <math.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void frame(const char *payload,char *line){
    unsigned crc=0;for(const char *p=payload;*p;p++)crc^=(unsigned char)*p;
    sprintf(line,"@%s*%02X",payload,crc);
}
static void gripper_scale_tests(void){
    const int directions[]=ENCODER_DIRECTIONS;
    master_control_t m;master_init(&m);as5600_sample_t sample[7]={{0}};
    assert(m.gripper_scale==1.0f);
    for(unsigned i=0;i<7;i++)sample[i].raw=100;
    for(unsigned i=0;i<ZERO_SAMPLES;i++)master_sample(&m,sample,i*20);
    sample[0].raw=214;sample[6].raw=214;
    master_sample(&m,sample,1000);assert(m.pose[7]==10*directions[6] && m.pose[0]==10*directions[0]);
    assert(master_set_gripper_scale(&m,3));
    master_sample(&m,sample,1020);assert(m.pose[7]==30*directions[6] && m.pose[0]==10*directions[0]);
    assert(master_set_gripper_scale(&m,10));
    master_sample(&m,sample,1040);assert(m.pose[7]==87);
    sample[6].raw=4090;master_sample(&m,sample,1060);assert(m.pose[7]==-76);
    assert(!master_set_gripper_scale(&m,0) && !master_set_gripper_scale(&m,11));
    assert(!master_set_gripper_scale(&m,NAN) && !master_set_gripper_scale(&m,INFINITY));
    assert(m.gripper_scale==10);
    m.mode=MASTER_FAULT;assert(master_set_gripper_scale(&m,2));assert(m.mode==MASTER_FAULT);
    uint16_t scale=99;
    assert(master_parse_gripper_scale("GRIP_SCALE 2.50",15,&scale) && scale==250);
    const char *bad[]={"GRIP_SCALE 0","GRIP_SCALE 10.01","GRIP_SCALE nan","GRIP_SCALE inf","GRIP_SCALE 2 x","GRIP_SCALE ","GRIP_SCALE 2\n","OTHER 2"};
    for(unsigned i=0;i<sizeof(bad)/sizeof(bad[0]);i++)assert(!master_parse_gripper_scale(bad[i],strlen(bad[i]),&scale));
    assert(master_parse_gripper_scale("GRIP_SCALE 0.10",15,&scale) && scale==10);
    assert(master_parse_gripper_scale("GRIP_SCALE 10",13,&scale) && scale==1000);
}
int main(void){
    gripper_scale_tests();
    char line[180];pc_command_t c;
    frame("C 123 1 9 START MANUAL",line);assert(pc_parse(line,&c));
    assert(c.boot==123 && c.epoch==1 && c.seq==9 && c.op==PC_START && c.mode==PC_MANUAL);
    frame("C 123 1 10 MOVE 1 2 2 -3 4 -5 6 7 40",line);
    assert(pc_parse(line,&c) && c.op==PC_MOVE && c.pose.angle[3]==-3 && c.pose.delay_ms==40);
    frame("C 123 1 11 GRIP_SCALE 3.00",line);
    assert(pc_parse(line,&c) && c.op==PC_GRIP_SCALE && c.gripper_scale_x100==300);
    line[7]^=1;assert(!pc_parse(line,&c));
    frame("C 123 1 12 START RECORD_HOLD",line);assert(pc_parse(line,&c) && c.mode==PC_RECORD_HOLD);
    frame("C 123 1 13 START RECORD_FOLLOW",line);assert(pc_parse(line,&c) && c.mode==PC_RECORD_FOLLOW);
    frame("C 123 1 14 START PLAYBACK",line);assert(pc_parse(line,&c) && c.mode==PC_PLAYBACK);
    frame("C 123 1 15 TRACK 0 1 1 2 3 4 5 6 40",line);assert(pc_parse(line,&c) && c.op==PC_TRACK);
    frame("C 123 1 16 TRACK 0 1 0 2 3 4 5 6 40",line);assert(!pc_parse(line,&c));
    frame("C 123 1 17 TRACK 0 1 1 2 3 4 5 6 20",line);assert(!pc_parse(line,&c));
    const char *bad[]={"C -1 1 1 HB","C 4294967296 1 1 HB","C 1 1 1 START AUTO extra",
      "C 1 1 1 MOVE 0 71 71 0 0 0 0 0 40","C 1 1 1 MOVE 0 2 1 0 0 0 0 0 40",
      "C 1 1 1 MOVE nan 0 0 0 0 0 0 0 40","C 1 1 1 HB ","C 1  1 1 HB","C 1 1 1 GRIP_SCALE nan","C 1 1 1 GRIP_SCALE 11","C 1 1 1 GRIP_SCALE 2 extra"};
    for(unsigned i=0;i<sizeof(bad)/sizeof(*bad);i++){frame(bad[i],line);assert(!pc_parse(line,&c));}
    assert(pc_newer(0,UINT32_MAX));assert(!pc_newer(1,1));assert(!pc_newer(UINT32_MAX,0));
    // External target mode uses the actual CAN fragmentation and slave interpolation.
    test_master_t m;test_master_init(&m,0);slave_state_t s;slave_init(&s,17);
    assembly_t a;assembly_reset(&a);uint8_t accepted=0;unsigned moves=0;
    for(uint32_t now=0;now<5000;now++){
        if(now%100==0){uint8_t status[8]={1,17,0,(uint8_t)s.armed,s.reason,accepted,0,1};assert(test_master_status(&m,status,now));}
        if(now==100){assert(test_master_start(&m,now));m.external_pose=true;}
        if(now>=300 && m.mode==TEST_RUNNING){
            pose_t p={{7,3,3,-4,5,-6,7,5},40};m.target=p;
        }
        if(now==4000)test_master_stop(&m,TEST_USER_STOP);
        test_frame_t f;
        if(test_master_next(&m,now,&f)){
            if(f.kind==TEST_SEND_STOP){slave_lock(&s,LOCK_STOP);s.heartbeat_seen=false;assembly_reset(&a);}
            else if(f.kind==TEST_SEND_HEARTBEAT)assert(slave_heartbeat(&s,17,f.data[3],now));
            else{pose_t p;int result=assembly_feed(&a,f.data,f.length,s.token,now,&p);
                assert(result>=0);if(result==1){assert(slave_accept_pose(&s,&p,true,now));accepted=a.sequence;moves++;}}
            test_master_sent(&m,&f,now);
        }
        slave_step(&s,now);
        if(now==3500){assert(s.current[0]==7 && s.current[7]==5 && m.profile_step==0);}
        if(now>4100)assert(!s.armed);
    }
    assert(moves>25);
    puts("PASS: UART checksum/strict parser/session ordering, external targets through real CAN assembly and smooth slave, STOP");
}
