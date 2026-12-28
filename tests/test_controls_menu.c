#include "ssa/menu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"controls menu line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned checks;static uint16_t pixels[38402];
static void step(SsaMenu *m,unsigned in){CHECK(ssa_menu_step(m,in)==1);pixels[0]=123;pixels[38401]=456;
    CHECK(ssa_menu_draw(m,pixels+1,38400)==1 && pixels[0]==123 && pixels[38401]==456);}
static void capture(SsaMenu *m,const char *dir,const char *name){
    if(!dir)return;char path[1024];snprintf(path,sizeof path,"%s/%s.ppm",dir,name);FILE *f=fopen(path,"wb");CHECK(f);
    CHECK(ssa_menu_draw(m,pixels+1,38400)==1);fprintf(f,"P6\n240 160\n255\n");
    for(unsigned i=1;i<=38400;++i){unsigned v=pixels[i];uint8_t rgb[3]={(uint8_t)((v&31)*255/31),(uint8_t)(((v>>5)&31)*255/31),(uint8_t)(((v>>10)&31)*255/31)};CHECK(fwrite(rgb,1,3,f)==3);}CHECK(!fclose(f));
}
int main(int argc,char **argv){
    CHECK(argc>=2);uint8_t *rom=malloc(0x800000);SsaMenu *m=calloc(1,sizeof *m),*copy=malloc(sizeof *copy);CHECK(rom && m && copy);
    FILE *f=fopen(argv[1],"rb");CHECK(f && fread(rom,1,0x800000,f)==0x800000);fclose(f);
    CHECK(ssa_menu_init(m,rom,0x800000,0)==1);m->page=m->draw_page=SSA_MENU_OPTIONS;m->selection=4;m->fading=m->fade_volume=0;
    for(unsigned i=0;i<80;++i)step(m,0);capture(m,argc>2?argv[2]:NULL,"options");
    step(m,SSA_MENU_DOWN);CHECK(m->selection==7);step(m,SSA_MENU_CONFIRM);CHECK(m->page==SSA_MENU_CONTROLS);
    step(m,0);capture(m,argc>2?argv[2]:NULL,"controls");
    step(m,SSA_MENU_CONFIRM);CHECK(m->page==SSA_MENU_KEYS);step(m,0);
    step(m,SSA_MENU_CONFIRM);CHECK(m->control_capture);
    CHECK(ssa_menu_bind_input(m,'Z',0) && !m->control_capture && m->controls.keys[SSA_CTL_FORWARD][0]=='Z');
    step(m,SSA_MENU_RIGHT);CHECK(m->control_slot==1);step(m,SSA_MENU_CONFIRM);CHECK(ssa_menu_bind_input(m,SSA_CTL_MOUSE4,0));
    CHECK(m->controls.keys[SSA_CTL_FORWARD][1]==SSA_CTL_MOUSE4);
    step(m,SSA_MENU_CONFIRM);CHECK(ssa_menu_bind_input(m,27,0) && !m->control_capture && m->controls.keys[SSA_CTL_FORWARD][1]==SSA_CTL_MOUSE4);
    step(m,SSA_MENU_CONFIRM);for(unsigned i=0;i<600;++i)CHECK(ssa_menu_step(m,0)==1);CHECK(!m->control_capture);
    for(unsigned i=0;i<SSA_CTL_ACTIONS+5;++i)step(m,SSA_MENU_DOWN);CHECK(m->selection==SSA_CTL_ACTIONS-1 && m->level_scroll==SSA_CTL_ACTIONS-7);
    *copy=*m;CHECK(ssa_menu_draw(m,pixels+1,38400)==1 && !memcmp(m,copy,sizeof *m));
    CHECK(ssa_menu_scroll(m,-999));step(m,0);CHECK(m->selection==6 && !m->level_scroll);
    capture(m,argc>2?argv[2]:NULL,"keyboard");
    step(m,SSA_MENU_BACK);CHECK(m->page==SSA_MENU_CONTROLS);step(m,SSA_MENU_DOWN);step(m,SSA_MENU_CONFIRM);CHECK(m->page==SSA_MENU_PAD_BINDINGS);
    step(m,SSA_MENU_CONFIRM);CHECK(!m->control_capture);m->control_pad_connected=1;m->control_pad_family=SSA_PAD_PLAYSTATION;snprintf(m->control_pad_name,sizeof m->control_pad_name,"Virtual PlayStation controller");
    step(m,SSA_MENU_CONFIRM);CHECK(m->control_capture);CHECK(ssa_menu_bind_input(m,SSA_PAD_EAST,1) && !m->control_capture && m->controls.pad[0]==SSA_PAD_EAST && !m->controls.pad[SSA_CTL_VIEW]);
    step(m,0);capture(m,argc>2?argv[2]:NULL,"playstation");
    step(m,SSA_MENU_BACK);step(m,SSA_MENU_DOWN);step(m,SSA_MENU_CONFIRM);CHECK(m->page==SSA_MENU_PAD_SETTINGS);
    m->selection=4;step(m,SSA_MENU_RIGHT);CHECK(m->controls.deadzone==19);
    m->selection=5;step(m,SSA_MENU_CONFIRM);CHECK(m->controls.invert_y);
    m->selection=7;step(m,SSA_MENU_LEFT);CHECK(m->controls.labels==2);
    step(m,0);capture(m,argc>2?argv[2]:NULL,"controller-settings");
    m->selection=8;step(m,SSA_MENU_CONFIRM);CHECK(!m->controls.invert_y && m->controls.deadzone==18 && m->controls.keys[0][0]=='Z');
    step(m,SSA_MENU_BACK);m->selection=5;step(m,SSA_MENU_CONFIRM);SsaControls defaults;ssa_controls_defaults(&defaults);CHECK(ssa_controls_equal(&m->controls,&defaults));
    /* Controls sliders accept exact pointer endpoints, ignore label clicks,
     * clamp arrow input, and keep a scrolled controller viewport aligned. */
    for(unsigned which=0;which<4;++which){
        m->page=m->draw_page=which?SSA_MENU_PAD_SETTINGS:SSA_MENU_CONTROLS;
        m->selection=which?which+1:3;m->level_scroll=which?2:0;
        unsigned lo=which==3?5:which?1:0,hi=which==3?40:which?30:SSA_MOUSE_RANGE;
        int top=which?32+(int)(m->selection-2)*24:80;
        CHECK(!ssa_menu_pointer(m,32,top+11,1));step(m,SSA_MENU_LEFT);
        unsigned v=which==1?m->controls.sensitivity_x:which==2?m->controls.sensitivity_y:which==3?m->controls.deadzone:m->settings.mouse_sensitivity;
        CHECK(v==lo);
        CHECK(!ssa_menu_pointer(m,176,top+11,1));step(m,SSA_MENU_RIGHT);
        v=which==1?m->controls.sensitivity_x:which==2?m->controls.sensitivity_y:which==3?m->controls.deadzone:m->settings.mouse_sensitivity;
        CHECK(v==hi);
        CHECK(!ssa_menu_pointer(m,32,top,1));step(m,0);
        v=which==1?m->controls.sensitivity_x:which==2?m->controls.sensitivity_y:which==3?m->controls.deadzone:m->settings.mouse_sensitivity;
        CHECK(v==hi);
        CHECK(!ssa_menu_pointer(m,104,top+11,1));step(m,0);
        v=which==1?m->controls.sensitivity_x:which==2?m->controls.sensitivity_y:which==3?m->controls.deadzone:m->settings.mouse_sensitivity;
        CHECK(v==lo+(hi-lo)/2);
        *copy=*m;CHECK(ssa_menu_draw(m,pixels+1,38400)==1 && !memcmp(m,copy,sizeof *m));
    }
    m->page=m->draw_page=SSA_MENU_CONTROLS;m->selection=4;m->level_scroll=0;
    step(m,ssa_menu_pointer(m,155,107,1));CHECK(m->controls.invert_mouse);
    m->page=m->draw_page=SSA_MENU_PAD_SETTINGS;m->selection=0;
    step(m,ssa_menu_pointer(m,155,35,1));CHECK(!m->controls.enabled);
    m->selection=5;step(m,0);CHECK(m->level_scroll==1);
    step(m,ssa_menu_pointer(m,155,123,1));CHECK(m->controls.invert_y);
    m->selection=6;step(m,0);CHECK(m->level_scroll==2);
    step(m,ssa_menu_pointer(m,155,123,1));CHECK(m->controls.swap_sticks);
    CHECK(pixels[1+123*240+155]==0x03ff);
    capture(m,argc>2?argv[2]:NULL,"controller-settings-top");
    m->page=m->draw_page=SSA_MENU_SETTINGS;m->selection=0;m->settings.renderer=SSA_RENDER_SOFTWARE;
    step(m,SSA_MENU_DOWN);CHECK(m->selection==3);
    m->settings.renderer=SSA_RENDER_GBA;m->selection=0;
    step(m,SSA_MENU_DOWN);CHECK(m->selection==4);step(m,SSA_MENU_UP);CHECK(!m->selection);
    m->settings.renderer=SSA_RENDER_SOFTWARE;capture(m,argc>2?argv[2]:NULL,"settings");
    /* Reverse clicks act on values, never open pages/reset bindings. Margin
     * clicks leave both selection and value untouched after the range bar. */
    m->page=m->draw_page=SSA_MENU_CONTROLS;m->selection=3;m->level_scroll=0;m->settings.mouse_sensitivity=9;
    step(m,ssa_menu_pointer(m,100,92,2));CHECK(m->settings.mouse_sensitivity==8);
    CHECK(!ssa_menu_pointer(m,100,100,1) && m->selection==3 && m->settings.mouse_sensitivity==8);
    CHECK(!ssa_menu_pointer(m,100,32,2) && m->page==SSA_MENU_CONTROLS);
    m->page=m->draw_page=SSA_MENU_PAD_SETTINGS;m->selection=1;m->level_scroll=0;m->controls.device=0;
    step(m,ssa_menu_pointer(m,160,50,2));CHECK(m->controls.device==4);
    CHECK(ssa_menu_scroll(m,999));step(m,0);CHECK(m->selection==3 && m->level_scroll==3);
    m->selection=8;step(m,0);CHECK(m->level_scroll==3);
    CHECK(!ssa_menu_pointer(m,160,132,2) && m->page==SSA_MENU_PAD_SETTINGS);
    m->page=m->draw_page=SSA_MENU_SETTINGS;m->settings.renderer=SSA_RENDER_SOFTWARE;m->settings.music_style=0;
    step(m,ssa_menu_pointer(m,160,74,2));CHECK(m->settings.music_style==SSA_MUSIC_XM);
    m->selection=0;CHECK(!ssa_menu_pointer(m,100,108,2) && !m->selection);
    CHECK(!ssa_menu_pointer(m,100,136,2) && m->page==SSA_MENU_SETTINGS);
    free(copy);free(m);free(rom);printf("Controls menu: %u checks passed.\n",checks);return 0;
}
