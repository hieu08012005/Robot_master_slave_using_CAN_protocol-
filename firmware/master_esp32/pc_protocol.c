#include "pc_protocol.h"
#include "master_control.h"
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <ctype.h>
static int hex(char c){if(c>='0'&&c<='9')return c-'0';if(c>='A'&&c<='F')return c-'A'+10;return -1;}
static bool number(char **p,uint32_t *n){
    if(!isdigit((unsigned char)**p))return false;
    errno=0;char *end;unsigned long v=strtoul(*p,&end,10);
    if(errno || v>UINT32_MAX || *end!=' ')return false;
    *n=(uint32_t)v;*p=end+1;return true;
}
bool pc_newer(uint32_t seq,uint32_t last){uint32_t d=seq-last;return d && d<0x80000000U;}
bool pc_parse(const char *line,pc_command_t *out){
    size_t len=strlen(line);if(len<8 || len>150 || line[0]!='@' || line[len-3]!='*')return false;
    int a=hex(line[len-2]),b=hex(line[len-1]);if(a<0||b<0)return false;
    uint8_t crc=0;for(size_t i=1;i<len-3;i++)crc^=(uint8_t)line[i];
    if(crc!=(uint8_t)(a*16+b))return false;
    char data[151];memcpy(data,line+1,len-4);data[len-4]=0;
    char *p=data;if(strncmp(p,"C ",2))return false;p+=2;
    memset(out,0,sizeof(*out));
    if(!number(&p,&out->boot)||!number(&p,&out->epoch)||!number(&p,&out->seq))return false;
    if(!strcmp(p,"HB")){out->op=PC_HB;return true;}
    if(!strcmp(p,"ZERO_MASTER")){out->op=PC_ZERO_MASTER;return true;}
    if(!strcmp(p,"RUN_NOTICE")){out->op=PC_RUN_NOTICE;return true;}
    if(!strcmp(p,"START RESUME ENCODER")){out->op=PC_RESUME;out->mode=PC_ENCODER;return true;}
    if(!strcmp(p,"START RESUME PLAYBACK")){out->op=PC_RESUME;out->mode=PC_PLAYBACK;return true;}
    if(master_parse_gripper_scale(p,strlen(p),&out->gripper_scale_x100)){
        out->op=PC_GRIP_SCALE;return true;
    }
    if(!strncmp(p,"START ",6)){
        out->op=PC_START;p+=6;
        if(!strcmp(p,"ENCODER"))out->mode=PC_ENCODER;
        else if(!strcmp(p,"SOURCE"))out->mode=PC_SOURCE;
        else if(!strcmp(p,"MANUAL"))out->mode=PC_MANUAL;
        else if(!strcmp(p,"AUTO"))out->mode=PC_AUTO;
        else if(!strcmp(p,"RECORD_HOLD"))out->mode=PC_RECORD_HOLD;
        else if(!strcmp(p,"RECORD_FOLLOW"))out->mode=PC_RECORD_FOLLOW;
        else if(!strcmp(p,"PLAYBACK"))out->mode=PC_PLAYBACK;
        else if(!strcmp(p,"HOME"))out->mode=PC_HOME;
        else return false;
        return true;
    }
    if(!strncmp(p,"MOVE ",5)){
        size_t n=strlen(p);if(n+1>=TEXT_CAP)return false;
        p[n]='\n';out->op=PC_MOVE;return pose_parse((uint8_t*)p,n+1,&out->pose);
    }
    if(!strncmp(p,"TRACK ",6)){
        size_t n=strlen(p+6);
        char move[TEXT_CAP];
        if(n+6>=sizeof(move))return false;
        memcpy(move,"MOVE ",5);memcpy(move+5,p+6,n);move[5+n]='\n';
        out->op=PC_TRACK;return pose_parse((uint8_t*)move,n+6,&out->pose) && out->pose.delay_ms==40;
    }
    return false;
}
