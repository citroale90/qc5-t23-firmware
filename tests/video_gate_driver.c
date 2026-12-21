/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "video-gate.h"
static unsigned checks;
#define CHECK(x) do{assert(x);checks++;}while(0)
int main(void){
 struct q75_gate g;uint64_t t=10000000;
 /* Every unusable sample invalidates the whole window instead of aging out. */
 memset(&g,0,sizeof g);
 CHECK(!q75_observe(&g,t,0,t,100)&&!g.updates);
 CHECK(!q75_observe(&g,t,1,t,0)&&!g.updates);
 CHECK(!q75_observe(&g,t,1,0,100)&&!g.updates);
 CHECK(!q75_observe(&g,t,1,t+1,100)&&!g.updates);
 CHECK(!q75_observe(&g,t,1,t-1500001,100)&&!g.updates);
 /* Three advancing samples spanning at least 1,5 s open the gate. */
 memset(&g,0,sizeof g);
 CHECK(!q75_observe(&g,t,1,t,100));
 CHECK(!q75_observe(&g,t+800000,1,t+800000,120));
 CHECK(q75_observe(&g,t+1500000,1,t+1500000,140));
 /* The span boundary is inclusive; a short span waits for a further sample. */
 memset(&g,0,sizeof g);
 CHECK(!q75_observe(&g,t,1,t,100));
 CHECK(!q75_observe(&g,t+750000,1,t+750000,120));
 CHECK(!q75_observe(&g,t+1499999,1,t+1499999,140));
 CHECK(q75_observe(&g,t+1500000,1,t+1500000,160));
 /* A repeated sample neither restarts nor advances the window. */
 memset(&g,0,sizeof g);
 CHECK(!q75_observe(&g,t,1,t,100));
 CHECK(!q75_observe(&g,t+1000,1,t,100));
 CHECK(!g.updates&&g.first==t);
 CHECK(!q75_observe(&g,t+800000,1,t+800000,120));
 CHECK(q75_observe(&g,t+1600000,1,t+1600000,140));
 /* Frames that do not advance, or a stamp behind the last one, restart it. */
 memset(&g,0,sizeof g);
 CHECK(!q75_observe(&g,t,1,t,100));
 CHECK(!q75_observe(&g,t+700000,1,t+700000,100));
 CHECK(g.first==t+700000&&!g.updates);
 CHECK(!q75_observe(&g,t+900000,1,t+600000,140));
 CHECK(g.first==t+600000&&!g.updates);
 /* A gap wider than 1,8 s is a new stream, not the third sample. */
 memset(&g,0,sizeof g);
 CHECK(!q75_observe(&g,t,1,t,100));
 CHECK(!q75_observe(&g,t+900000,1,t+900000,120));
 CHECK(!q75_observe(&g,t+2700001,1,t+2700001,140));
 CHECK(g.first==t+2700001&&!g.updates);
 /* A stall after a passed gate closes it again for the next cycle. */
 CHECK(!q75_observe(&g,t+4700001,0,t+4700001,200));
 CHECK(!g.updates&&!g.stamp);
 printf("checks=%u\nVideo gate: three advancing samples over 1.5 s, stall resets\n",checks);
 return 0;
}
