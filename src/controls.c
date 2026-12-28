#include "ssa/controls.h"
#include <string.h>
#include <stdio.h>
void ssa_controls_defaults(SsaControls *c){
    static const uint16_t keys[SSA_CTL_ACTIONS]={'W','S','A','D',SSA_CTL_MOUSE1,32,'E','R',SSA_CTL_WHEEL_UP,SSA_CTL_WHEEL_DOWN,'Q','H','M',9,'P',0xbb,0xbd,'1','2','3','4','5','6','7','8','9','0'};
    static const uint8_t pad[SSA_CTL_ACTIONS]={SSA_PAD_MOVE_UP,SSA_PAD_MOVE_DOWN,SSA_PAD_MOVE_LEFT,SSA_PAD_MOVE_RIGHT,SSA_PAD_R2,SSA_PAD_SOUTH,SSA_PAD_L2,SSA_PAD_WEST,SSA_PAD_L1,SSA_PAD_R1,SSA_PAD_NORTH,SSA_PAD_EAST,SSA_PAD_LEFT,SSA_PAD_BACK,SSA_PAD_START,SSA_PAD_RIGHT,SSA_PAD_DOWN,0,SSA_PAD_UP};
    memset(c,0,sizeof *c);for(unsigned i=0;i<SSA_CTL_ACTIONS;++i){c->keys[i][0]=keys[i];c->pad[i]=pad[i];}
    c->keys[SSA_CTL_SCORE][1]='N';c->keys[SSA_CTL_ZOOM_IN][1]=0x6b;c->keys[SSA_CTL_ZOOM_OUT][1]=0x6d;
    c->enabled=1;c->sensitivity_x=10;c->sensitivity_y=8;c->deadzone=18;
}
static int token_valid(unsigned t){return t<SSA_CTL_TOKENS && t!=0x74 && t!=0x7a && t!=0x5b && t!=0x5c && t!=27;}
int ssa_controls_valid(const SsaControls *c){
    if(!c || c->enabled>1 || c->device>4 || c->sensitivity_x<1 || c->sensitivity_x>30 || c->sensitivity_y<1 || c->sensitivity_y>30 ||
       c->deadzone<5 || c->deadzone>40 || c->invert_y>1 || c->swap_sticks>1 || c->invert_mouse>1 || c->labels>2)return 0;
    for(unsigned i=0;i<SSA_CTL_ACTIONS;++i){if(c->pad[i]>=SSA_PAD_BUTTONS || c->pad[i]==SSA_PAD_GUIDE)return 0;
        for(unsigned j=0;j<2;++j)if(!token_valid(c->keys[i][j]))return 0;}
    return 1;
}
int ssa_controls_equal(const SsaControls *a,const SsaControls *b){
    return a && b && !memcmp(a->keys,b->keys,sizeof a->keys) && !memcmp(a->pad,b->pad,sizeof a->pad) &&
        a->enabled==b->enabled && a->device==b->device && a->sensitivity_x==b->sensitivity_x && a->sensitivity_y==b->sensitivity_y &&
        a->deadzone==b->deadzone && a->invert_y==b->invert_y && a->swap_sticks==b->swap_sticks && a->invert_mouse==b->invert_mouse && a->labels==b->labels;
}
static uint32_t checksum(const uint8_t *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned j=0;j<8;++j)c=(c>>1)^(0xedb88320u&-(c&1));}return ~c;}
int ssa_controls_encode(const SsaControls *c,uint8_t *p,size_t n){
    if(!p || n!=SSA_CONTROLS_BYTES || !ssa_controls_valid(c))return -1;
    memset(p,0,n);memcpy(p,"SSACTL01",8);
    p[8]=c->enabled;p[9]=c->device;p[10]=c->sensitivity_x;p[11]=c->sensitivity_y;p[12]=c->deadzone;
    p[13]=c->invert_y;p[14]=c->swap_sticks;p[15]=c->invert_mouse;p[16]=c->labels;
    unsigned at=20;for(unsigned i=0;i<SSA_CTL_ACTIONS;++i){for(unsigned j=0;j<2;++j){unsigned v=c->keys[i][j];p[at++]=(uint8_t)v;p[at++]=(uint8_t)(v>>8);}p[at++]=c->pad[i];}
    uint32_t crc=checksum(p,n-4);for(unsigned j=0;j<4;++j)p[n-4+j]=(uint8_t)(crc>>(8*j));return 1;
}
int ssa_controls_decode(SsaControls *c,const uint8_t *p,size_t n){
    if(!c || !p || n!=SSA_CONTROLS_BYTES || memcmp(p,"SSACTL01",8))return -1;
    uint32_t crc=0;for(unsigned j=0;j<4;++j)crc|=(uint32_t)p[n-4+j]<<(8*j);if(crc!=checksum(p,n-4))return -1;
    SsaControls next={0};next.enabled=p[8];next.device=p[9];next.sensitivity_x=p[10];next.sensitivity_y=p[11];next.deadzone=p[12];
    next.invert_y=p[13];next.swap_sticks=p[14];next.invert_mouse=p[15];next.labels=p[16];
    for(unsigned j=17;j<20;++j)if(p[j])return -1;
    unsigned at=20;for(unsigned i=0;i<SSA_CTL_ACTIONS;++i){for(unsigned j=0;j<2;++j){next.keys[i][j]=(uint16_t)(p[at]|p[at+1]<<8);at+=2;}next.pad[i]=p[at++];}
    for(;at<n-4;++at)if(p[at])return -1;
    if(!ssa_controls_valid(&next))return -1;
    *c=next;return 1;
}
int ssa_controls_bind(SsaControls *c,unsigned action,unsigned slot,unsigned token,unsigned gamepad){
    if(!ssa_controls_valid(c) || action>=SSA_CTL_ACTIONS || slot>1 || gamepad>1 ||
       (gamepad?(token>=SSA_PAD_BUTTONS || token==SSA_PAD_GUIDE):!token_valid(token)))return 0;
    if(gamepad){for(unsigned i=0;i<SSA_CTL_ACTIONS;++i)if(token && c->pad[i]==token)c->pad[i]=0;c->pad[action]=(uint8_t)token;}
    else{for(unsigned i=0;i<SSA_CTL_ACTIONS;++i)for(unsigned j=0;j<2;++j)if(token && c->keys[i][j]==token)c->keys[i][j]=0;c->keys[action][slot]=(uint16_t)token;}
    return 1;
}
void ssa_controls_key(SsaControlState *s,unsigned t,unsigned down){if(t && t<SSA_CTL_TOKENS){s->down[t]=(uint8_t)!!down;if(!down)s->blocked[t]=0;}}
void ssa_controls_pad(SsaControlState *s,uint32_t buttons){s->pad_down=buttons;s->pad_blocked&=buttons;}
void ssa_controls_block(SsaControlState *s){for(unsigned i=1;i<SSA_CTL_TOKENS;++i)s->blocked[i]|=s->down[i];s->pad_blocked|=s->pad_down;}
uint32_t ssa_controls_resolve(const SsaControls *c,SsaControlState *s,unsigned enabled){
    uint32_t held=0;if(!enabled)ssa_controls_block(s);
    else for(unsigned i=0;i<SSA_CTL_ACTIONS;++i){unsigned pressed=0;
        for(unsigned j=0;j<2;++j){unsigned t=c->keys[i][j];if(t && s->down[t] && !s->blocked[t])pressed=1;}
        if(c->enabled && c->pad[i] && (s->pad_down&~s->pad_blocked&(1u<<c->pad[i])))pressed=1;
        if(pressed)held|=1u<<i;}
    return s->held=held;
}
uint32_t ssa_controls_pad_buttons(const SsaControls *c,const SsaGamepadState *p){
    if(!p->connected || !c->enabled)return 0;
    uint32_t b=p->buttons;int x=c->swap_sticks?p->right_x:p->left_x,y=c->swap_sticks?p->right_y:p->left_y,d=c->deadzone*32767/100;
    if(x< -d)b|=1u<<SSA_PAD_MOVE_LEFT;
    if(x>d)b|=1u<<SSA_PAD_MOVE_RIGHT;
    if(y< -d)b|=1u<<SSA_PAD_MOVE_UP;
    if(y>d)b|=1u<<SSA_PAD_MOVE_DOWN;
    if(p->left_trigger>8192)b|=1u<<SSA_PAD_L2;
    if(p->right_trigger>8192)b|=1u<<SSA_PAD_R2;
    return b;
}
static double axis(int value,unsigned deadzone){double v=value/32767.0,d=deadzone/100.0,sign=v<0?-1:1;if(v<0)v=-v;if(v<=d)return 0;if(v>1)v=1;v=(v-d)/(1-d);return sign*v*v;}
void ssa_controls_look(const SsaControls *c,const SsaGamepadState *p,double *x,double *y){
    *x=*y=0;if(!p->connected || !c->enabled)return;
    *x=axis(c->swap_sticks?p->left_x:p->right_x,c->deadzone)*c->sensitivity_x/10.0;
    *y=axis(c->swap_sticks?p->left_y:p->right_y,c->deadzone)*c->sensitivity_y/10.0*(c->invert_y?-1:1);
}
const char *ssa_controls_action_name(unsigned i){
    static const char *names[SSA_CTL_ACTIONS]={"Move forward","Move backward","Strafe left","Strafe right","Fire","Jump","Use","Reload / respawn","Previous weapon","Next weapon","Last weapon","Change view","Automap","NETRICSA / scores","Pause","Map zoom in","Map zoom out","Chainsaw","Colt / dual Colt","Double shotgun","Tommy gun","Minigun","Rocket launcher","Prion gun","Time strike","Cannon","UMT"};
    return i<SSA_CTL_ACTIONS?names[i]:"";
}
void ssa_controls_key_name(unsigned t,char *out,size_t n){
    const char *s=NULL;
    switch(t){case 0:s="--";break;case 8:s="Bksp";break;case 9:s="Tab";break;case 13:s="Enter";break;case 16:s="Shift";break;case 17:s="Ctrl";break;case 18:s="Alt";break;case 32:s="Space";break;
    case 33:s="PgUp";break;case 34:s="PgDn";break;case 35:s="End";break;case 36:s="Home";break;case 37:s="Left";break;case 38:s="Up";break;case 39:s="Right";break;case 40:s="Down";break;case 45:s="Insert";break;case 46:s="Delete";break;
    case 0xa0:s="LShift";break;case 0xa1:s="RShift";break;case 0xa2:s="LCtrl";break;case 0xa3:s="RCtrl";break;case 0xa4:s="LAlt";break;case 0xa5:s="RAlt";break;
    case 0xbb:s="+";break;case 0xbd:s="-";break;case 0x6b:s="Num+";break;case 0x6d:s="Num-";break;
    case SSA_CTL_MOUSE1:s="Mouse1";break;case SSA_CTL_MOUSE2:s="Mouse2";break;case SSA_CTL_MOUSE3:s="Mouse3";break;case SSA_CTL_MOUSE4:s="Mouse4";break;case SSA_CTL_MOUSE5:s="Mouse5";break;case SSA_CTL_WHEEL_UP:s="Wheel+";break;case SSA_CTL_WHEEL_DOWN:s="Wheel-";break;}
    if(s)snprintf(out,n,"%s",s);else if((t>='A' && t<='Z') || (t>='0' && t<='9'))snprintf(out,n,"%c",(int)t);
    else if(t>=112 && t<=135)snprintf(out,n,"F%u",t-111);else if(t>=96 && t<=105)snprintf(out,n,"Num%u",t-96);else snprintf(out,n,"Key%u",t);
}
const char *ssa_controls_pad_name(unsigned t,unsigned family){
    static const char *xbox[SSA_PAD_BUTTONS]={"--","A","B","X","Y","View","Guide","Menu","L stick","R stick","LB","RB","D-pad up","D-pad down","D-pad left","D-pad right","LT","RT","Stick up","Stick down","Stick left","Stick right"};
    static const char *sony[SSA_PAD_BUTTONS]={"--","Cross","Circle","Square","Triangle","Share","PS","Options","L3","R3","L1","R1","D-pad up","D-pad down","D-pad left","D-pad right","L2","R2","Stick up","Stick down","Stick left","Stick right"};
    return t<SSA_PAD_BUTTONS?(family==SSA_PAD_XBOX?xbox[t]:sony[t]):"--";
}
