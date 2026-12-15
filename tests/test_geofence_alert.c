#include <stdio.h>
#include <stdint.h>
#include "geofence/geofence.h"
#include "geofence/alert_fsm.h"
static unsigned tests, failures;
static void check(int ok, const char *name) { ++tests; if (!ok) { ++failures; printf("FAIL: %s\n", name); } }
static void point(const GeofencePoly *p, int32_t y, int32_t x, uint8_t expect, const char *name) { uint8_t got=99; geofence_check_point(p,y,x,&got); check(got==expect,name); }
static void geometry(void) {
    static const GeoPoint v[]={{0,0},{0,100},{100,100},{100,60},{40,60},{40,40},{100,40},{100,0}};
    static const GeoPoint rev[]={{100,0},{100,40},{40,40},{40,60},{100,60},{100,100},{0,100},{0,0}};
    GeofencePoly p={v,8}, r={rev,8}, empty={0,0};
    point(&p,20,50,1,"inside"); point(&p,80,50,0,"concavity"); point(&p,80,20,1,"left lobe"); point(&p,80,80,1,"right lobe");
    point(&p,0,50,1,"horizontal edge"); point(&p,60,40,1,"vertical edge"); point(&p,40,40,1,"concave vertex"); point(&p,100,100,1,"vertex");
    point(&p,101,50,0,"north outside"); point(&p,-1,50,0,"south outside"); point(&p,20,-1,0,"west outside"); point(&p,20,101,0,"east outside");
    point(&r,80,50,0,"reverse concave"); point(&r,20,50,1,"reverse inside"); point(&empty,0,0,0,"invalid polygon"); point(&p,90000001L,0,0,"invalid coordinate");
    static const GeoPoint large[]={{-6892000,107609000},{-6892000,107611000},{-6888000,107611000},{-6888000,107609000}};
    GeofencePoly l={large,4}; point(&l,-6890000,107610000,1,"real scale synthetic inside"); point(&l,-6890000,107612000,0,"real scale synthetic outside");
}
static void fsm_test(void) {
    AlertFsmState s; TrackerStatus o; unsigned i;
    alert_fsm_init(&s); check(s.current_state==TRACKER_STATE_SAFE,"init");
    alert_fsm_update(&s,1,0,&o); alert_fsm_update(&s,1,0,&o); check(!o.warning_flag,"2 outside no warning");
    alert_fsm_update(&s,1,1,&o); check(s.outside_streak==0 && o.inside_geofence,"inside resets outside");
    for(i=0;i<3;i++) alert_fsm_update(&s,1,0,&o);
    check(o.state==TRACKER_STATE_WARNING && o.warning_flag && !o.emergency_trigger && s.warning_count==1,"3 outside warning");
    for(i=0;i<2;i++) alert_fsm_update(&s,1,0,&o);
    check(!o.emergency_trigger,"5 outside no emergency");
    alert_fsm_update(&s,1,0,&o); check(o.state==TRACKER_STATE_EMERGENCY && o.emergency_trigger && s.emergency_count==1,"6 outside emergency");
    for(i=0;i<300;i++) alert_fsm_update(&s,1,0,&o);
    check(s.outside_streak==6 && s.warning_count==1 && s.emergency_count==1,"saturate and no repeat events");
    alert_fsm_update(&s,0,1,&o); check(o.emergency_trigger && s.outside_streak==0 && !o.inside_geofence,"no fix retains alarm");
    alert_fsm_update(&s,1,1,&o); alert_fsm_update(&s,1,1,&o); check(o.emergency_trigger,"2 inside retain");
    alert_fsm_update(&s,0,0,&o); check(s.inside_streak==0 && o.emergency_trigger,"invalid breaks reentry streak");
    for(i=0;i<3;i++) alert_fsm_update(&s,1,1,&o);
    check(o.state==TRACKER_STATE_SAFE && !o.warning_flag && !o.emergency_trigger,"3 inside clear");
    for(i=0;i<2;i++) alert_fsm_update(&s,1,0,&o);
    alert_fsm_update(&s,0,0,&o); alert_fsm_update(&s,1,0,&o); check(!o.warning_flag && s.outside_streak==1,"invalid breaks warning streak");
    for(i=0;i<5;i++) alert_fsm_update(&s,1,0,&o);
    check(s.warning_count==2 && s.emergency_count==2,"second event counted");
}
int main(void) { geometry(); fsm_test(); printf("Tests: %u, failures: %u\n",tests,failures); return failures?1:0; }
