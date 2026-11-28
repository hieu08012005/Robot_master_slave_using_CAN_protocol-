#include "protocol.h"
#include <stdio.h>
#include <string.h>
static const int16_t lo[8]={-80,-30,-30,-43,-73,-77,-74,-76};
static const int16_t hi[8]={97,30,30,67,91,78,89,87};
bool pose_valid(const pose_t *p) {
    if(p->delay_ms<5 || p->delay_ms>40 || p->angle[1]!=p->angle[2])return false;
    for(uint8_t i=0;i<8;i++)if(p->angle[i]<lo[i] || p->angle[i]>hi[i])return false;
    return true;
}
size_t pose_text(const pose_t *p,char *out,size_t cap) {
    if(!pose_valid(p))return 0;
    int n=snprintf(out,cap,"MOVE %d %d %d %d %d %d %d %d %u\n",
      (int)p->angle[0],(int)p->angle[1],(int)p->angle[2],(int)p->angle[3],
      (int)p->angle[4],(int)p->angle[5],(int)p->angle[6],(int)p->angle[7],(unsigned)p->delay_ms);
    return n>0 && (size_t)n<cap ? (size_t)n:0;
}
bool pose_parse(const uint8_t *t,size_t n,pose_t *out) {
    if(n<5 || n>=TEXT_CAP || memcmp(t,"MOVE ",5))return false;
    size_t pos=5;pose_t p;
    for(uint8_t i=0;i<9;i++) {
        int sign=1,value=0;unsigned digits=0;
        if(pos<n && t[pos]=='-'){sign=-1;pos++;}
        while(pos<n && t[pos]>='0' && t[pos]<='9') {
            if(++digits>3)return false;
            value=value*10+t[pos++]-'0';
        }
        if(!digits || pos>=n || t[pos++]!=(i==8?'\n':' '))return false;
        value*=sign;
        if(i<8)p.angle[i]=(int16_t)value;
        else {if(value<5 || value>40)return false;p.delay_ms=(uint8_t)value;}
    }
    if(pos!=n || !pose_valid(&p))return false;
    *out=p;return true;
}
uint16_t text_crc(const uint8_t *d,size_t n) {
    uint16_t c=0xffff;
    while(n--){c^=(uint16_t)*d++<<8;for(uint8_t i=0;i<8;i++)c=(c&0x8000)?(uint16_t)((c<<1)^0x1021):(uint16_t)(c<<1);}
    return c;
}
size_t pose_packet(const pose_t *p,uint8_t *out) {
    size_t n=pose_text(p,(char*)out,TEXT_CAP);if(!n)return 0;
    uint16_t c=text_crc(out,n);out[n++]=(uint8_t)c;out[n++]=(uint8_t)(c>>8);return n;
}
bool seq_newer(uint8_t a,uint8_t b){uint8_t d=(uint8_t)(a-b);return d!=0 && d<128;}
void assembly_reset(assembly_t *a){memset(a,0,sizeof(*a));}
int assembly_feed(assembly_t *a,const uint8_t *d,uint8_t n,uint16_t token,uint32_t now,pose_t *out) {
    a->error=RX_FAULT_NONE;
    if(n<5 || n>8){a->active=false;a->error=RX_FAULT_DLC;return -1;}
    if(((uint16_t)d[0]|((uint16_t)d[1]<<8))!=token)return 0;
    uint8_t idx=d[3]&0x7f;bool end=(d[3]&0x80)!=0;
    if(a->active && (uint32_t)(now-a->started)>ASSEMBLY_TIMEOUT_MS)a->active=false;
    if(idx==0){
        if(a->seen && !seq_newer(d[2],a->last_sequence))return 0;
        a->seen=true;a->last_sequence=d[2];a->sequence=d[2];
        a->index=0;a->len=0;a->started=now;a->active=true;
    }
    if(!a->active || d[2]!=a->sequence)return 0;
    if(idx!=a->index){a->active=false;a->error=RX_FAULT_ORDER;return -1;}
    if(!end && n!=8){a->active=false;a->error=RX_FAULT_PART;return -1;}
    if(a->len+n-4>WIRE_CAP){a->active=false;a->error=RX_FAULT_SIZE;return -1;}
    memcpy(a->data+a->len,d+4,n-4);a->len+=n-4;a->index++;
    if(!end)return 0;
    a->active=false;
    if(a->len<3){a->error=RX_FAULT_SHORT;return -1;}
    size_t size=a->len-2;
    uint16_t expected=(uint16_t)a->data[size]|((uint16_t)a->data[size+1]<<8);
    if(text_crc(a->data,size)!=expected){a->error=RX_FAULT_CRC;return -1;}
    if(!pose_parse(a->data,size,out)){a->error=RX_FAULT_POSE;return -1;}
    return 1;
}
