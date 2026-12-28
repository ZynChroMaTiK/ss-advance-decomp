/* NONMATCHING: decomp.wtf best score 450 (92.2%); native behavior in src/enemy_motion.c. */
typedef struct TurningEntity {
    u8 pad00[0x3f];
    u8 facing;
    u8 desired_facing;
} TurningEntity;
typedef struct TurningGame {
    u8 pad00[7];
    u8 ticks;
} TurningGame;
extern TurningGame *D_03004010;

s32 sub_08004614(TurningEntity *entity, u32 desired) {
    u8 *current = &entity->facing;
    s32 facing;
    s32 next;
    s32 delta;
    desired = (u32)&entity->desired_facing;
    facing = *current;
    desired = *(u8 *)desired;
    delta = (desired - facing) << 8;
    if (delta > 32768) {
        *current = facing - D_03004010->ticks;
        delta -= 65536;
    } else if (delta > 0) {
        next = facing + D_03004010->ticks;
        goto store;
    } else if (delta < -32768) {
        *current = facing + D_03004010->ticks;
        delta += 65536;
    } else {
        next = facing - D_03004010->ticks;
store:
        *current = next;
    }
    return delta;
}
