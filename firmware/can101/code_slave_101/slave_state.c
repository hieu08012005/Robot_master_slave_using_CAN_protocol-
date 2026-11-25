#include "slave_state.h"
#include "slave_config.h"
#include <string.h>
void slave_init(slave_state_t *s,uint16_t token){memset(s,0,sizeof(*s));s->token=token;s->reason=LOCK_BOOT;s->target.delay_ms=20;}
bool slave_lock(slave_state_t *s,uint8_t reason){
    bool changed=s->armed;s->armed=false;s->reason=reason;
    memcpy(s->target.angle,s->current,sizeof(s->current));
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
    s->target=*p;
    if(s->target.delay_ms<SLAVE_MIN_STEP_MS)s->target.delay_ms=SLAVE_MIN_STEP_MS;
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
uint8_t slave_step(slave_state_t *s,uint32_t now){
    if(!s->armed || (uint32_t)(now-s->step_at)<s->target.delay_ms)return 0;
    s->step_at=now;uint8_t changed=0;bool moving=false;
    for(uint8_t i=0;i<7;i++){
        if(s->current[i]<s->target.angle[i]){s->current[i]++;changed|=(uint8_t)(1U<<i);}
        else if(s->current[i]>s->target.angle[i]){s->current[i]--;changed|=(uint8_t)(1U<<i);}
        if(s->current[i]!=s->target.angle[i])moving=true;
    }
    // Preserve arm-before-gripper ordering, but ramp the gripper too.
    if(!moving && s->current[7]!=s->target.angle[7]){
        s->current[7]+=s->current[7]<s->target.angle[7]?1:-1;changed|=0x80;
    }
    return changed;
}
