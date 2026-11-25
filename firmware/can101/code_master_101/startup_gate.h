#ifndef ROBOT_STARTUP_GATE_H
#define ROBOT_STARTUP_GATE_H
#include <stdbool.h>
#include <stdint.h>
/* One automatic attempt per boot. STOP/fault cancels it permanently.
 * A missing prerequisite restarts the continuous ready interval. */
typedef struct { bool pending, timing; uint32_t ready_at; } startup_gate_t;
static inline void startup_gate_init(startup_gate_t *g,bool enabled){
    g->pending=enabled;g->timing=false;g->ready_at=0;
}
static inline void startup_gate_cancel(startup_gate_t *g){
    g->pending=false;g->timing=false;
}
static inline bool startup_gate_tick(startup_gate_t *g,bool ready,uint32_t now,uint32_t wait_ms){
    if(!g->pending)return false;
    if(!ready){g->timing=false;return false;}
    if(!g->timing){g->timing=true;g->ready_at=now;}
    if((uint32_t)(now-g->ready_at)<wait_ms)return false;
    startup_gate_cancel(g);return true;
}
#endif
