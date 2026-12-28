typedef struct HazardEntity {
    u8 pad00[0x0a];
    s16 z;
    u8 pad0c[0x26];
    s16 health;
    u8 pad34[0x36];
    s16 sector;
} HazardEntity;
typedef struct HazardSector {
    u8 pad00[10];
    u8 material;
    u8 pad0b[9];
} HazardSector;
typedef struct HazardMap {
    u8 pad00[0x24];
    HazardSector *sectors;
} HazardMap;
typedef struct HazardLevel {
    u8 pad00[0x10];
    u16 counter;
} HazardLevel;
extern HazardMap *D_03004930;
extern HazardLevel *D_0300572C;
extern s32 sub_0800B338(s16 sector);
extern s32 sub_08003464(HazardEntity *entity);

void sub_0800354C(HazardEntity *entity) {
    HazardMap *map = D_03004930;
    s16 sector = entity->sector;
    s32 offset = sector * 20;
    u8 material = *(u8 *)((u8 *)map->sectors + offset + 10);
    if (material == 0xff || (material == 0x23 && D_0300572C->counter > 5)) {
        s16 z = entity->z;
        if (z == sub_0800B338(sector)) entity->health = 0;
    }
    if (sub_08003464(entity)) entity->health = 0;
}
