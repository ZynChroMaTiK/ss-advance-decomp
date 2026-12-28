typedef struct EnemyDistancePosition {
    s32 x, y;
} EnemyDistancePosition;
extern s32 sub_080093E8(s32 x, s32 y, s32 *distance);

s32 sub_080045C4(EnemyDistancePosition *a, EnemyDistancePosition *b) {
    s32 distance;
    s32 x = a->x - b->x;
    s32 y = a->y - b->y;
    sub_080093E8(x >> 16, y >> 16, &distance);
    return distance;
}
