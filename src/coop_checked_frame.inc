int ssa_coop_checked_controls(SsaCoopChecked *c,int32_t sensitivity){
    if(!c || c->busy || c->scheduled || c->info.state!=SSA_CHECKED_ADMITTING ||
       ssa_pc_input_init(&c->input,sensitivity)!=1)return -1;
    c->scheduled=1;c->aim_mode=1;c->selection_generation=c->info.current.generation;
    return 1;
}
static int controls_active(const SsaCoopChecked *c){
    return c && !c->busy && c->scheduled && (c->info.state<SSA_CHECKED_DIVERGED || frozen(c));
}
int ssa_coop_checked_focus(SsaCoopChecked *c,int focused){
    if(!controls_active(c))return -1;
    ssa_pc_input_focus(&c->input,focused);
    if(!focused)c->weapon=c->variant=0;
    return 1;
}
int ssa_coop_checked_overlay(SsaCoopChecked *c,int open){
    if(!controls_active(c))return -1;
    ssa_pc_input_enable(&c->input,!open);
    if(open)c->weapon=c->variant=0;
    return 1;
}
static int selection_input(SsaCoopChecked *c,int key,int steps){
    if(!controls_active(c))return -1;
    if(!c->input.enabled || !c->input.focused || c->info.state>=SSA_CHECKED_DIVERGED ||
       c->world->players[c->world->local_player].inventory.health<=0)return 0;
    SsaWeaponSelection s;
    if(ssa_native_game_weapon_selection(c->world,&s)!=1)return -1;
    (void)ssa_weapon_selection_set(&s,c->weapon,c->variant);
    s.previous=c->previous_weapon;s.previous_variant=c->previous_variant;
    int changed=steps?ssa_weapon_selection_cycle(&s,steps):key=='Q'?ssa_weapon_selection_previous(&s):
        ssa_weapon_selection_direct(&s,ssa_weapon_order_id(key=='0'?9:(unsigned)(key-'1')));
    if(changed){c->weapon=s.weapon;c->variant=s.variant;}
    return changed;
}
int ssa_coop_checked_cycle_weapon(SsaCoopChecked *c,int steps){
    if(!steps)return controls_active(c)?0:-1;
    return selection_input(c,0,steps);
}
int ssa_coop_checked_key(SsaCoopChecked *c,int key,int down,int repeat){
    if(!controls_active(c))return -1;
    if((key>='0' && key<='9') || key=='Q'){
        if(down && !repeat)(void)selection_input(c,key,0);
        return 1;
    }
    return ssa_pc_input_key(&c->input,key,down,repeat);
}
int ssa_coop_checked_button(SsaCoopChecked *c,unsigned button,int down){
    return controls_active(c)?ssa_pc_input_button(&c->input,button,down):-1;
}
int ssa_coop_checked_relative(SsaCoopChecked *c,int32_t dx){
    return ssa_coop_checked_relative_xy(c,dx,0);
}
int ssa_coop_checked_relative_xy(SsaCoopChecked *c,int32_t dx,int32_t dy){
    return controls_active(c)?ssa_pc_input_relative(&c->input,dx,c->aim_mode && (c->world->coop_rules&SSA_ARENA_VERTICAL_AIM)?dy:0):-1;
}
int ssa_coop_checked_aim_mode(SsaCoopChecked *c,unsigned enabled){
    if(!controls_active(c) || enabled>1)return -1;
    c->aim_mode=enabled;if(!enabled)c->input.pending_pitch=0;return 1;
}
static int sample(SsaCoopChecked *c,uint64_t now,SsaCoopFrame *out){
    /* Keep the fractional millisecond remainder at normal cadence. If a full
     * extra interval elapsed, discard the backlog instead of replaying input. */
    uint64_t elapsed=now-c->sample_time;
    unsigned units=elapsed>=34?2000u:c->phase+(unsigned)elapsed*60;
    if(c->clock_started && units<1000)return 0;
    SsaPcInput copy=c->input;
    SsaPcInputSample p;
    if(ssa_pc_input_sample(&copy,&p)!=1)return stop(c,SSA_CHECKED_LOCAL);
    unsigned yaw=(uint32_t)p.yaw_delta&65535u;
    SsaCoopMoveCommand cmd={0};
    cmd.keys=p.keys;cmd.yaw_delta=yaw<32768?(int32_t)yaw:(int32_t)yaw-65536;
    cmd.fire_pressed=p.pressed;cmd.fire_held=p.held;cmd.controls_enabled=p.enabled;
    cmd.jump_down=p.jump_down;cmd.weapon=p.enabled?c->weapon:0;
    cmd.free_aim=p.enabled && c->aim_mode && (c->world->coop_rules&SSA_ARENA_VERTICAL_AIM);
    cmd.pitch_delta=cmd.free_aim?(p.pitch_delta< -32768?-32768:p.pitch_delta>32767?32767:p.pitch_delta):0;
    cmd.reload_pressed=p.enabled && p.reload_pressed && (c->world->coop_rules&SSA_ARENA_ENHANCED_WEAPONS);
    cmd.variant=cmd.weapon==2?c->variant:0;
    const SsaCoopSessionInfo *s=&c->info.current;
    unsigned respawn=p.reload_pressed && c->world->players[s->observer].inventory.health<=0;
    int r=submit(c,s->generation,s->tick,&cmd,now,respawn);
    if(r<=0)return r;
    c->input=copy;c->weapon=c->variant=0;
    if(p.view_toggle && (c->world->coop_rules&SSA_ARENA_THIRDPERSON))c->world->player.view.third_person^=1;
    c->phase=c->clock_started && units<2000?units-1000:0;
    c->sample_time=now;c->clock_started=1;
    out->sampled=1;out->command=cmd;
    return 1;
}
int ssa_coop_checked_frame(SsaCoopChecked *c,uint64_t now,
                           int (*draw)(void *,SsaNativeGame *),void *context,SsaCoopFrame *out){
    if(!c || !out || !c->scheduled || c->busy || ssa_coop_checked_poll(c,now)<0)return -1;
    if(c->selection_generation!=c->info.current.generation)reset_selection_generation(c);
    unsigned old_weapon=c->world->gameplay.weapon.current,old_variant=c->world->alternates.variant;
    int old_health=c->world->players[c->world->local_player].inventory.health;
    SsaCoopFrame frame={0};
    if(c->info.state==SSA_CHECKED_INPUT){
        if(!c->info.submitted && sample(c,now,&frame)<0)return -1;
        if(c->info.submitted){
            const SsaCoopSessionInfo *s=&c->info.current;
            int r=step(c,s->generation,s->tick,now);
            if(r<0)return -1;
            frame.advanced=(unsigned)r;
        }
    }
    /* Respawn may change generation inside this step. Clear old input now,
     * before returning to the window loop, so fresh post-respawn keys survive. */
    if(c->selection_generation!=c->info.current.generation)reset_selection_generation(c);
    else if(c->world->players[c->world->local_player].inventory.health<=0)
        c->weapon=c->variant=c->previous_weapon=c->previous_variant=0;
    else if(frame.advanced && ssa_weapon_selection_changed(old_weapon,old_variant,
        c->world->gameplay.weapon.current,c->world->alternates.variant,old_health,
        c->world->players[c->world->local_player].inventory.health)){
        c->previous_weapon=old_weapon;c->previous_variant=c->world->alternates.dual_colts?old_variant:0;
    }
    frame.state=c->info.state;frame.generation=c->info.current.generation;frame.tick=c->info.current.tick;
    if(draw){
        c->busy=1;
        frame.draw_failed=draw(context,c->world)!=1;
        c->busy=0;
    }
    *out=frame;
    return 1;
}
