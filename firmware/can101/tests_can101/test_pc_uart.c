#include "pc_protocol.h"
#include "test_master.h"
#include "slave_state.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void frame(const char *payload,char *line){
    unsigned crc=0;for(const char *p=payload;*p;p++)crc^=(unsigned char)*p;
    sprintf(line,"@%s*%02X",payload,crc);
}
int main(void){
    char line[180];pc_command_t c;
    frame("C 123 1 9 START MANUAL",line);assert(pc_parse(line,&c));
    assert(c.boot==123 && c.epoch==1 && c.seq==9 && c.op==PC_START && c.mode==PC_MANUAL);
    frame("C 123 1 10 MOVE 1 2 2 -3 4 -5 6 7 40",line);
    assert(pc_parse(line,&c) && c.op==PC_MOVE && c.pose.angle[3]==-3 && c.pose.delay_ms==40);
    line[7]^=1;assert(!pc_parse(line,&c));
    const char *bad[]={"C -1 1 1 HB","C 4294967296 1 1 HB","C 1 1 1 START AUTO extra",
      "C 1 1 1 MOVE 0 31 31 0 0 0 0 0 40","C 1 1 1 MOVE 0 2 1 0 0 0 0 0 40",
      "C 1 1 1 MOVE nan 0 0 0 0 0 0 0 40","C 1 1 1 HB ","C 1  1 1 HB"};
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
