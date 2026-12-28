/* NONMATCHING: decomp.wtf best score285 (95.4%). */
typedef struct CorpseEntity {
    s32 x, y, z;
    u8 pad0c[0x24];
    u16 flags;
    u8 pad32[0x1c];
    u16 timer;
    u8 pad50[0xf];
    u8 animation_done;
    u8 pad60[0x12];
    u16 floor;
} CorpseEntity;
typedef struct CorpseGame {
    u8 pad00[7];
    u8 ticks;
} CorpseGame;
extern CorpseGame *D_03004010;
extern void sub_080037E0(CorpseEntity *entity);

void sub_08012D9C(CorpseEntity *entity) {
    register CorpseGame **game = &D_03004010;
    s32 z = entity->z - ((*game)->ticks << 16);
    s32 floor;
    u16 *timer;
    entity->z = z;
    floor = entity->floor << 16;
    if (z < floor) entity->z = floor;
    if (entity->animation_done) {
        register u32 mask = 0xfffe;
        mask &= entity->flags;
        entity->flags = mask | 0x20;
    }
    timer = &entity->timer;
    *timer = *timer - (*game)->ticks;
    if ((s16)*timer <= 119) {
        register u32 mask = 0x40;
        mask |= entity->flags;
        entity->flags = mask;
    }
    if ((s16)*timer < 0) {
        register u32 mask;
        *timer = 0;
        mask = 0xffbf;
        mask &= entity->flags;
        entity->flags = mask;
        sub_080037E0(entity);
    }
}
