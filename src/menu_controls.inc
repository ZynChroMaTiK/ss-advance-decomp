static unsigned controls_page(unsigned p){return p>=SSA_MENU_CONTROLS && p<=SSA_MENU_PAD_SETTINGS;}
static unsigned controls_rows(unsigned p){return p==SSA_MENU_CONTROLS?6:p==SSA_MENU_PAD_SETTINGS?9:SSA_CTL_ACTIONS;}
int ssa_menu_bind_input(SsaMenu *m,unsigned token,unsigned gamepad){
    if(!m || !m->control_capture || !controls_page(m->page))return 0;
    if(!gamepad && token==27){m->control_capture=0;return 1;}
    if(gamepad!=(unsigned)(m->page==SSA_MENU_PAD_BINDINGS))return 1;
    if(ssa_controls_bind(&m->controls,m->selection,m->control_slot,token,gamepad))m->control_capture=0;
    return 1;
}
/* One range definition drives pointer mapping, arrow limits and bar drawing. */
static int controls_range(const SsaMenu *m,unsigned page,unsigned row,unsigned *value,unsigned *min,unsigned *max){
    if(page==SSA_MENU_CONTROLS && row==3){*value=m->settings.mouse_sensitivity;*min=0;*max=SSA_MOUSE_RANGE;return 1;}
    if(page==SSA_MENU_PAD_SETTINGS && row>=2 && row<=4){
        *value=row==2?m->controls.sensitivity_x:row==3?m->controls.sensitivity_y:m->controls.deadzone;
        *min=row==4?5:1;*max=row==4?40:30;return 1;
    }
    return 0;
}
static void controls_range_set(SsaMenu *m,unsigned row,unsigned value){
    if(m->page==SSA_MENU_CONTROLS)m->settings.mouse_sensitivity=value;
    else if(row==2)m->controls.sensitivity_x=(uint8_t)value;
    else if(row==3)m->controls.sensitivity_y=(uint8_t)value;
    else m->controls.deadzone=(uint8_t)value;
}
static unsigned controls_pointer(SsaMenu *m,int x,int y,unsigned click){
    if(m->control_capture)return 0;
    unsigned n=controls_rows(m->page),first=list_sync(m,n);
    if(list_bar_pointer(m,n,x,y,click==1))return 0;
    if(x<16 || x>=224 || y<LIST_TOP || y>=LIST_TOP+LIST_HEIGHT)return 0;
    unsigned row=first,end=list_end(m->page,n,first);int row_top=LIST_TOP;
    while(row<end && y>=row_top+(int)list_row_height(m->page,row))row_top+=(int)list_row_height(m->page,row++);
    if(row>=end || y>=row_top+16)return 0; /* Margin below a range is not interactive. */
    m->selection=row;if(m->page==SSA_MENU_KEYS)m->control_slot=x>=176;
    unsigned value,min,max;
    if(controls_range(m,m->page,row,&value,&min,&max)){
        int top=row_top+8;
        if(click==2)return SSA_MENU_LEFT;
        if(click && y>=top && y<=top+BAR_HEIGHT && x>=PANEL_LEFT && x<=BAR_RIGHT)
            controls_range_set(m,row,min+(unsigned)(x-PANEL_LEFT)*(max-min)/BAR_SPAN);
        return 0;
    }
    if(click==2)return (m->page==SSA_MENU_CONTROLS?row==4:m->page==SSA_MENU_PAD_SETTINGS && row<8)?SSA_MENU_LEFT:0;
    return click?SSA_MENU_CONFIRM:0;
}
static void control_adjust(uint8_t *value,unsigned min,unsigned max,unsigned input){
    if(input&SSA_MENU_LEFT){if(*value>min)--*value;else *value=(uint8_t)max;}
    else{if(*value<max)++*value;else *value=(uint8_t)min;}
}
static void controls_step(SsaMenu *m,unsigned input){
    unsigned p=m->page,n=controls_rows(p);
    if(m->control_capture){if((input&SSA_MENU_BACK) || ++m->control_capture_ticks>=600)m->control_capture=0;return;}
    if(input&SSA_MENU_BACK){command(m,16);page(m,p==SSA_MENU_CONTROLS?SSA_MENU_OPTIONS:SSA_MENU_CONTROLS);
        m->selection=p==SSA_MENU_CONTROLS?7:p==SSA_MENU_KEYS?0:p==SSA_MENU_PAD_BINDINGS?1:2;return;}
    if(m->selection>=n)m->selection=n-1;move(m,input,n-1);list_sync(m,n);
    if(p==SSA_MENU_KEYS || p==SSA_MENU_PAD_BINDINGS){
        if(input&(SSA_MENU_LEFT|SSA_MENU_RIGHT)){
            if(p==SSA_MENU_KEYS)m->control_slot^=1;
            else{if(input&SSA_MENU_LEFT)m->selection=m->selection>=7?m->selection-7:0;
                else m->selection=m->selection+7<n?m->selection+7:n-1;list_sync(m,n);}command(m,12);}
        if(input&SSA_MENU_CONFIRM){
            if(p==SSA_MENU_PAD_BINDINGS && !m->control_pad_connected){command(m,17);return;}
            m->control_capture=1;m->control_capture_ticks=m->control_capture_ready=0;command(m,13);}
        return;
    }
    if(!(input&(SSA_MENU_CONFIRM|SSA_MENU_LEFT|SSA_MENU_RIGHT)))return;
    command(m,13);
    unsigned value,min,max;
    if(controls_range(m,p,m->selection,&value,&min,&max)){
        if(input&SSA_MENU_LEFT){if(value>min)--value;}else if(value<max)++value;
        controls_range_set(m,m->selection,value);return;
    }
    if(p==SSA_MENU_CONTROLS){
        if(m->selection<3){if(input&SSA_MENU_CONFIRM)page(m,SSA_MENU_KEYS+m->selection);}
        else if(m->selection==4)m->controls.invert_mouse^=1;
        else if(input&SSA_MENU_CONFIRM){ssa_controls_defaults(&m->controls);m->settings.mouse_sensitivity=SSA_MOUSE_DEFAULT;}
    }else{
        switch(m->selection){
        case 0:m->controls.enabled^=1;break;
        case 1:control_adjust(&m->controls.device,0,4,input);break;
        case 5:m->controls.invert_y^=1;break;
        case 6:m->controls.swap_sticks^=1;break;
        case 7:control_adjust(&m->controls.labels,0,2,input);break;
        case 8:if(input&SSA_MENU_CONFIRM){SsaControls original=m->controls;ssa_controls_defaults(&m->controls);
            memcpy(m->controls.keys,original.keys,sizeof original.keys);m->controls.invert_mouse=original.invert_mouse;}break;
        }
    }
}
static int controls_draw(SsaMenu *m,uint16_t *out,size_t pixels){
    unsigned p=m->draw_page,n=controls_rows(p),first=list_first_page(m,n,p),family=m->controls.labels?m->controls.labels-1:m->control_pad_family;
    const char *title=p==SSA_MENU_CONTROLS?"Controls":p==SSA_MENU_KEYS?"Keyboard / mouse":p==SSA_MENU_PAD_BINDINGS?"Controller bindings":"Controller settings";
    m->canvas.glyph_count=0;menu_center(m,title,8,0,3);
    char text[64];
    if(p==SSA_MENU_PAD_SETTINGS){
        snprintf(text,sizeof text,"%.38s",m->control_pad_connected?m->control_pad_name:"No controller connected");
        menu_center(m,text,24,1,4);
    }
    if(ssa_map_view_overlay(&m->canvas,out,pixels)!=1)return -1;
    for(unsigned i=first;i<list_end(p,n,first);++i){int y=LIST_TOP+(int)(list_offset(p,i)-list_offset(p,first));const char *label;char value[32]="";unsigned amount=0,min=0,max=0,check=0,checked=0;
        unsigned slider=controls_range(m,p,i,&amount,&min,&max);
        m->canvas.glyph_count=0;
        if(p==SSA_MENU_KEYS || p==SSA_MENU_PAD_BINDINGS){
            label=ssa_controls_action_name(i);
            menu_text(m,label,16,y,1,m->selection==i?3:4,104);
            if(p==SSA_MENU_KEYS)for(unsigned slot=0;slot<2;++slot){ssa_controls_key_name(m->controls.keys[i][slot],value,sizeof value);
                if(m->control_capture && m->selection==i && m->control_slot==slot)snprintf(value,sizeof value,"%s","...");
                menu_text(m,value,128+(int)slot*48,y,1,menu_value_palette(m->selection==i && m->control_slot==slot),40);}
            else{snprintf(value,sizeof value,"%s",m->control_capture && m->selection==i?"...":ssa_controls_pad_name(m->controls.pad[i],family));
                menu_text(m,value,144,y,1,menu_value_palette(m->selection==i),72);}
        }else{
            if(p==SSA_MENU_CONTROLS){static const char *labels[]={"Keyboard / mouse","Controller bindings","Controller settings","Mouse sensitivity","Invert mouse Y","Restore defaults"};label=labels[i];
                if(i==3)snprintf(value,sizeof value,"%u%%",(m->settings.mouse_sensitivity+1)*10);
                else if(i==4){check=1;checked=m->controls.invert_mouse;}
            }else{static const char *labels[]={"Controller","Device","Look sensitivity X","Look sensitivity Y","Stick dead zone","Invert look Y","Swap sticks","Button labels","Restore controller"};label=labels[i];
                switch(i){case 0:check=1;checked=m->controls.enabled;break;
                case 1:if(m->controls.device)snprintf(value,sizeof value,"%u",m->controls.device);else snprintf(value,sizeof value,"%s","Auto");break;
                case 2:snprintf(value,sizeof value,"%u%%",m->controls.sensitivity_x*10);break;
                case 3:snprintf(value,sizeof value,"%u%%",m->controls.sensitivity_y*10);break;
                case 4:snprintf(value,sizeof value,"%u%%",m->controls.deadzone);break;
                case 5:check=1;checked=m->controls.invert_y;break;
                case 6:check=1;checked=m->controls.swap_sticks;break;
                case 7:snprintf(value,sizeof value,"%s",m->controls.labels==1?"Xbox":m->controls.labels==2?"PlayStation":"Auto");break;}
            }
            menu_text(m,label,16,y,1,m->selection==i?3:4,slider?200:128);
            menu_text(m,value,slider?184:152,y+(slider?8:0),1,menu_value_palette(m->selection==i),slider?40:64);
        }
        if(ssa_map_view_overlay(&m->canvas,out,pixels)!=1)return -1;
        menu_focus(out,8,y,m->selection==i);
        if(slider)range_bar(out,y+8,amount-min,max-min,m->selection==i,0);
        if(check)checkbox(out,152,y,checked,m->selection==i,0);
    }
    const char *hint=m->control_capture?"Press input / Esc: cancel":p==SSA_MENU_KEYS?"Enter: bind  Del: clear  L/R: slot":p==SSA_MENU_PAD_BINDINGS?"Confirm: bind  X/Square: clear":"";
    if(m->control_capture){snprintf(text,sizeof text,"Press input: %us  Esc: cancel",(600-m->control_capture_ticks+59)/60);hint=text;}
    m->canvas.glyph_count=0;menu_center(m,hint,LIST_FOOTER,1,m->control_capture?0:4);
    if(ssa_map_view_overlay(&m->canvas,out,pixels)!=1)return -1;list_bar_draw(m,n,out);return 1;
}
