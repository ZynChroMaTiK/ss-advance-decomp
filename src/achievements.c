#include "ssa/achievements.h"
#include "slave_ledge_route.h"
#include <string.h>
#include <limits.h>
static const SsaAchievementDefinition definitions[SSA_ACH_COUNT]={
    {"Sam I Am","Defeat 1,000 enemies.","Singleplayer / Co-op",SSA_ACH_THOUSAND,1000,SSA_ACH_KILLS,0,0},
    {"Gotta Kill 'Em All","Defeat all 12 enemy types, including both bosses.","Singleplayer / Co-op",SSA_ACH_BESTIARY,12,-3,0,0xfff},
    {"Walk Like an Egyptian","Complete all six levels of the Egypt chapter.","Base campaign / Co-op",SSA_ACH_EGYPT,6,-2,0,0x03f},
    {"Are You Not Entertained?","Complete all six levels of the Rome chapter.","Base campaign / Co-op",SSA_ACH_ROME,6,-2,0,0xfc0},
    {"Bad Boys","Complete a co-op level with at least two players.","Co-op",SSA_ACH_COMPANY,1,SSA_ACH_COOP_LEVELS,0,0},
    {"Who Wants Some?","Score your first deathmatch frag.","Deathmatch",SSA_ACH_FIRST_FRAG,1,SSA_ACH_FRAGS,0,0},
    {"You Da Man!","Win a deathmatch.","Deathmatch",SSA_ACH_FIRST_WIN,1,SSA_ACH_WINS,0,0},
    {"Hail to the King, Baby!","Win 10 deathmatches.","Deathmatch",SSA_ACH_TEN_WINS,10,SSA_ACH_WINS,0,0},
    {"Double the Gun, Double the Fun","Acquire a second Colt with Enhanced weapons enabled.","All modes / Enhanced",SSA_ACH_DUAL,1,-1,0,0},
    {"Guns. Lots of Guns.","Carry all 10 weapons at once.","All modes",SSA_ACH_ARSENAL,1,-1,0,0},
    {"I Am Speed","Complete all 12 Advance levels with bonus time left on Normal or higher.","Base campaign / Co-op",SSA_ACH_PAR_LEVELS,12,-4,0,0xfff},
    {"Assuming Direct Control","Kill an enemy with another enemy infected by your Prion gun.","Singleplayer",SSA_ACH_PRION_KILL,1,-1,0,0},
    {"Groovy!","Kill a boss with the chainsaw.","Singleplayer",SSA_ACH_CHAINSAW_BOSS,1,-1,0,0},
    {"Planet of the Apes","Kill 10 Gunrillas with the cannon.","Singleplayer",SSA_ACH_CANNON_GUNRILLAS,10,-6,0,0},
    {"You Shall Not Pass!","Jump the unopened barrier in Herkat Lower.","Base campaign / Co-op",SSA_ACH_BARRIER,1,-1,1,0},
    {"D***s Out for Harambe","Jump the secret-button ledge in Slave Compound. Great shortcut, Sam.","Base campaign / Co-op",SSA_ACH_SOFTLOCK,1,-1,1,0},
    {"Unlimited Power!","Infect a boss with Prion in Classic gameplay mode. Because it needed the help.","Classic gameplay / Campaign / Co-op",SSA_ACH_BOSS_PRION,1,-1,1,0},
    {"Back on Track","Switch the music to XM. A salute to 4mat.","Options",SSA_ACH_XM,1,-1,1,0},
    {"Shooting Blanks","Fire Time Strike without a target 10 times.","All modes",SSA_ACH_BLANK,10,-5,1,0},
    {"Window Shopping","Enter the Herkat Lower window and collect the Tommygun before opening its secret wall.","Base campaign / Co-op",SSA_ACH_TOMMY_WINDOW,1,-1,1,0},
    {"Pencil Erasers","Equip shirtless Sam in multiplayer.","Multiplayer",SSA_ACH_SHIRTLESS,1,-1,1,0},
    {"Waste of Time","Use Time Strike on a kamikaze.","Singleplayer",SSA_ACH_WASTE_TIME,1,-1,1,0},
    {"Mad Cow Disease","Infect a Werebull with the Prion gun.","Singleplayer / Co-op",SSA_ACH_WEREBULL_PRION,1,-1,1,0},
    {"Eviction Notice","Evict a tenant while they're fully hidden. Keep the deposit.","Singleplayer / Co-op",SSA_ACH_ROCKET_CRAB,1,-1,1,0}
};
static uint32_t add(uint32_t a,uint32_t b){return UINT32_MAX-a<b?UINT32_MAX:a+b;}
static unsigned bits(uint64_t n){unsigned count=0;for(;n;n&=n-1)++count;return count;}
static void unlock(SsaAchievements *a,unsigned id){a->unlocked|=UINT64_C(1)<<id;}
const SsaAchievementDefinition *ssa_achievement_at(unsigned row){return row<SSA_ACH_COUNT?&definitions[row]:NULL;}
const SsaAchievementDefinition *ssa_achievement_definition(unsigned id){
    for(unsigned i=0;i<SSA_ACH_COUNT;++i)if(definitions[i].id==id)return &definitions[i];return NULL;
}
uint64_t ssa_achievement_mask(void){
    uint64_t mask=0;for(unsigned i=0;i<SSA_ACH_COUNT;++i)mask|=UINT64_C(1)<<definitions[i].id;return mask;
}
unsigned ssa_achievement_concealed(const SsaAchievements *a,unsigned id){
    const SsaAchievementDefinition *d=ssa_achievement_definition(id);
    return d && d->hidden && (!a || !((a->unlocked>>id)&1));
}
uint64_t ssa_achievements_event(SsaAchievements *a,unsigned id){
    const SsaAchievementDefinition *d=ssa_achievement_definition(id);
    if(!a || !d || d->counter!=-1)return 0;
    uint64_t before=a->unlocked;unlock(a,id);return a->unlocked&~before;
}
unsigned ssa_achievement_shirtless_unlocked(const SsaAchievements *a){return a && (a->mental_levels&4095)==4095;}
unsigned ssa_achievement_count(const SsaAchievements *a){return a?bits(a->unlocked&ssa_achievement_mask()):0;}
unsigned ssa_achievement_progress(const SsaAchievements *a,unsigned id){
    const SsaAchievementDefinition *d=ssa_achievement_definition(id);if(!a || !d)return 0;
    unsigned n=d->counter>=0?a->counters[d->counter]:d->counter==-2?bits(a->base_levels&d->mask):d->counter==-3?bits(a->enemy_types&d->mask):d->counter==-4?bits(a->par_levels&d->mask):
        d->counter==-6?a->cannon_gunrillas:d->counter==-5?((a->unlocked>>id)&1?d->target:a->time_strike_blanks):(unsigned)((a->unlocked>>id)&1);
    return n>d->target?d->target:n;
}
uint64_t ssa_achievements_refresh(SsaAchievements *a){
    if(!a)return 0;uint64_t before=a->unlocked;
    for(unsigned i=0;i<SSA_ACH_COUNT;++i)if(definitions[i].counter!=-1 && ssa_achievement_progress(a,definitions[i].id)>=definitions[i].target)unlock(a,definitions[i].id);
    return a->unlocked&~before;
}
/* Original-map skips, read-only observations at consecutive simulation ticks.
 * Herkat follows the courtyard/side-step route; Slave Compound crosses its lip.
 * Loading at a position, discontinuities and ordinary routes award nothing. */
static void jump_observe(SsaAchievements *a,SsaAchievementTracker *t,const SsaAchievementSample *s){
    const SsaAchievementSample *p=&t->previous;
    int64_t dx=(int64_t)s->x-p->x,dy=(int64_t)s->y-p->y;
    if(s->map==1 && s->base_campaign && s->mode!=SSA_ACH_DEATHMATCH){
        unsigned visited=t->barrier_seen || (p->position_valid && p->sector==74);
        t->barrier_seen=visited || (s->position_valid && s->sector==74);
        /* Decide the first arrival below before the new latch blocks later
         * samples. A normal-route arrival or reverse trip must never rearm. */
        if(visited){t->jump_route=0;return;}
    }
    if(!s->base_campaign || s->mode==SSA_ACH_DEATHMATCH || !s->alive || !p->alive ||
       !s->position_valid || !p->position_valid || s->tick-p->tick!=1 ||
       dx>64*65536 || dx< -64*65536 || dy>64*65536 || dy< -64*65536){t->jump_route=0;return;}
    if(s->map==1){ /* Herkat Lower: courtyard8 -> side69/70 -> switch side74. */
        if(!s->barrier_raised || !p->barrier_raised){t->jump_route=0;return;}
        if(s->sector==74){if(t->jump_route==2)unlock(a,SSA_ACH_BARRIER);t->jump_route=0;}
        else if(s->sector==8)t->jump_route=1;
        else if(s->sector==69 || s->sector==70){
            if(t->jump_route==1 || p->sector==8)t->jump_route=2;
        }else if(s->sector==73){
            if(!t->jump_route && p->sector==8)t->jump_route=1;
        }else if((s->sector!=71 && s->sector!=72) || t->jump_route!=2)t->jump_route=0;
    }else if(s->map==3){ /* Slave Compound, raised lip beside secret switch566. */
        /* Enter the lip, then the lower area. The outer strip and side sectors
         * can lie between them; approach direction and airborne height do not
         * matter. A loaded baseline already on the lip is not an entry. */
        if(ssa_slave_ledge_route(&t->jump_route,p->sector,s->sector))unlock(a,SSA_ACH_SOFTLOCK);
    }else t->jump_route=0;
}
/* The window route is independent of the courtyard barrier route. Opening
 * the secret wall permanently cancels this attempt, even if it closes later. */
static void tommy_observe(SsaAchievements *a,SsaAchievementTracker *t,const SsaAchievementSample *s){
    const SsaAchievementSample *p=&t->previous;
    if(s->tommy_wall_open || p->tommy_wall_open)t->tommy_cancelled=1;
    int64_t dx=(int64_t)s->x-p->x,dy=(int64_t)s->y-p->y;
    if(t->tommy_cancelled || !s->base_campaign || s->map!=1 || s->mode==SSA_ACH_DEATHMATCH ||
       !s->alive || !p->alive || !s->position_valid || !p->position_valid || s->tick-p->tick!=1 ||
       dx>64*65536 || dx< -64*65536 || dy>64*65536 || dy< -64*65536){t->tommy_window=0;return;}
    if(p->sector!=28 && s->sector==28)t->tommy_window=1;
    if(t->tommy_window && s->tommygun_pickups!=p->tommygun_pickups){unlock(a,SSA_ACH_TOMMY_WINDOW);t->tommy_window=0;}
}
uint64_t ssa_achievements_observe(SsaAchievements *a,SsaAchievementTracker *t,const SsaAchievementSample *s){
    if(!a || !t || !s || s->mode>SSA_ACH_DEATHMATCH || !s->players || s->players>16)return 0;
    uint64_t before=a->unlocked;
    if(!t->active || s->mode!=t->previous.mode || s->map!=t->previous.map || s->generation!=t->previous.generation || s->tick<t->previous.tick){
        memset(t,0,sizeof *t);t->active=1;t->previous=*s;t->disqualified=!s->eligible;t->par_disqualified=!s->normal_or_higher;t->mental_disqualified=!s->mental_difficulty;t->tommy_cancelled=s->tommy_wall_open;return 0;
    }
    if(!s->eligible)t->disqualified=1;
    if(!s->normal_or_higher)t->par_disqualified=1;
    if(!s->mental_difficulty)t->mental_disqualified=1;
    if(t->disqualified){t->previous=*s;return 0;}
    uint32_t ticks=s->tick-t->previous.tick;
    if(ticks){
        t->active_ticks=add(t->active_ticks,ticks);
        jump_observe(a,t,s);tommy_observe(a,t,s);
        if(s->mode==SSA_ACH_SOLO){
            if(s->prion_kills!=t->previous.prion_kills)unlock(a,SSA_ACH_PRION_KILL);
            if(s->chainsaw_bosses!=t->previous.chainsaw_bosses)unlock(a,SSA_ACH_CHAINSAW_BOSS);
            if(s->strike_kamikazes!=t->previous.strike_kamikazes)unlock(a,SSA_ACH_WASTE_TIME);
            uint32_t count=add(a->cannon_gunrillas,s->cannon_gunrillas-t->previous.cannon_gunrillas);
            a->cannon_gunrillas=(uint16_t)(count>UINT16_MAX?UINT16_MAX:count);
        }
        /* Co-op samples contain only this player's attributed kills. */
        if(s->mode!=SSA_ACH_DEATHMATCH){
            if(s->rocket_crabs!=t->previous.rocket_crabs)unlock(a,SSA_ACH_ROCKET_CRAB);
            for(unsigned i=0;i<12;++i){uint32_t n=s->kills[i]-t->previous.kills[i];
                a->counters[SSA_ACH_KILLS]=add(a->counters[SSA_ACH_KILLS],n);
                if(n)a->enemy_types|=(uint16_t)(1u<<i);}
        }else a->counters[SSA_ACH_FRAGS]=add(a->counters[SSA_ACH_FRAGS],s->frags>=t->previous.frags?s->frags-t->previous.frags:0);
        if(s->alive){
            if(s->strike_firing && s->strike_empty && !t->previous.strike_firing)
                a->time_strike_blanks=add(a->time_strike_blanks,1);
            if(s->mode!=SSA_ACH_DEATHMATCH){
                if(s->boss_infections!=t->previous.boss_infections)unlock(a,SSA_ACH_BOSS_PRION);
                if(s->werebull_infections!=t->previous.werebull_infections)unlock(a,SSA_ACH_WEREBULL_PRION);
            }
        }
        if(s->dual)unlock(a,SSA_ACH_DUAL);
        if((s->weapons&1023)==1023)unlock(a,SSA_ACH_ARSENAL);
    }
    if(s->complete && !t->complete){
        t->complete=1;
        if(s->mode==SSA_ACH_DEATHMATCH){
            if(s->won)a->counters[SSA_ACH_WINS]=add(a->counters[SSA_ACH_WINS],1);
        }else if(s->alive && t->active_ticks){
            if(s->base_campaign && s->map<12){a->base_levels|=(uint16_t)(1u<<s->map);
                if(!t->mental_disqualified)a->mental_levels|=(uint16_t)(1u<<s->map);}
            if(s->mode==SSA_ACH_COOP && s->players>1)a->counters[SSA_ACH_COOP_LEVELS]=add(a->counters[SSA_ACH_COOP_LEVELS],1);
            /* Strictly positive original time bonus, using the full level clock. */
            if(s->base_campaign && s->map<12 && !t->par_disqualified && s->par_seconds &&
               (uint64_t)s->elapsed<(uint64_t)s->par_seconds*60)
                a->par_levels|=(uint16_t)(1u<<s->map);
        }
    }
    t->previous=*s;ssa_achievements_refresh(a);return a->unlocked&~before;
}
void ssa_achievements_merge(SsaAchievements *latest,const SsaAchievements *local,const SsaAchievements *committed){
    if(!latest || !local || !committed)return;
    for(unsigned i=0;i<SSA_ACH_COUNTERS;++i)latest->counters[i]=add(latest->counters[i],local->counters[i]>=committed->counters[i]?local->counters[i]-committed->counters[i]:0);
    latest->time_strike_blanks=add(latest->time_strike_blanks,local->time_strike_blanks>=committed->time_strike_blanks?local->time_strike_blanks-committed->time_strike_blanks:0);
    uint32_t count=add(latest->cannon_gunrillas,local->cannon_gunrillas>=committed->cannon_gunrillas?local->cannon_gunrillas-committed->cannon_gunrillas:0);
    latest->cannon_gunrillas=(uint16_t)(count>UINT16_MAX?UINT16_MAX:count);latest->mental_levels|=local->mental_levels;
    latest->unlocked|=local->unlocked;latest->base_levels|=local->base_levels;latest->enemy_types|=local->enemy_types;latest->par_levels|=local->par_levels;ssa_achievements_refresh(latest);
}
static void w32(uint8_t *p,uint32_t n){for(unsigned i=0;i<4;++i)p[i]=(uint8_t)(n>>(8*i));}
static uint32_t r32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint32_t checksum(const uint8_t *p){uint32_t n=2166136261u;for(unsigned i=0;i<60;++i)n=(n^p[i])*16777619u;return n;}
static int valid(const SsaAchievements *a){return a && !(a->unlocked>>SSA_ACH_ID_LIMIT) && !(a->base_levels&~4095u) && !(a->enemy_types&~4095u) && !(a->par_levels&~4095u) && !(a->mental_levels&~4095u);}
int ssa_achievements_encode(const SsaAchievements *a,void *out,size_t size){
    if(!valid(a) || !out || size<SSA_ACH_BYTES)return 0;
    /* Keep old bytes until new progress needs a versioned extension. */
    unsigned version=a->cannon_gunrillas || a->mental_levels || (a->unlocked>>38)?4:a->time_strike_blanks?3:a->par_levels || (a->unlocked>>32)?2:1;
    uint8_t p[SSA_ACH_BYTES]={0};memcpy(p,version==4?"SSACHV04":version==3?"SSACHV03":version==2?"SSACHV02":"SSACHV01",8);w32(p+8,(uint32_t)a->unlocked);w32(p+12,(uint32_t)(a->unlocked>>32));
    for(unsigned i=0;i<SSA_ACH_COUNTERS;++i)w32(p+16+4*i,a->counters[i]);
    w32(p+44,a->base_levels|((uint32_t)a->enemy_types<<16));w32(p+48,a->par_levels);w32(p+52,a->time_strike_blanks);w32(p+56,a->cannon_gunrillas|((uint32_t)a->mental_levels<<16));w32(p+60,checksum(p));memcpy(out,p,sizeof p);return 1;
}
int ssa_achievements_decode(SsaAchievements *a,const void *input,size_t size){
    if(!a || !input || size!=SSA_ACH_BYTES)return 0;
    const uint8_t *p=input;unsigned version=!memcmp(p,"SSACHV01",8)?1:!memcmp(p,"SSACHV02",8)?2:!memcmp(p,"SSACHV03",8)?3:!memcmp(p,"SSACHV04",8)?4:0;
    if(!version || r32(p+60)!=checksum(p))return 0;
    for(unsigned i=version==1?48:version==2?52:version==3?56:60;i<60;++i)if(p[i])return 0;
    if((version==1 && r32(p+12)) || (version>=2 && (r32(p+48)&~4095u)))return 0;
    SsaAchievements next={0};next.unlocked=r32(p+8)|((uint64_t)r32(p+12)<<32);
    for(unsigned i=0;i<SSA_ACH_COUNTERS;++i)next.counters[i]=r32(p+16+4*i);
    next.base_levels=(uint16_t)r32(p+44);next.enemy_types=(uint16_t)(r32(p+44)>>16);
    next.par_levels=version>=2?(uint16_t)r32(p+48):0;
    next.time_strike_blanks=version>=3?r32(p+52):0;
    if(version==4){next.cannon_gunrillas=(uint16_t)r32(p+56);next.mental_levels=(uint16_t)(r32(p+56)>>16);}
    if(version<4 && (next.unlocked>>38))return 0;
    if(!valid(&next))return 0;*a=next;return 1;
}
