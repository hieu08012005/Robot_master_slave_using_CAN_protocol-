#include "slave_state.h"
#include "slave_config.h"
#include <string.h>
static void begin_segment(slave_state_t *s,uint32_t now);
void slave_init(slave_state_t *s,uint16_t token){memset(s,0,sizeof(*s));s->token=token;s->reason=LOCK_BOOT;s->target.delay_ms=20;}
bool slave_lock(slave_state_t *s,uint8_t reason){
    bool changed=s->armed;s->armed=false;s->reason=reason;
    memcpy(s->target.angle,s->current,sizeof(s->current));
    s->phase=0;s->elapsed_ms=0;s->streaming=false;
    if(changed){s->token++;s->heartbeat_seen=false;}
    return changed;
}
bool slave_heartbeat(slave_state_t *s,uint16_t token,uint8_t seq,uint32_t now){
    if(token!=s->token || (s->heartbeat_seen && !seq_newer(seq,s->hb_seq)))return false;
    s->heartbeat_seen=true;s->hb_seq=seq;s->heartbeat_at=now;return true;
}
bool slave_arm(slave_state_t *s,bool hardware_ok,uint32_t now){
    if(s->armed || !hardware_ok || !s->heartbeat_seen || (uint32_t)(now-s->heartbeat_at)>300)return false;
    memcpy(s->target.angle,s->current,sizeof(s->current));
    s->armed=true;s->reason=0;s->move_at=now;s->step_at=now;return true;
}
bool slave_pose(slave_state_t *s,const pose_t *p,uint32_t now){
    if(!s->armed || !pose_valid(p))return false;
    if(s->streaming){s->streaming=false;s->phase=0;}
    s->target=*p;
    if(s->target.delay_ms<SLAVE_MIN_STEP_MS)s->target.delay_ms=SLAVE_MIN_STEP_MS;
    if(!s->phase)begin_segment(s,now);
    s->move_at=now;return true;
}
bool slave_accept_pose(slave_state_t *s,const pose_t *p,bool hardware_ok,uint32_t now){
    if(!hardware_ok || !pose_valid(p) || !s->heartbeat_seen
       || (uint32_t)(now-s->heartbeat_at)>300U)return false;
    if(!s->armed && !slave_arm(s,true,now))return false;
    return slave_pose(s,p,now);
}
bool slave_watchdog(slave_state_t *s,uint32_t now){
    if(s->armed && ((uint32_t)(now-s->heartbeat_at)>CONTROL_TIMEOUT_MS || (uint32_t)(now-s->move_at)>CONTROL_TIMEOUT_MS))return slave_lock(s,LOCK_TIMEOUT);
    return false;
}
bool slave_accept_track(slave_state_t *s,const pose_t *p,bool hardware_ok,uint32_t now){
    if(!hardware_ok || !pose_valid(p) || p->delay_ms!=40 || !s->heartbeat_seen
       || (uint32_t)(now-s->heartbeat_at)>300U)return false;
    if(!s->armed && !slave_arm(s,true,now))return false;
    s->move_at=now;s->target=*p;
    if(s->streaming && !memcmp(s->segment_goal,p->angle,GRIPPER_CHANNEL*sizeof(p->angle[0])))return true;
    s->streaming=true;s->phase=3;s->duration_ms=40;s->elapsed_ms=0;s->step_at=now;
    for(uint8_t i=0;i<GRIPPER_CHANNEL;i++){s->start[i]=s->position[i];s->segment_goal[i]=p->angle[i];}
    return true;
}
static float magnitude(float value){return value<0.0f?-value:value;}

static void begin_segment(slave_state_t *s,uint32_t now){
    float max_delta=0.0f;
    for(uint8_t i=0;i<GRIPPER_CHANNEL;i++){
        s->start[i]=s->position[i];
        s->segment_goal[i]=s->target.angle[i];
        float delta=magnitude(s->position[i]-(float)s->segment_goal[i]);
        if(delta>max_delta)max_delta=delta;
    }
    if(max_delta<=0.001f){s->phase=0;return;}
    s->phase=1;
    float scale=SPEED_SCALE;
    if(!(scale>=0.05f && scale<=10.0f))scale=1.0f;
    float duration=max_delta*(float)s->target.delay_ms/scale;
    s->duration_ms=(uint32_t)duration;
    if((float)s->duration_ms<duration)s->duration_ms++;
    if(s->duration_ms<SLAVE_MIN_DURATION_MS)s->duration_ms=SLAVE_MIN_DURATION_MS;
    s->elapsed_ms=0;s->step_at=now;
}

uint8_t slave_step(slave_state_t *s,uint32_t now){
    if(!s->armed)return 0;
    uint8_t changed=0;
    const int16_t grip=s->target.angle[GRIPPER_CHANNEL];
    if(s->position[GRIPPER_CHANNEL]!=grip){
        s->position[GRIPPER_CHANNEL]=(float)grip;
        s->current[GRIPPER_CHANNEL]=grip;
        changed=1U<<GRIPPER_CHANNEL;
    }
    /* Finish the active curve, then take only the latest mailbox value.
     * Repeated CAN poses/heartbeats must never restart the easing clock. */
    if(!s->phase){if(!s->streaming)begin_segment(s,now);return changed;}
    if((uint32_t)(now-s->step_at)<SLAVE_UPDATE_INTERVAL_MS)return changed;
    s->step_at=now;
    /* A delayed loop advances one tick, never a burst after stalled I/O. */
    uint32_t remaining=s->duration_ms-s->elapsed_ms;
    s->elapsed_ms+=remaining<SLAVE_UPDATE_INTERVAL_MS?remaining:SLAVE_UPDATE_INTERVAL_MS;
    float t=(float)s->elapsed_ms/(float)s->duration_ms;
    float ratio=t*t*t*(10.0f+t*(-15.0f+6.0f*t));
    if(s->phase==3)ratio=t;
    if(ratio<0.0f)ratio=0.0f;
    if(ratio>1.0f)ratio=1.0f;
    for(uint8_t i=0;i<GRIPPER_CHANNEL;i++){
        float position=s->elapsed_ms==s->duration_ms?(float)s->segment_goal[i]
            :s->start[i]+((float)s->segment_goal[i]-s->start[i])*ratio;
        if(position!=s->position[i]){
            s->position[i]=position;
            s->current[i]=(int16_t)(position+(position<0.0f?-0.5f:0.5f));
            changed|=(uint8_t)(1U<<i);
        }
    }
    if(s->elapsed_ms==s->duration_ms)s->phase=0;
    return changed;
}
