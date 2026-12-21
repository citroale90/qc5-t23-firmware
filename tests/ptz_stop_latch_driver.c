/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "ptz-controller.h"
struct mock {struct qcm_status status;struct qcm_progress progress;struct qcm_request last;
             unsigned calls,fail_read,stops;};
static unsigned checks;
#define CHECK(x) do{assert(x);checks++;}while(0)
static int read_hw(void *p,struct qcm_status *s,struct qcm_progress *v)
{struct mock *m=p;if(m->fail_read)return 0;*s=m->status;*v=m->progress;return 1;}
static int submit(void *p,const struct qcm_request *r)
{
 struct mock *m=p;m->calls++;m->last=*r;if(r->command==QCM_STOP)m->stops++;
 if(r->command==QCM_INITIALIZE)m->progress=(struct qcm_progress){.version=QCM_PROGRESS_VERSION};
 else if(r->command!=QCM_STOP)
  m->progress=(struct qcm_progress){.version=QCM_PROGRESS_VERSION,.generation=m->progress.generation+1,
                                    .axis=r->axis,.requested=r->value,.active=1};
 return 1;
}
/* R52: a latched fault owns exactly one STOP and keeps its error code. */
int main(void){
 struct qpt_controller s;struct mock m;uint64_t now=1000;
 memset(&m,0,sizeof m);
 CHECK(qpt_init(&s,(struct qpt_io){&m,read_hw,submit}));
 CHECK(qpt_home(&s,now)&&m.last.command==QCM_INITIALIZE&&m.stops==0);
 /* Transport fault: one stop is queued and the actuator stays owned. */
 m.fail_read=1;
 CHECK(!qpt_tick(&s,now+=100000));
 CHECK(s.error==2&&s.action==QPT_STOP&&s.waiting&&s.hw.busy&&m.stops==1);
 /* The same fault inside STOP must not enqueue a second stop. */
 CHECK(!qpt_tick(&s,now+=100000));
 CHECK(s.error==2&&s.action==QPT_STOP&&m.stops==1);
 CHECK(!s.homed&&!s.position.axis[0].known&&!s.position.axis[1].known);
 /* Still busy: no extra stop, and the first error is never overwritten. */
 m.fail_read=0;m.status.busy=1;
 for(unsigned n=0;n<3;n++){CHECK(qpt_tick(&s,now+=1000000));CHECK(m.stops==1&&s.error==2);}
 /* Past the deadline the timeout must not replace the transport fault. */
 CHECK(qpt_tick(&s,now+=30000000));
 CHECK(m.stops==1&&s.error==2&&s.action==QPT_STOP);
 /* Settled: idle, position unknown until a new explicit calibration. */
 m.status.busy=0;m.progress.active=0;
 CHECK(qpt_tick(&s,now+=100000));
 CHECK(s.action==QPT_IDLE&&!s.waiting&&!s.initializing&&s.error==2&&m.stops==1);
 CHECK(!s.homed&&!s.position.axis[0].known&&!s.position.axis[1].known);
 /* A fresh calibration is required before position is advertised again. */
 CHECK(qpt_home(&s,now+=100000));
 CHECK(m.last.command==QCM_INITIALIZE&&m.stops==1);
 printf("checks=%u\nSingle stop on a latched fault, error retained, position unknown\n",checks);
 return 0;
}
