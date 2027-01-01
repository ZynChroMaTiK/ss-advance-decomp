#ifndef SSA_ENEMY_BALANCE_H
#define SSA_ENEMY_BALANCE_H
#include <stdint.h>
#include <limits.h>
/* Runtime revisions are distinct from the saved on/off preference. Existing
 * co-op descriptors retain their revisions; new launches select the current policy. */
enum {SSA_ENEMY_BALANCE_ORIGINAL=0,SSA_ENEMY_BALANCE_LEGACY=1,SSA_ENEMY_BALANCE_SE1_OLD=2,SSA_ENEMY_BALANCE_SE1_BLAST_OLD=3,SSA_ENEMY_BALANCE_SE1_SIZE_OLD=4,SSA_ENEMY_BALANCE_SE1_CHAIN_OLD=5,SSA_ENEMY_BALANCE_SE1_WEREBULL_OLD=6,SSA_ENEMY_BALANCE_SE1_IMPACT_OLD=7,SSA_ENEMY_BALANCE_SE1_SHOTGUN_OLD=8,SSA_ENEMY_BALANCE_SE1_STATIONARY_OLD=9,SSA_ENEMY_BALANCE_SE1_TUNED_OLD=10,SSA_ENEMY_BALANCE_SE1_PRION_OLD=11,SSA_ENEMY_BALANCE_SE1_ACTIVE_PRION_OLD=12,SSA_ENEMY_BALANCE_SE1_SLOW_PRION_OLD=13,SSA_ENEMY_BALANCE_SE1_FAST_PRION_OLD=14,SSA_ENEMY_BALANCE_SE1=15};
enum {SSA_CRAB_EXPOSE_TICKS=120}; /* Two seconds of active movement after surfacing. */
static inline unsigned ssa_balance_crab_rockets(unsigned revision){return revision>SSA_ENEMY_BALANCE_SE1_FAST_PRION_OLD && revision<=SSA_ENEMY_BALANCE_SE1;}
static inline unsigned ssa_balance_boss_prion(unsigned revision){return revision>=SSA_ENEMY_BALANCE_SE1_PRION_OLD && revision<=SSA_ENEMY_BALANCE_SE1;}
static inline unsigned ssa_balance_boss_prion_active(unsigned revision){return revision>=SSA_ENEMY_BALANCE_SE1_ACTIVE_PRION_OLD && revision<=SSA_ENEMY_BALANCE_SE1;}
/* Infected bosses run two controller steps per 60-Hz tick. Drain triggers
 * below zero: period3 gives 30HP/second, or 0.5% of a full infected bar/second.
 * Revision13 retains its five-second interval; normal enemies stay unchanged. */
static inline unsigned ssa_balance_prion_drain_period(unsigned revision,unsigned type){
    if(type>=0xd7 && type<=0xd8){
        if(revision>=SSA_ENEMY_BALANCE_SE1_FAST_PRION_OLD && revision<=SSA_ENEMY_BALANCE_SE1)return 3;
        if(revision==SSA_ENEMY_BALANCE_SE1_SLOW_PRION_OLD)return 599;
    }
    return 30;
}
enum {SSA_DIFFICULTY_TOURIST,SSA_DIFFICULTY_EASY,SSA_DIFFICULTY_NORMAL,SSA_DIFFICULTY_HARD,SSA_DIFFICULTY_SERIOUS,SSA_DIFFICULTY_MENTAL};
static inline unsigned ssa_balance_classic(unsigned revision){return revision>=SSA_ENEMY_BALANCE_SE1_OLD && revision<=SSA_ENEMY_BALANCE_SE1;}
static inline unsigned ssa_balance_blast(unsigned revision){return revision>=SSA_ENEMY_BALANCE_SE1_BLAST_OLD && revision<=SSA_ENEMY_BALANCE_SE1;}
static inline unsigned ssa_balance_sized_blast(unsigned revision){return revision>=SSA_ENEMY_BALANCE_SE1_SIZE_OLD && revision<=SSA_ENEMY_BALANCE_SE1;}
static inline unsigned ssa_balance_kamikaze(unsigned revision){return revision>=SSA_ENEMY_BALANCE_SE1_CHAIN_OLD && revision<=SSA_ENEMY_BALANCE_SE1;}
static inline unsigned ssa_balance_werebull(unsigned revision){return revision>=SSA_ENEMY_BALANCE_SE1_WEREBULL_OLD && revision<=SSA_ENEMY_BALANCE_SE1;}
static inline unsigned ssa_balance_kamikaze_health(unsigned revision){return revision>=SSA_ENEMY_BALANCE_SE1_CHAIN_OLD && revision<=SSA_ENEMY_BALANCE_SE1_WEREBULL_OLD?20:30;}
static inline unsigned ssa_balance_count(unsigned revision){return ssa_balance_classic(revision)?6:3;}
static inline unsigned ssa_balance_base(unsigned revision,unsigned d){
    static const unsigned base[6]={0,0,1,2,2,2};
    return ssa_balance_classic(revision)?base[d<6?d:2]:(d<3?d:1);
}
static inline unsigned ssa_balance_from_base(unsigned d){return d==0?0:d==2?4:2;}
static inline unsigned ssa_balance_health(unsigned revision,unsigned d){return ssa_balance_classic(revision) && d<2?200:100;}
static inline unsigned ssa_balance_ammo(unsigned revision,unsigned d){return ssa_balance_classic(revision) && (d<2 || d==4)?2:1;}
static inline const char *ssa_balance_name(unsigned d){
    static const char *names[]={"Tourist","Easy","Normal","Hard","Serious","Mental"};return names[d<6?d:2];
}
/* Opacity is presentation only: .5s in, .5s visible, .5s out, .75s hidden.
 * SE1's entity-ID offset123.456s is represented in1/3000s units. */
static inline unsigned ssa_balance_opacity(unsigned tick,unsigned id){
    unsigned t=(unsigned)(((uint64_t)(tick%135)*50+(uint64_t)id*5868)%6750);
    return t<1500?t*255/1500:t<3000?255:t<4500?(4500-t)*255/1500:0;
}
typedef struct SsaEnemyBalance {unsigned damage, movement, interval, boss_bullets, received;} SsaEnemyBalance;
static inline SsaEnemyBalance ssa_enemy_balance(unsigned revision,unsigned difficulty){
    static const SsaEnemyBalance legacy[3]={{50,85,125,75,100},{75,100,100,50,100},{125,115,80,40,100}};
    /* Croteam SE1.10 Game.cpp, EnemyBase::AdjustDifficulty and
     * GetGameDamageMultiplier: Tourist/Normal/Serious. The live enemy code
     * uses movement speed for fire intervals, not the unused attack-speed
     * array. Tourist takes half as many hits; Normal/Serious retain base HP.
     * Fixed50% automatic boss armor is an Advance adaptation, not an SE1 rule. */
    static const SsaEnemyBalance se1[6]={{25,100,100,50,200},{50,100,100,50,100},{100,100,100,50,100},{150,125,80,50,100},{200,125,80,50,100},{150,125,80,50,100}};
    return revision==SSA_ENEMY_BALANCE_LEGACY?legacy[difficulty<3?difficulty:1]:se1[difficulty<6?difficulty:2];
}
static inline int32_t ssa_enemy_balance_speed(int32_t speed,unsigned percent){
    int64_t n=(int64_t)speed*percent/100;
    return n>INT32_MAX?INT32_MAX:n<INT32_MIN?INT32_MIN:(int32_t)n;
}
static inline unsigned ssa_enemy_balance_period(unsigned ticks,unsigned percent){
    uint64_t n=((uint64_t)ticks*percent+99)/100;
    return n>65535?65535:(unsigned)n;
}
static inline uint32_t ssa_enemy_balance_damage(uint32_t damage,unsigned percent){
    uint64_t n=((uint64_t)damage*percent+99)/100;
    return n>UINT32_MAX?UINT32_MAX:(uint32_t)n;
}
/* Weapon IDs4/5 are Tommy Gun/Minigun. Per-shot armor avoids shared cooldowns
 * starving other co-op players and preserves shotgun/projectile burst damage. */
static inline uint32_t ssa_enemy_balance_boss_hit(unsigned revision,unsigned difficulty,
    unsigned type,unsigned weapon,uint32_t damage){
    if(revision && (type==0xd7 || type==0xd8) && (weapon==4 || weapon==5))
        return ssa_enemy_balance_damage(damage,ssa_enemy_balance(revision,difficulty).boss_bullets);
    return damage;
}
#endif
