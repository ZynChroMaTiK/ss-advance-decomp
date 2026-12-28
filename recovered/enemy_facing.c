typedef struct EnemyFacingEntity {
    s32 x, y;
    u8 pad08[0x38];
    u8 desired_facing;
} EnemyFacingEntity;
extern u32 sub_080093E8(s32 x, s32 y, s32 *distance);

void sub_0800456C(EnemyFacingEntity *a, EnemyFacingEntity *b) {
    s32 x = a->x - b->x;
    s32 y = a->y - b->y;
    a->desired_facing = sub_080093E8(x >> 16, y >> 16, NULL) >> 8;
}
