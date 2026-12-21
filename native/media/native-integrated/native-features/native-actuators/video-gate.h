/* SPDX-License-Identifier: GPL-3.0-only
 * The encoder publishes a private status after producing video, normally
 * once per second. Require three advancing samples over at least 1.5 s.
 * A stalled, reset or missing producer invalidates the entire window.
 */
#ifndef QC5_VIDEO_GATE_75_H
#define QC5_VIDEO_GATE_75_H
#include <stdint.h>
struct q75_gate { uint64_t first,stamp,frames;unsigned updates; };
static int q75_observe(struct q75_gate *g,uint64_t now,int fresh,uint64_t stamp,uint64_t frames)
{
 if(!fresh||!frames||!stamp||stamp>now||now-stamp>1500000){
  *g=(struct q75_gate){0};return 0;
 }
 if(g->stamp==stamp&&g->frames==frames)return 0;
 if(!g->stamp||stamp<=g->stamp||frames<=g->frames||stamp-g->stamp>1800000){
  *g=(struct q75_gate){.first=stamp,.stamp=stamp,.frames=frames};return 0;
 }
 g->stamp=stamp;g->frames=frames;
 if(g->updates<2)g->updates++;
 return g->updates>=2&&stamp-g->first>=1500000;
}
#endif
