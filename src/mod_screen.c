#include "ssa/mod_screen.h"
#include <string.h>
int ssa_mod_screen_init(SsaModScreen *s,const uint8_t *rom,size_t size,unsigned language,const SsaModPanel *p,unsigned count,unsigned music){
    SsaCampaignPanel panels[4];unsigned i;
    if(!s || !p || !count || count>4)return -1;
    memset(s,0,sizeof(*s));
    for(i=0;i<count;++i)panels[i]=(SsaCampaignPanel){p[i].text,p[i].pixels,p[i].ticks};
    if(ssa_campaign_screen_init_custom(&s->screen,rom,size,language,music,panels,count)!=1)return -1;
    s->panel=p;s->count=count;return 1;
}
int ssa_mod_screen_step(SsaModScreen *s,uint32_t input){int result;
    if(!s || !s->panel)return -1;
    result=ssa_campaign_screen_step(&s->screen,input);s->done=s->screen.done;return result;
}
int ssa_mod_screen_draw(SsaModScreen *s,uint16_t *out){return s?ssa_campaign_screen_draw(&s->screen,out,240*160):-1;}
