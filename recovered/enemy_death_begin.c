typedef struct DyingEntity {
    u8 pad00[0x30];
    u16 flags;
    s16 health;
    u8 pad34[8];
    u16 type;
    u8 pad3e[0x10];
    s16 timer;
} DyingEntity;
extern void sub_0801C6B0(DyingEntity *entity);

void sub_08012D5C(DyingEntity *entity) {
    entity->health = 0;
    {
        register u32 mask = 0xfffd;
        mask &= entity->flags;
        entity->flags = mask;
    }
    sub_0801C6B0(entity);
    if ((u16)(entity->type - 0xd7) <= 1) {
        entity->timer = 720;
    } else {
        entity->timer = 360;
    }
}
