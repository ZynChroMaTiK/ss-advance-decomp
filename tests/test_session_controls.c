#include "ssa/weapon_selection.h"
#include "ssa/session_transition.h"
#include "ssa/weapon_switch.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"session controls %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned checks;
int main(void){
    SsaWeaponRuntime *runtime=calloc(1,sizeof *runtime);
    SsaPlayerGameplay *player=calloc(1,sizeof *player);CHECK(runtime && player);runtime->player=player;
    static const unsigned flags[]={0,0x400,0x2100,0x2500,0xffff};
    for(unsigned finish=0;finish<2;++finish)for(unsigned current=1;current<=10;++current)
    for(unsigned requested=1;requested<=10;++requested)for(unsigned f=0;f<5;++f){
        player->weapon.current=(uint16_t)current;player->weapon.flags=(uint16_t)flags[f];
        runtime->finish_fire_before_switch=finish;runtime->switch_wait=13;
        unsigned cancel=finish && current==requested && (flags[f]&0x400);
        ssa_weapon_switch_request(runtime,requested);
        CHECK(player->weapon.current==current && player->weapon.requested==requested);
        CHECK(player->weapon.flags==(cancel?(flags[f]&~0x2100u):(flags[f]|0x2100u)));
        CHECK(runtime->switch_wait==(cancel?0:13));
    }
    free(player);free(runtime);
    /* Exhaust every inventory subset, both Colt policies and every ring entry. */
    for(unsigned mask=0;mask<1024;++mask)for(unsigned dual=0;dual<2;++dual){
        unsigned ids[11],variants[11],n=0;
        static const unsigned order[]={1,2,3,4,5,6,7,9,10,8};
        for(unsigned i=0;i<10;++i)if(mask&(1u<<(order[i]-1))){
            ids[n]=order[i];variants[n++]=0;
            if(order[i]==2 && dual){ids[n]=2;variants[n++]=1;}
        }
        for(unsigned i=0;i<n;++i)for(int delta=-23;delta<=23;++delta){
            SsaWeaponSelection s={mask,dual,ids[i],variants[i],0,0};
            int next=((int)i+delta)%(int)n;if(next<0)next+=n;
            int changed=ssa_weapon_selection_cycle(&s,delta);
            CHECK(changed==(next!=(int)i));CHECK(s.weapon==ids[next] && s.variant==variants[next]);
        }
    }
    SsaWeaponSelection s={1023,1,1,0,2,0};
    CHECK(ssa_weapon_selection_direct(&s,2) && s.variant==1);
    CHECK(ssa_weapon_selection_direct(&s,2) && !s.variant);
    CHECK(ssa_weapon_selection_cycle(&s,1) && s.weapon==2 && s.variant);
    CHECK(ssa_weapon_selection_previous(&s) && s.weapon==2 && !s.variant);
    s.available=2;CHECK(!ssa_weapon_selection_direct(&s,10) && s.weapon==2 && !s.variant);
    CHECK(ssa_weapon_selection_cycle(&s,INT_MIN)==0);
    s.available=0;CHECK(!ssa_weapon_selection_cycle(&s,INT_MAX));
    s=(SsaWeaponSelection){1023,0,8,0,0,0};s.available&=~128u;
    CHECK(ssa_weapon_selection_cycle(&s,1) && s.weapon==1);
    s.weapon=8;CHECK(ssa_weapon_selection_cycle(&s,-1) && s.weapon==10);
    CHECK(ssa_weapon_selection_changed(2,0,2,1,100,100));
    CHECK(!ssa_weapon_selection_changed(2,0,2,1,0,100));
    CHECK(!ssa_weapon_selection_changed(2,0,1,0,100,0));
    CHECK(!ssa_weapon_selection_changed(0,0,1,0,100,100));
    CHECK(!ssa_weapon_selection_changed(2,0,2,0,100,100));
    int remainder=0;CHECK(!ssa_weapon_wheel_steps(&remainder,60) && remainder==60);
    CHECK(ssa_weapon_wheel_steps(&remainder,60)==1 && !remainder);
    CHECK(ssa_weapon_wheel_steps(&remainder,-300)==-2 && remainder==-60);
    CHECK(!ssa_weapon_wheel_steps(&remainder,60) && !remainder);
    CHECK(!ssa_session_countdown(0,1) && ssa_session_countdown(10001,1)==10);
    CHECK(ssa_session_countdown(10001,10000)==1 && !ssa_session_countdown(10001,10001));
    CHECK(ssa_transition_elapsed(100,99,500)==0 && ssa_transition_elapsed(100,700,500)==500);
    for(unsigned scale=1;scale<=500;++scale)for(unsigned gain=0;gain<=scale;++gain){
        uint32_t pixels[]={0,0xffffff,0x123456,0x010101};
        ssa_transition_pixels(pixels,4,gain,scale);
        CHECK(pixels[0]==0 && pixels[1]==(255*gain/scale)*0x010101u);
        CHECK(pixels[2]==((18*gain/scale)<<16)+((52*gain/scale)<<8)+86*gain/scale);
        CHECK(ssa_transition_gain(gain,scale,1)==gain && ssa_transition_gain(gain,scale,0)==scale-gain);
    }
    printf("PASS shared session controls: %u checks\n",checks);return 0;
}
