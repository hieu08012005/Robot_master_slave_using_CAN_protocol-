#include "master_control.h"
#include "app_config.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    master_control_t m; master_init(&m);
    as5600_sample_t s[7]={{0}};
    for(unsigned i=0;i<7;++i) s[i].raw=4090;
    char line[96];int next[8];uint32_t now=0;
    for(unsigned j=0;j<ZERO_SAMPLES;++j) {
        now+=20; master_sample(&m,s,now);
        if(j+1<ZERO_SAMPLES) assert(master_frame(&m,now,next,line,sizeof(line))==0);
    }
    assert(m.mode==MASTER_RUN && m.zero[6]==4090);
    size_t n=master_frame(&m,now,next,line,sizeof(line));assert(n);
    assert(strcmp(line,"MOVE 0 0 0 0 0 0 0 0 10\n")==0);
    master_sent(&m,next,now);
    /* Crossing zero: +90 degrees, independent seventh channel. */
    for(unsigned i=0;i<7;++i) s[i].raw=1018;
    now+=20;master_sample(&m,s,now);
    assert(m.pose[0]==90 && m.pose[1]==30 && m.pose[2]==30 && m.pose[3]==67 && m.pose[7]==87);
    assert(!master_frame(&m,now,next,line,sizeof(line)));
    now+=200;master_sample(&m,s,now);assert(master_frame(&m,now,next,line,sizeof(line)));
    for(unsigned i=0;i<8;++i) assert(next[i]==5);
    int parsed[8],delay,used=0;
    assert(sscanf(line,"MOVE %d %d %d %d %d %d %d %d %d%n",&parsed[0],&parsed[1],&parsed[2],&parsed[3],&parsed[4],&parsed[5],&parsed[6],&parsed[7],&delay,&used)==9);
    assert(line[used]=='\n' && line[used+1]=='\0' && delay==10 && parsed[1]==parsed[2]);
    master_sent(&m,next,now);
    s[6].result=AS5600_MAGNET_WEAK;now+=20;master_sample(&m,s,now);
    assert(m.mode==MASTER_FAULT && !master_frame(&m,now,next,line,sizeof(line)));
    assert(!master_rearm(&m,s,now));
    s[6].result=AS5600_OK;now+=20;master_sample(&m,s,now);
    assert(m.mode==MASTER_FAULT && master_rearm(&m,s,now));
    assert(m.zero[6]==4090); /* Manual resume preserves zero, no silent recalibration. */
    now+=501;master_watchdog(&m,now);assert(m.mode==MASTER_FAULT);
    assert(!master_rearm(&m,s,now));
    now+=20;master_sample(&m,s,now);assert(master_rearm(&m,s,now));
    /* Latest pose wins while waiting; old positive target is never replayed. */
    for(unsigned i=0;i<7;++i) s[i].raw=3066;
    now+=20;master_sample(&m,s,now);
    assert(m.pose[0]==-80 && m.pose[1]==-30 && m.pose[2]==-30 && m.pose[7]==-76);
    assert(master_frame(&m,now,next,line,sizeof(line)));
    for(unsigned i=0;i<8;++i) assert(next[i]==0);
    assert(!master_frame(&m,now,next,line,4));
    /* Timer wrap: elapsed unsigned arithmetic must still throttle frames. */
    master_sent(&m,next,0xfffffff0U);m.last_sample=10;
    assert(!master_frame(&m,10,next,line,sizeof(line)));
    m.last_sample=300;assert(master_frame(&m,300,next,line,sizeof(line)));
    master_init(&m);
    for(unsigned j=0;j<10;++j)master_sample(&m,s,j*20);
    s[0].raw+=100;master_sample(&m,s,200);assert(m.count==1);
    s[4].result=AS5600_I2C_ERROR;master_sample(&m,s,220);assert(m.count==0 && m.mode==MASTER_ZERO);
    puts("PASS: zero, wrap, mapping, bounds, exact MOVE parser, slew/pacing, faults, rearm, watchdog, latest pose");
    return 0;
}
