#include "ssa/controls.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"controls line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned checks;
int main(void){
    SsaControls c,d,before;uint8_t bytes[SSA_CONTROLS_BYTES];SsaControlState s={0};
    ssa_controls_defaults(&c);CHECK(ssa_controls_valid(&c));
    CHECK(ssa_controls_encode(&c,bytes,sizeof bytes)==1);
    memset(&d,0,sizeof d);CHECK(ssa_controls_decode(&d,bytes,sizeof bytes)==1 && ssa_controls_equal(&c,&d));
    before=d;
    for(unsigned i=0;i<sizeof bytes;++i)for(unsigned bit=0;bit<8;++bit){
        bytes[i]^=(uint8_t)(1u<<bit);CHECK(ssa_controls_decode(&d,bytes,sizeof bytes)==-1 && !memcmp(&d,&before,sizeof d));bytes[i]^=(uint8_t)(1u<<bit);
    }
    CHECK(ssa_controls_decode(&d,bytes,sizeof bytes-1)==-1);
    for(unsigned a=0;a<SSA_CTL_ACTIONS;++a)for(unsigned slot=0;slot<2;++slot){
        CHECK(ssa_controls_bind(&c,a,slot,'Z',0));
        for(unsigned i=0;i<SSA_CTL_ACTIONS;++i)for(unsigned j=0;j<2;++j)CHECK((c.keys[i][j]=='Z')==(i==a && j==slot));
        CHECK(ssa_controls_bind(&c,a,0,SSA_PAD_SOUTH,1));
        for(unsigned i=0;i<SSA_CTL_ACTIONS;++i)CHECK((c.pad[i]==SSA_PAD_SOUTH)==(i==a));
        CHECK(ssa_controls_encode(&c,bytes,sizeof bytes)==1 && ssa_controls_decode(&d,bytes,sizeof bytes)==1 && ssa_controls_equal(&c,&d));
    }
    CHECK(!ssa_controls_bind(&c,0,0,27,0) && !ssa_controls_bind(&c,0,0,SSA_PAD_GUIDE,1));
    ssa_controls_defaults(&c);CHECK(ssa_controls_bind(&c,SSA_CTL_FIRE,1,'F',0));
    ssa_controls_key(&s,SSA_CTL_MOUSE1,1);ssa_controls_key(&s,'F',1);ssa_controls_pad(&s,1u<<SSA_PAD_R2);
    CHECK(ssa_controls_resolve(&c,&s,1)==(1u<<SSA_CTL_FIRE));
    ssa_controls_key(&s,SSA_CTL_MOUSE1,0);CHECK(ssa_controls_resolve(&c,&s,1)==(1u<<SSA_CTL_FIRE));
    ssa_controls_key(&s,'F',0);CHECK(ssa_controls_resolve(&c,&s,1)==(1u<<SSA_CTL_FIRE));
    ssa_controls_block(&s);CHECK(!ssa_controls_resolve(&c,&s,1));
    ssa_controls_pad(&s,0);ssa_controls_pad(&s,1u<<SSA_PAD_R2);CHECK(ssa_controls_resolve(&c,&s,1)==(1u<<SSA_CTL_FIRE));
    c.enabled=0;CHECK(!ssa_controls_resolve(&c,&s,1));
    ssa_controls_key(&s,'W',1);CHECK(ssa_controls_resolve(&c,&s,1)==1);
    CHECK(!ssa_controls_resolve(&c,&s,0) && !ssa_controls_resolve(&c,&s,1));
    ssa_controls_key(&s,'W',0);ssa_controls_key(&s,'W',1);CHECK(ssa_controls_resolve(&c,&s,1)==1);
    ssa_controls_defaults(&c);
    SsaGamepadState p={0};double x,y;
    p.connected=1;p.right_x=32767;p.right_y=-32768;
    ssa_controls_look(&c,&p,&x,&y);CHECK(x==1 && y==-.8);
    c.invert_y=1;ssa_controls_look(&c,&p,&x,&y);CHECK(x==1 && y==.8);
    p.right_x=p.right_y=1000;ssa_controls_look(&c,&p,&x,&y);CHECK(x==0 && y==0);
    for(unsigned dz=5;dz<=40;++dz){c.deadzone=(uint8_t)dz;
        p.left_x=p.left_y=0;p.right_trigger=0;CHECK(!ssa_controls_pad_buttons(&c,&p));
        p.left_x=32767;p.left_y=-32768;p.right_trigger=32767;
        CHECK(ssa_controls_pad_buttons(&c,&p)==((1u<<SSA_PAD_MOVE_RIGHT)|(1u<<SSA_PAD_MOVE_UP)|(1u<<SSA_PAD_R2)));
        c.swap_sticks=1;ssa_controls_look(&c,&p,&x,&y);CHECK(x==1 && y==.8);c.swap_sticks=0;
    }
    p.connected=0;ssa_controls_look(&c,&p,&x,&y);CHECK(x==0 && y==0 && !ssa_controls_pad_buttons(&c,&p));
    CHECK(!strcmp(ssa_controls_pad_name(SSA_PAD_SOUTH,SSA_PAD_PLAYSTATION),"Cross"));
    CHECK(!strcmp(ssa_controls_pad_name(SSA_PAD_SOUTH,SSA_PAD_XBOX),"A"));
    printf("Controls: %u checks passed.\n",checks);return 0;
}
