/* NONMATCHING: decomp.wtf best score575 (82.0%). Native behavior is in
 * src/enemy_lifecycle.c; this candidate is excluded from exact-match counts. */
typedef struct DrainingEntity {
    u8 pad00[0x30];
    u16 flags;
    s16 health;
    u16 period;
    s16 countdown;
} DrainingEntity;
typedef struct DrainGame { u8 pad00[7]; u8 ticks; } DrainGame;
extern DrainGame *D_03004010;

void sub_08012E1C(DrainingEntity *entity) {
    u16 period = entity->period;
    if ((s16)entity->period != 0) {
        entity->countdown = -D_03004010->ticks + entity->countdown;
        if (entity->countdown < 0) {
            entity->health--;
            if (entity->health <= 0) {
                entity->countdown = 0;
                {
                    register u32 flags = 1;
                    flags |= entity->flags;
                    entity->flags = flags;
                }
            } else {
                entity->countdown = period;
            }
        }
    }
}
