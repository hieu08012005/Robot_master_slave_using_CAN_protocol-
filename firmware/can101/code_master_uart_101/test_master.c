#include "test_master.h"
#include "test_config.h"
#include <string.h>

bool test_profile_pose(uint8_t step,pose_t *pose){
    if(step>=TEST_PROFILE_STEPS)return false;
    memset(pose,0,sizeof(*pose));pose->delay_ms=TEST_STEP_DELAY_MS;
    if(step&1U){
        uint8_t axis=step/4U;
        int16_t delta=axis==6?TEST_GRIPPER_DEG:TEST_JOINT_DEG;
        if(step%4U==3U)delta=-delta;
        uint8_t joint=axis==0?0:axis==1?1:(uint8_t)(axis+1);
        pose->angle[joint]=delta;
        if(axis==1)pose->angle[2]=delta;
    }
    return pose_valid(pose);
}
bool test_profile_valid(void){
    pose_t p;
    for(uint8_t i=0;i<TEST_PROFILE_STEPS;i++)if(!test_profile_pose(i,&p))return false;
    return true;
}
const char *test_mode_name(test_mode_t mode){
    return mode==TEST_LOCKED?"LOCKED":mode==TEST_STARTING?"STARTING":"RUNNING";
}
void test_master_stop(test_master_t *s,test_reason_t reason){
    if(s->mode!=TEST_LOCKED || s->packet_len)s->abort_motion=true;
    s->mode=TEST_LOCKED;s->reason=reason;
    s->packet_len=0;s->packet_offset=0;s->packet_index=0;
}
void test_master_init(test_master_t *s,uint32_t now){
    memset(s,0,sizeof(*s));s->mode=TEST_LOCKED;s->reason=TEST_BOOT;s->abort_motion=true;
    s->stop_at=now-TEST_STOP_MS;
    if(!test_profile_pose(0,&s->target))s->reason=TEST_INTERNAL_FAULT;
}
bool test_master_status(test_master_t *s,const uint8_t d[8],uint32_t now){
    if(d[0]!=PROTOCOL_VERSION || d[3]>1 || d[7]>1)return false;
    uint16_t token=(uint16_t)d[1]|((uint16_t)d[2]<<8);
    bool changed=s->has_status && token!=s->token;
    s->has_status=true;s->status_at=now;s->token=token;s->slave_armed=d[3]!=0;
    s->slave_reason=d[4];s->accepted_seq=d[5];s->slave_error=d[6];s->pwm_ok=d[7]!=0;
    if(changed){
        test_master_stop(s,TEST_SESSION_CHANGED);s->hb_seq=0;s->move_seq=0;
    }
    if(s->slave_error || !s->pwm_ok)test_master_stop(s,TEST_SLAVE_FAULT);
    else if(s->mode==TEST_RUNNING && !s->slave_armed)test_master_stop(s,TEST_SLAVE_LOCKED);
    else if(s->mode==TEST_STARTING && s->slave_armed){
        s->mode=TEST_RUNNING;s->profile_step=0;s->step_at=now;s->move_at=now-TEST_POSE_MS;
        if(!test_profile_pose(0,&s->target))test_master_stop(s,TEST_INTERNAL_FAULT);
    }
    return true;
}
bool test_master_start(test_master_t *s,uint32_t now){
    if(s->mode!=TEST_LOCKED || !s->has_status || (uint32_t)(now-s->status_at)>=300U
       || s->slave_armed || !s->pwm_ok || s->slave_error || !test_profile_valid())return false;
    s->mode=TEST_STARTING;s->reason=TEST_NO_FAULT;
    s->packet_len=0;s->packet_offset=0;s->abort_motion=true;
    s->profile_step=0;s->hb_at=now-TEST_HEARTBEAT_MS;s->move_at=now-TEST_POSE_MS;
    (void)test_profile_pose(0,&s->target);return true;
}
static void tick(test_master_t *s,uint32_t now){
    if(s->mode==TEST_LOCKED)return;
    if(!s->has_status || (uint32_t)(now-s->status_at)>CONTROL_TIMEOUT_MS){
        test_master_stop(s,TEST_STATUS_TIMEOUT);return;
    }
    if(s->packet_len && (uint32_t)(now-s->packet_at)>TEST_PACKET_TIMEOUT_MS){
        test_master_stop(s,TEST_CAN_FAULT);return;
    }
    if(!s->external_pose && s->mode==TEST_RUNNING && (uint32_t)(now-s->step_at)>=TEST_HOLD_MS){
        s->step_at=now;s->profile_step=(uint8_t)((s->profile_step+1U)%TEST_PROFILE_STEPS);
        if(!test_profile_pose(s->profile_step,&s->target))test_master_stop(s,TEST_INTERNAL_FAULT);
    }
}
bool test_master_next(test_master_t *s,uint32_t now,test_frame_t *out){
    tick(s,now);memset(out,0,sizeof(*out));
    if(s->mode==TEST_LOCKED){
        if((uint32_t)(now-s->stop_at)<TEST_STOP_MS)return false;
        out->kind=TEST_SEND_STOP;out->id=CAN_STOP;out->length=2;
        out->data[0]=0xE5;out->data[1]=0x7A;return true;
    }
    if((uint32_t)(now-s->hb_at)>=TEST_HEARTBEAT_MS){
        out->kind=TEST_SEND_HEARTBEAT;out->id=CAN_HEARTBEAT;out->length=4;
        out->data[0]=PROTOCOL_VERSION;out->data[1]=(uint8_t)s->token;
        out->data[2]=(uint8_t)(s->token>>8);out->data[3]=s->hb_seq;return true;
    }
    if(s->mode!=TEST_RUNNING && s->mode!=TEST_STARTING)return false;
    if(!s->packet_len && (uint32_t)(now-s->move_at)>=(s->pose_period_ms?s->pose_period_ms:TEST_POSE_MS)){
        s->packet_len=(uint8_t)pose_packet(&s->target,s->packet);
        if(!s->packet_len){test_master_stop(s,TEST_INTERNAL_FAULT);return false;}
        s->packet_offset=0;s->packet_index=0;s->move_seq++;s->move_at=now;
        s->packet_at=now;s->fragment_at=now-TEST_FRAGMENT_MS;
    }
    if(!s->packet_len || (uint32_t)(now-s->fragment_at)<TEST_FRAGMENT_MS)return false;
    uint8_t count=(uint8_t)(s->packet_len-s->packet_offset);
    if(count>4)count=4;
    bool end=s->packet_offset+count==s->packet_len;
    out->kind=TEST_SEND_FRAGMENT;out->id=CAN_MOVE;out->length=count+4;
    out->data[0]=(uint8_t)s->token;out->data[1]=(uint8_t)(s->token>>8);
    out->data[2]=s->move_seq;out->data[3]=(uint8_t)(s->packet_index|(end?0x80U:0));
    memcpy(out->data+4,s->packet+s->packet_offset,count);return true;
}
void test_master_sent(test_master_t *s,const test_frame_t *frame,uint32_t now){
    if(frame->kind==TEST_SEND_STOP)s->stop_at=now;
    else if(frame->kind==TEST_SEND_HEARTBEAT){s->hb_at=now;s->hb_seq++;}
    else if(frame->kind==TEST_SEND_FRAGMENT && s->mode!=TEST_LOCKED && s->packet_len){
        s->fragment_at=now;s->packet_offset+=(uint8_t)(frame->length-4);s->packet_index++;
        if(s->packet_offset>=s->packet_len)s->packet_len=0;
    }
}
