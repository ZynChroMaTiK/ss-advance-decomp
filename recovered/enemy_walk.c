/* NONMATCHING: typed candidate score656 (89.9%); native implementation in src/enemy_motion.c. */
typedef struct WalkingEntity {
    s32 x, y;
    u8 pad08[0x1c];
    s32 speed;
    u8 pad28[0x17];
    u8 facing;
} WalkingEntity;
typedef struct WalkingGame {
    u8 pad00[7];
    u8 ticks;
} WalkingGame;
extern WalkingGame *D_03004010;
extern u32 D_03004358;
extern u8 D_030000F0[];
extern void sub_080094E8(u32 heading, s32 *sine, s32 *cosine);
extern s32 sub_0800036C(void *code, s32 a, s32 b);
extern s32 sub_080043D0(WalkingEntity *entity, s32 x, s32 y);
extern void sub_08004CE0(WalkingEntity *entity);

s32 sub_08004498(WalkingEntity *entity) {
    s32 x, y;
    s32 result;
    s32 speed;
    register s32 dx;
    register s32 ticks;
    ++D_03004358;
    speed = entity->speed;
    sub_080094E8(((entity->facing << 24) + 0x80000000u) >> 16, &x, &y);
    dx = sub_0800036C(D_030000F0, x, speed);
    ticks = D_03004010->ticks;
    ticks *= dx;
    x = entity->x + ticks;
    y = entity->y + sub_0800036C(D_030000F0, y, speed) * D_03004010->ticks;
    result = sub_080043D0(entity, x, y);
    sub_08004CE0(entity);
    return result;
}
