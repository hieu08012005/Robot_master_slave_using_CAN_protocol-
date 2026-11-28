#include "master_control.h"
#include "app_config.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const int direction[] = ENCODER_DIRECTIONS;
static const float gain[] = ENCODER_GAINS;
_Static_assert(sizeof(direction)/sizeof(direction[0])==7,"Need seven directions");
_Static_assert(sizeof(gain)/sizeof(gain[0])==7,"Need seven gains");
static const int channel[7] = {0,1,3,4,5,6,7};
/* J1/J2: giao hai gioi han servo vai => [-30,30]. Base bi PWM clamp 180. */
static const int lower[7] = {-80,-30,-43,-73,-77,-74,-76};
static const int upper[7] = {97,30,67,91,78,89,87};
static int delta(int raw, int zero) { return ((raw-zero+6144)%4096)-2048; }
static bool healthy(const as5600_sample_t s[7])
{
    for (unsigned i=0;i<7;++i)
        if (s[i].result != AS5600_OK || s[i].raw>4095 || !isfinite(gain[i])
            || gain[i]<=0 || (direction[i]!=1 && direction[i]!=-1)) return false;
    return true;
}
void master_init(master_control_t *m) { memset(m,0,sizeof(*m)); m->mode=MASTER_ZERO;m->gripper_scale=1.0f; }
bool master_set_gripper_scale(master_control_t *m,float scale)
{
    if(!isfinite(scale) || scale<0.1f || scale>10.0f)return false;
    m->gripper_scale=scale;return true;
}
bool master_parse_gripper_scale(const char *command,size_t length,uint16_t *scale_x100)
{
    const size_t prefix=11;
    if(length<=prefix || length>=prefix+24 || memcmp(command,"GRIP_SCALE ",prefix))return false;
    char number[24];memcpy(number,command+prefix,length-prefix);number[length-prefix]=0;
    char *end;float value=strtof(number,&end);
    if(end==number || end!=number+length-prefix || !isfinite(value) || value<0.1f || value>10.0f)return false;
    *scale_x100=(uint16_t)lroundf(value*100.0f);return true;
}
void master_watchdog(master_control_t *m, uint32_t now)
{
    if (m->mode==MASTER_RUN && m->sampled && (uint32_t)(now-m->last_sample)>WATCHDOG_MS)
        m->mode=MASTER_FAULT;
}
void master_sample(master_control_t *m, const as5600_sample_t s[7], uint32_t now)
{
    master_watchdog(m,now);
    if (m->mode==MASTER_ZERO && m->sampled && (uint32_t)(now-m->last_sample)>WATCHDOG_MS)
        m->count=0;
    m->last_sample=now; m->sampled=true;
    if (!healthy(s)) {
        if (m->mode==MASTER_ZERO) m->count=0;
        else m->mode=MASTER_FAULT;
        return;
    }
    if (m->mode==MASTER_FAULT) return;
    if (m->mode==MASTER_ZERO) {
        bool moved=false;
        if (m->count) for (unsigned i=0;i<7;++i)
            if (abs(delta(s[i].raw,m->anchor[i]))>ZERO_TOLERANCE_TICKS) moved=true;
        if (moved) m->count=0;
        if (!m->count) for (unsigned i=0;i<7;++i) { m->anchor[i]=s[i].raw; m->sums[i]=0; }
        for (unsigned i=0;i<7;++i) m->sums[i]+=delta(s[i].raw,m->anchor[i]);
        if (++m->count<ZERO_SAMPLES) return;
        for (unsigned i=0;i<7;++i)
            m->zero[i]=(uint16_t)((m->anchor[i]+m->sums[i]/(int)ZERO_SAMPLES+4096)%4096);
        m->mode=MASTER_RUN;
    }
    for (unsigned i=0;i<7;++i) {
        float angle=delta(s[i].raw,m->zero[i])*360.0f/4096.0f*direction[i]*gain[i];
        if(i==6)angle*=m->gripper_scale;
        if (!isfinite(angle)) {m->mode=MASTER_FAULT;return;}
        if (angle<lower[i]) angle=(float)lower[i];
        if (angle>upper[i]) angle=(float)upper[i];
        m->pose[channel[i]]=(int)lroundf(angle);
    }
    m->pose[2]=m->pose[1];
}
bool master_rearm(master_control_t *m, const as5600_sample_t s[7], uint32_t now)
{
    if (m->mode!=MASTER_FAULT || m->count!=ZERO_SAMPLES || !healthy(s)
        || (uint32_t)(now-m->last_sample)>SAMPLE_MS*2U) return false;
    m->mode=MASTER_RUN;
    master_sample(m,s,now);
    return m->mode==MASTER_RUN;
}
