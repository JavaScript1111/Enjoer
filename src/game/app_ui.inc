/* Material-style interface drawn with Vulkan 2D primitives. */
enum { APP_NONE, APP_MENU, APP_THEME, APP_MORE, APP_BANNER, APP_INPUT,
       APP_CHIP0, APP_CHIP1, APP_CHIP2, APP_CHIP3, APP_FILLED, APP_TONAL, APP_OUTLINED,
       APP_DARK, APP_NOTIF, APP_AUTOSAVE, APP_LOG, APP_FAB, APP_NAV0, APP_NAV1, APP_NAV2,
       APP_SNACK_ACTION, APP_DIALOG_CANCEL, APP_DIALOG_OK, APP_SCRIM,
       APP_ACCESS_APPS, APP_ACCESS_SPECIAL, APP_ACCESS_ADMIN };
enum { UNDO_NONE, UNDO_CHIP, UNDO_BANNER, UNDO_TEXT, UNDO_FAB, UNDO_FILLED, UNDO_DISMISS };
typedef struct { float x,y,w,h; } AppBox;
static int app_page, app_dark, app_notif, app_autosave, app_category, app_previous_category;
static int app_pointer, app_pressed, app_scrolling, app_dialog, app_dialog_kind;
static int app_ripple_button, app_nav, app_banner, app_count, app_undo, app_input_focus;
static float app_down_x, app_down_y, app_down_scroll, app_scroll, app_ripple_x, app_ripple_y, app_ripple_time;
static float app_snack_time, app_progress_time, app_ripple_release;
static float app_switch_pos[3], app_theme_pos, app_progress_pos;
static float app_dialog_anim, app_snack_anim;
static float app_layer_opacity = 1;
static int app_progress;
static char app_input[384], app_old_input[384], app_snack[384], app_log[2048];
static const char *app_categories[] = {"Java", "Kotlin", "Compose", "Flutter"};

/* A 360dp content column is centered; bars fill the window. */
static float app_scale(void) { return fmaxf(0.1f, fminf(screen_w/360.0f, screen_h/360.0f)); }
static float app_left(void) { return (screen_w-360.0f*app_scale())*0.5f; }
static float app_height(void) { return screen_h/app_scale(); }
static float app_max_scroll(void) { return fmaxf(0, (app_nav==1 ? 480.0f : 1370.0f+app_count*60)-(app_height()-80)); }
static uint32_t app_gray(unsigned v) { return 0xff000000u | v | (v<<8) | (v<<16); }
static uint32_t app_mix(uint32_t a,uint32_t b,float t) {
    unsigned r=(unsigned)(((a>>16)&255)*(1-t)+((b>>16)&255)*t+0.5f);
    unsigned g=(unsigned)(((a>>8)&255)*(1-t)+((b>>8)&255)*t+0.5f);
    unsigned bl=(unsigned)((a&255)*(1-t)+(b&255)*t+0.5f);
    return 0xff000000u | (r<<16) | (g<<8) | bl;
}
static uint32_t app_surface(void) { return app_mix(app_gray(250),app_gray(20),app_theme_pos); }
static uint32_t app_container(void) { return app_mix(app_gray(242),app_gray(34),app_theme_pos); }
static uint32_t app_card(void) { return app_mix(app_gray(233),app_gray(43),app_theme_pos); }
static uint32_t app_high(void) { return app_mix(app_gray(227),app_gray(54),app_theme_pos); }
static uint32_t app_fg(void) { return app_mix(app_gray(29),app_gray(230),app_theme_pos); }
static uint32_t app_muted(void) { return app_mix(app_gray(73),app_gray(199),app_theme_pos); }
static uint32_t app_outline(void) { return app_mix(app_gray(121),app_gray(148),app_theme_pos); }
static uint32_t app_primary(void) { return app_mix(0xff6750a4u,0xffd0bcffu,app_theme_pos); }
static uint32_t app_onprimary(void) { return app_mix(0xffffffffu,0xff381e72u,app_theme_pos); }
static uint32_t app_tonal(void) { return app_mix(0xffe8def8u,0xff4a4458u,app_theme_pos); }
static uint32_t app_ontonal(void) { return app_mix(0xff1d192bu,0xffe8def8u,app_theme_pos); }
static uint32_t app_hero(void) { return app_mix(0xffeaddffu,0xff4f378bu,app_theme_pos); }
static uint32_t app_onhero(void) { return app_mix(0xff21005du,0xffeaddffu,app_theme_pos); }
static float app_approach(float current,float target,float step,float duration) {
    if(current<target) return fminf(target,current+step/duration);
    return fmaxf(target,current-step/duration);
}
static float app_ease(float t) { return t*t*(3-2*t); }
static void app_log_add(const char *msg) {
    size_t len = strlen(app_log), add = strlen(msg);
    if (len + add + 2 >= sizeof(app_log)) { app_log[0] = 0; len = 0; }
    snprintf(app_log+len, sizeof(app_log)-len, "%s\n", msg);
}
static void app_show_snack(const char *message, int undo) {
    snprintf(app_snack,sizeof(app_snack),"%s",message); app_undo=undo; app_snack_time=5;
}
static void app_reset(void) {
    app_page = app_dark = app_autosave = app_category = app_previous_category = 0;
    app_notif = app_banner = 1; app_nav = app_count = app_dialog = app_dialog_kind = 0;
    app_pointer=-1; app_pressed=app_scrolling=app_ripple_button=0; app_scroll=0; app_snack_time=0;
    app_theme_pos=app_dialog_anim=app_snack_anim=0; app_ripple_release=-1;
    app_switch_pos[0]=0; app_switch_pos[1]=1; app_switch_pos[2]=0;
    app_progress=40; app_progress_pos=40; app_progress_time=0; app_input_focus=0; app_input[0]=app_old_input[0]=app_log[0]=0;
    app_log_add("Приложение запущено (Material You)");
}
static AppBox app_box(int id) {
    float h=app_height();
    switch(id) {
    case APP_ACCESS_APPS:return (AppBox){24,148,312,48};
    case APP_ACCESS_SPECIAL:return (AppBox){24,260,312,48};
    case APP_ACCESS_ADMIN:return (AppBox){24,372,312,48};
    case APP_MENU:return (AppBox){8,8,70,48}; case APP_THEME:return (AppBox){216,8,70,48}; case APP_MORE:return (AppBox){288,8,64,48};
    case APP_BANNER:return (AppBox){284,150,60,56}; case APP_INPUT:return (AppBox){16,232,328,56};
    case APP_CHIP0:return (AppBox){16,334,64,32}; case APP_CHIP1:return (AppBox){88,334,70,32};
    case APP_CHIP2:return (AppBox){166,334,82,32}; case APP_CHIP3:return (AppBox){256,334,88,32};
    case APP_FILLED:return (AppBox){16,420,98,40}; case APP_TONAL:return (AppBox){122,420,96,40}; case APP_OUTLINED:return (AppBox){226,420,118,40};
    case APP_DARK:return (AppBox){16,476,328,56}; case APP_NOTIF:return (AppBox){16,532,328,56}; case APP_AUTOSAVE:return (AppBox){16,588,328,56};
    case APP_LOG:return (AppBox){16,1060+app_count*60,328,110};
    case APP_FAB:return (AppBox){240,h-152,104,56};
    case APP_NAV0:return (AppBox){0,h-80,120,80}; case APP_NAV1:return (AppBox){120,h-80,120,80}; case APP_NAV2:return (AppBox){240,h-80,120,80};
    case APP_SNACK_ACTION:return (AppBox){265,h-224+(1-app_ease(app_snack_anim))*70,70,50};
    case APP_DIALOG_CANCEL:return (AppBox){156,h/2+65,85,42}; case APP_DIALOG_OK:return (AppBox){240,h/2+65,96,42};
    default:return (AppBox){0,0,0,0};
    }
}
static int app_inside(AppBox b,float x,float y) { return x>=b.x && x<b.x+b.w && y>=b.y && y<b.y+b.h; }
static int app_is_content(int id) { return (id >= APP_BANNER && id <= APP_LOG) || (id >= APP_ACCESS_APPS && id <= APP_ACCESS_ADMIN); }
static int app_hit(float x,float y) {
    if (app_dialog) {
        if(app_inside(app_box(APP_DIALOG_CANCEL),x,y)) return APP_DIALOG_CANCEL;
        if(app_inside(app_box(APP_DIALOG_OK),x,y)) return APP_DIALOG_OK;
        return APP_SCRIM;
    }
    if (app_snack_time>0 && app_undo && app_inside(app_box(APP_SNACK_ACTION),x,y)) return APP_SNACK_ACTION;
    if(app_nav==1) {
        if(app_inside(app_box(APP_THEME),x,y)) return APP_THEME;
        for(int i=APP_NAV0;i<=APP_NAV2;i++) if(app_inside(app_box(i),x,y)) return i;
        for(int i=APP_ACCESS_APPS;i<=APP_ACCESS_ADMIN;i++) if(y>=64 && y<app_height()-80 && app_inside(app_box(i),x,y+app_scroll)) return i;
        return APP_NONE;
    }
    for(int i=APP_MENU;i<=APP_MORE;i++) if(app_inside(app_box(i),x,y)) return i;
    if(app_inside(app_box(APP_FAB),x,y)) return APP_FAB;
    for(int i=APP_NAV0;i<=APP_NAV2;i++) if(app_inside(app_box(i),x,y)) return i;
    if(y<64 || y>=app_height()-80) return APP_NONE;
    y+=app_scroll;
    for(int i=APP_BANNER;i<=APP_LOG;i++) if((i!=APP_BANNER || app_banner) && app_inside(app_box(i),x,y)) return i;
    return APP_NONE;
}
static void app_set_keyboard(int focus) {
    app_input_focus=focus;
    if(focus) { keyboard_clear(); keyboard_type(focus==1 ? app_input : app_log); keyboard_show(); }
    else keyboard_hide();
}
static void app_submit(void) {
    if(!app_input[0]) { app_show_snack("Сначала введите сообщение",UNDO_NONE); return; }
    snprintf(app_old_input,sizeof(app_old_input),"%s",app_input); app_input[0]=0;
    if(app_input_focus) { keyboard_clear(); app_set_keyboard(0); }
    app_log_add("Сообщение отправлено"); app_show_snack("Сообщение отправлено",UNDO_TEXT);
}
static void app_activate(int id) {
    if(id>=APP_ACCESS_APPS && id<=APP_ACCESS_ADMIN) {
        if(!ds_open_access_settings(id-APP_ACCESS_APPS)) app_show_snack("Доступно только на Android",UNDO_NONE);
    }
    else if (id==APP_THEME || id==APP_DARK) { app_dark=!app_dark; app_log_add(app_dark?"Тема: тёмная":"Тема: светлая"); }
    else if(id==APP_MENU) { app_dialog=1; app_dialog_kind=0; }
    else if(id==APP_MORE) app_show_snack("Дополнительные опции",UNDO_DISMISS);
    else if(id==APP_BANNER) { app_banner=0; app_log_add("Баннер скрыт"); app_show_snack("Баннер скрыт",UNDO_BANNER); }
    else if(id==APP_INPUT || id==APP_LOG) app_set_keyboard(id==APP_INPUT ? 1 : 2);
    else if(id>=APP_CHIP0 && id<=APP_CHIP3) { int cat=id-APP_CHIP0; if(cat!=app_category) { app_previous_category=app_category; app_category=cat; app_log_add("Категория изменена"); app_show_snack(app_categories[cat],UNDO_CHIP); } }
    else if(id==APP_FILLED) { app_log_add("Filled button нажата"); app_show_snack("Filled button нажата",UNDO_FILLED); }
    else if(id==APP_TONAL) app_submit();
    else if(id==APP_OUTLINED) { app_dialog=1; app_dialog_kind=1; }
    else if(id==APP_NOTIF) { app_notif=!app_notif; app_show_snack(app_notif?"Уведомления включены":"Уведомления выключены",UNDO_NONE); }
    else if(id==APP_AUTOSAVE) { app_autosave=!app_autosave; app_show_snack(app_autosave?"Автосохранение включено":"Автосохранение выключено",UNDO_NONE); }
    else if(id==APP_FAB) { app_nav=1; app_scroll=0; }
    else if(id>=APP_NAV0 && id<=APP_NAV2) { app_nav=id-APP_NAV0; app_scroll=0; app_log_add("Навигация изменена"); }
    else if(id==APP_SNACK_ACTION) { int undo=app_undo; app_undo=UNDO_NONE; if(undo==UNDO_DISMISS) { app_snack_time=0; return; } if(undo==UNDO_CHIP) app_category=app_previous_category; else if(undo==UNDO_BANNER) app_banner=1; else if(undo==UNDO_TEXT) snprintf(app_input,sizeof(app_input),"%s",app_old_input); else if(undo==UNDO_FAB && app_count>0) app_count--; app_log_add("Действие отменено"); app_show_snack("Действие отменено",UNDO_NONE); }
    else if(id==APP_DIALOG_CANCEL || id==APP_DIALOG_OK || id==APP_SCRIM) { app_dialog=0; app_show_snack(id==APP_DIALOG_OK?"Действие выполнено":"Отменено пользователем",UNDO_NONE); }
}
static void app_update(void) {
    float step=(float)clamp(dt,0,0.05);
    if(app_ripple_button) {
        app_ripple_time=fminf(0.25f,app_ripple_time+step);
        if(app_ripple_release>=0) {
            app_ripple_release+=step;
            if(app_ripple_time>=0.25f && app_ripple_release>=0.40f) app_ripple_button=0;
        }
    }
    if(app_snack_time>0) app_snack_time=fmaxf(0,app_snack_time-step);
    app_progress_time+=step; if(app_progress_time>=1.5f) { app_progress_time-=1.5f; app_progress=(app_progress+1)%101; }
    app_theme_pos=app_approach(app_theme_pos,(float)app_dark,step,0.3f);
    app_switch_pos[0]=app_approach(app_switch_pos[0],(float)app_dark,step,0.2f);
    app_switch_pos[1]=app_approach(app_switch_pos[1],(float)app_notif,step,0.2f);
    app_switch_pos[2]=app_approach(app_switch_pos[2],(float)app_autosave,step,0.2f);
    app_dialog_anim=app_approach(app_dialog_anim,(float)(app_dialog!=0),step,0.25f);
    app_snack_anim=app_approach(app_snack_anim,(float)(app_snack_time>0),step,0.3f);
    if(app_progress_pos != (float)app_progress) {
        app_progress_pos += ((float)app_progress-app_progress_pos)*fminf(1.0f,step/0.3f*3.0f);
        if(fabsf(app_progress_pos-app_progress)<0.01f) app_progress_pos=(float)app_progress;
    }
    if(app_input_focus) {
        if(app_input_focus==1) keyboard_get_text_to(app_input,sizeof(app_input));
        else keyboard_get_text_to(app_log,sizeof(app_log));
        if(keyboard_enter_pressed()) { if(app_input_focus==1) app_submit(); else app_set_keyboard(0); }
        else if(!keyboard_visible()) app_input_focus=0;
    }
}
static void app_touch(float px,float py,int action,int id) {
    if(action==3) { app_pointer=-1; app_pressed=app_scrolling=app_ripple_button=0; app_ripple_release=-1; return; }
    float s=app_scale(),x=(px-app_left())/s,y=py/s;
    if(action==0 && app_pointer==-1) { app_pointer=id; app_down_x=x; app_down_y=y; app_down_scroll=app_scroll; app_scrolling=0; app_pressed=app_hit(x,y); app_ripple_button=app_pressed; app_ripple_time=0; app_ripple_release=-1; app_ripple_x=x; app_ripple_y=y+(app_is_content(app_pressed)?app_scroll:0); }
    else if(id==app_pointer && action==2) {
        if(!app_dialog && app_down_y>=64 && app_down_y<app_height()-80 && fabsf(y-app_down_y)>6) { app_scrolling=1; app_pressed=0; app_ripple_button=0; app_scroll=(float)clamp(app_down_scroll+app_down_y-y,0,app_max_scroll()); }
    } else if(id==app_pointer && action==1) { int hit=app_hit(x,y), prev=app_pressed; app_pointer=-1; app_pressed=0;
        if(app_ripple_button) app_ripple_release=0;
        if(!app_scrolling && prev && hit==prev) app_activate(prev);
        app_scrolling=0;
    }
}
static int app_back(void) { if(app_dialog) { app_dialog=0; return 1; } if(app_input_focus) { app_set_keyboard(0); return 1; } if(app_scroll>0) { app_scroll=0; return 1; } return 0; }
static uint32_t app_opacity(uint32_t c) {
    unsigned alpha=(unsigned)(((c>>24)&255)*app_layer_opacity);
    return (alpha<<24)|(c&0xffffffu);
}
static void app_rect(float x,float y,float w,float h,float r,uint32_t c) { float s=app_scale(); c=app_opacity(c); if(c>>24) roundrect(app_left()+x*s,y*s,w*s,h*s,r*s,c); }
static void app_text(const char *str,float x,float y,float size,uint32_t c) { float s=app_scale(); c=app_opacity(c); if(c>>24) text_scaled_color(str,app_left()+x*s,(y+3)*s,c,size*s); }
static void app_center(const char *str,float x,float y,float size,uint32_t c) { app_text(str,x-text_ink_width(str)*size*0.5f,y,size,c); }
static void app_circle(float x,float y,float r,uint32_t c) { float s=app_scale(); c=app_opacity(c); if(c>>24) circle(app_left()+x*s,y*s,r*s,c); }
static void app_line(float x,float y,float x2,float y2,float w,uint32_t c) { float s=app_scale(); c=app_opacity(c); if(c>>24) line(app_left()+x*s,y*s,app_left()+x2*s,y2*s,w*s,c); }
static void app_clip(float x,float y,float w,float h) { float s=app_scale(); ds_gfx_scissor(app_left()+x*s,y*s,w*s,h*s); }
/* Rasterize one circular wave inside a rounded button in physical pixels. */
static void app_draw_ripple(AppBox b,float corner,float cx,float cy,float radius,uint32_t color,int content) {
    float s=app_scale(), left=app_left()+b.x*s, top=b.y*s;
    float width=b.w*s, height=b.h*s, cr=fminf(corner*s,fminf(width,height)*0.5f);
    float xc=app_left()+cx*s, yc=cy*s, rr=radius*s;
    float y0=fmaxf(0,top), y1=fminf((float)screen_h,top+height);
    if(content) { y0=fmaxf(y0,64*s); y1=fminf(y1,(app_height()-80)*s); }
    if(rr<=0 || y1<=y0) return;
    float step=fmaxf(1.0f,ceilf((y1-y0)/2048.0f));
    float start=fmaxf(floorf(y0),floorf(yc-rr));
    float end=fminf(ceilf(y1),ceilf(yc+rr));
    color=app_opacity(color);
    if(!(color>>24)) return;
    for(float y=start;y<end;y+=step) {
        float row_top=fmaxf(y,y0), row_bottom=fminf(y+step,y1);
        if(row_bottom<=row_top) continue;
        float sample=(row_top+row_bottom)*0.5f, dy=sample-yc;
        if(fabsf(dy)>=rr) continue;
        float wave=sqrtf(fmaxf(0,rr*rr-dy*dy));
        float inset=0;
        if(cr>0 && (sample<top+cr || sample>top+height-cr)) {
            float edge=sample<top+cr ? top+cr-sample : sample-(top+height-cr);
            inset=cr-sqrtf(fmaxf(0,cr*cr-edge*edge));
        }
        float x0=fmaxf(left+inset,xc-wave), x1=fminf(left+width-inset,xc+wave);
        if(x1>x0) rect(x0,row_top,x1-x0,row_bottom-row_top,color);
    }
}
static void app_button(int id,const char *label,uint32_t bg,uint32_t fg,float radius) {
    AppBox b=app_box(id); if(app_is_content(id)) b.y-=app_scroll;
    AppBox draw=b;
    if(id>=APP_NAV0 && id<=APP_NAV2) { draw.x+=8; draw.y+=16; draw.w-=16; draw.h=40; radius=20; }
    if(app_pressed==id && (id==APP_FILLED || id==APP_TONAL || id==APP_OUTLINED || id==APP_FAB)) {
        draw.x+=b.w*0.015f; draw.y+=b.h*0.015f; draw.w*=0.97f; draw.h*=0.97f;
    }
    if((bg>>24)!=0) app_rect(draw.x,draw.y,draw.w,draw.h,radius,bg);
    if(app_ripple_button==id) {
        float p=fminf(1,app_ripple_time/0.25f);
        float cx=app_ripple_x, cy=app_ripple_y-(app_is_content(id)?app_scroll:0);
        float dx=fmaxf(fabsf(cx-b.x),fabsf(cx-b.x-b.w));
        float dy=fmaxf(fabsf(cy-b.y),fabsf(cy-b.y-b.h));
        float radius_wave=sqrtf(dx*dx+dy*dy)*p;
        float fade=app_ripple_release<0 ? 1 : fminf(1,fmaxf(0,(0.40f-app_ripple_release)/0.28f));
        unsigned alpha=(unsigned)(72*fade);
        unsigned luminance=(((fg>>16)&255)*3+((fg>>8)&255)*6+(fg&255))/10;
        if(alpha && radius_wave>0)
            app_draw_ripple(draw,radius,cx,cy,radius_wave,(alpha<<24)|(luminance>=128?0xffffffu:0),app_is_content(id));
    }
    if(label) {
        float size=0.48f;
        float y=b.y+(b.h-text_ink_height(label)*size)*0.5f-text_ink_top(label)*size-3;
        app_center(label,b.x+b.w/2,y,size,fg);
    }
}
static void app_switch(int id,const char *label,int checked) {
    AppBox b=app_box(id); b.y-=app_scroll;
    float t=app_ease(app_switch_pos[id-APP_DARK]);
    uint32_t track=app_mix(app_outline(),app_primary(),t);
    uint32_t fill=app_mix(app_high(),app_primary(),t);
    uint32_t thumb=app_mix(app_outline(),app_onprimary(),t);
    (void)checked;
    app_button(id,NULL,0,app_fg(),12);
    app_clip(0,64,360,app_height()-144);
    app_text(label,b.x+16,b.y+17,0.50f,app_fg());
    app_rect(274,b.y+12,52,32,16,track);
    app_rect(276,b.y+14,48,28,14,fill);
    app_circle(290+20*t,b.y+28,8+4*t,thumb);
}
static void app_draw_access(void) {
    float h=app_height(), sc=app_scroll;
    rect(0,0,(float)screen_w,(float)screen_h,app_surface());
    rect(0,0,(float)screen_w,64*app_scale(),app_container());
    app_text("Доступ приложений",16,20,0.58f,app_fg());
    app_button(APP_THEME,"Тема",0,app_muted(),24);
    app_clip(0,64,360,h-144);
    app_text("Управление доступом",24,82-sc,0.62f,app_fg());
    app_text("Настройки открываются в Android.",24,112-sc,0.42f,app_muted());
    app_button(APP_ACCESS_APPS,"Выбрать приложение",app_primary(),app_onprimary(),24);
    app_text("Выберите приложение в списке, затем",24,207-sc,0.40f,app_muted());
    app_text("откройте его разрешения.",24,225-sc,0.40f,app_muted());
    app_button(APP_ACCESS_SPECIAL,"Специальный доступ",app_tonal(),app_ontonal(),24);
    app_text("Дополнительные доступы настраиваются",24,318-sc,0.40f,app_muted());
    app_text("отдельно для каждого приложения.",24,336-sc,0.40f,app_muted());
    app_button(APP_ACCESS_ADMIN,"Администраторы устройства",app_tonal(),app_ontonal(),24);
    app_text("Android сам подтверждает доступ.",24,431-sc,0.40f,app_muted());
    app_text("Выдать все права автоматически нельзя.",24,449-sc,0.40f,app_muted());
    ds_gfx_scissor(0,0,0,0);
    rect(0,(h-80)*app_scale(),(float)screen_w,80*app_scale(),app_container());
    const char *nav[]={"Главная","Права","Профиль"};
    for(int i=0;i<3;i++) {
        float x=60+i*120;
        if(i==app_nav) app_rect(x-52,h-64,104,40,20,app_tonal());
        app_button(APP_NAV0+i,NULL,0,app_fg(),20);
        app_center(nav[i],x,h-54,0.43f,i==app_nav?app_ontonal():app_muted());
    }
    if(app_snack_anim>0) {
        float sy=(1-app_ease(app_snack_anim))*70;
        app_rect(16,h-144+sy,328,50,4,app_gray(48));
        app_text(app_snack,28,h-130+sy,0.42f,app_gray(245));
    }
}
static void app_draw(void) {
    if(app_nav==1) { app_draw_access(); return; }
    float h=app_height(), sc=app_scroll;
    rect(0,0,(float)screen_w,(float)screen_h,app_surface());
    app_clip(0,64,360,h-144);
    app_rect(16,72-sc,328,78,16,app_hero());
    app_text("Материальный дизайн",36,87-sc,0.75f,app_onhero());
    app_text("Material You · Adaptive · Modern",36,117-sc,0.43f,app_onhero());
    if(app_banner) {
        app_rect(16,162-sc,328,56,12,app_hero());
        app_text("Демонстрация интерфейса",32,170-sc,0.43f,app_onhero());
        app_text("Android Material Design 3",32,188-sc,0.43f,app_onhero());
        app_button(APP_BANNER,"OK",0,app_onhero(),20); app_clip(0,64,360,h-144);
    }
    app_rect(16,232-sc,328,56,4,app_outline()); app_rect(17,233-sc,326,54,3,app_surface());
    app_clip(20,235-sc,320,50);
    app_text(app_input[0]?app_input:"Введите сообщение",29,250-sc,0.49f,app_input[0]?app_fg():app_muted());
    app_clip(0,64,360,h-144);
    app_text("Категория",16,305-sc,0.43f,app_primary());
    for(int i=0;i<4;i++) { int id=APP_CHIP0+i; AppBox b=app_box(id); b.y-=sc; app_rect(b.x,b.y,b.w,b.h,8,app_outline()); app_rect(b.x+1,b.y+1,b.w-2,b.h-2,7,i==app_category?app_tonal():app_surface()); app_button(id,app_categories[i],0,i==app_category?app_ontonal():app_muted(),8); app_clip(0,64,360,h-144); }
    app_text("Кнопки",16,390-sc,0.43f,app_primary());
    app_button(APP_FILLED,"Filled",app_primary(),app_onprimary(),20); app_clip(0,64,360,h-144);
    app_button(APP_TONAL,"Tonal",app_tonal(),app_ontonal(),20); app_clip(0,64,360,h-144);
    { AppBox b=app_box(APP_OUTLINED); app_rect(b.x,b.y-sc,b.w,b.h,20,app_outline()); app_rect(b.x+1,b.y-sc+1,b.w-2,b.h-2,19,app_surface()); }
    app_button(APP_OUTLINED,"Outlined",0,app_primary(),20); app_clip(0,64,360,h-144);
    app_rect(16,476-sc,328,168,12,app_card());
    app_switch(APP_DARK,"Тёмная тема",app_dark); app_switch(APP_NOTIF,"Уведомления",app_notif); app_switch(APP_AUTOSAVE,"Автосохранение",app_autosave);
    app_line(32,532-sc,328,532-sc,1,app_outline()); app_line(32,588-sc,328,588-sc,1,app_outline());
    app_rect(16,660-sc,328,70,12,app_card());
    app_text("Загрузка",32,672-sc,0.43f,app_muted()); { char buf[12]; snprintf(buf,sizeof(buf),"%d%%",app_progress); app_text(buf,290,672-sc,0.45f,app_fg()); }
    app_rect(32,703-sc,296,4,2,app_high()); app_rect(32,703-sc,296*app_progress_pos/100.0f,4,2,app_primary());
    app_text("Недавние",16,751-sc,0.43f,app_primary());
    app_rect(16,782-sc,328,218+app_count*60,12,app_card());
    const char *names[]={"Анна Смирнова","Максим Петров","Команда разработки"};
    const char *subs[]={"Привет! Как дела?","Созвон в 15:00","Новый релиз готов"};
    for(int i=0;i<3;i++) { float y=794+i*67-sc; app_text(names[i],32,y,0.50f,app_fg()); app_text(subs[i],32,y+25,0.43f,app_muted()); }
    const char *added[]={"Ольга","Иван","Сергей","Мария","Дмитрий","Наталья","Алексей","Елена"};
    for(int i=0;i<app_count;i++) {
        float y=991+i*60-sc; app_text(added[i],32,y,0.50f,app_fg());
        app_text("Добавлено только что",32,y+25,0.43f,app_muted());
    }
    app_text("Журнал",16,1034+app_count*60-sc,0.43f,app_primary());
    app_rect(16,1060+app_count*60-sc,328,110,4,app_outline()); app_rect(17,1061+app_count*60-sc,326,108,3,app_surface());
    app_text("Лог событий",28,1070+app_count*60-sc,0.43f,app_muted());
    { const char *p=app_log; int rows=0; char linebuf[96]; while(*p && rows<3) { size_t n=strcspn(p,"\n"); if(n>=sizeof(linebuf)) n=sizeof(linebuf)-1; memcpy(linebuf,p,n); linebuf[n]=0; app_text(linebuf,28,1092+app_count*60+rows*22-sc,0.40f,app_fg()); p=strchr(p,'\n'); if(!p) break; ++p; ++rows; } }
    ds_gfx_scissor(0,0,0,0);
    /* App bars span the viewport; the content remains centered. */
    rect(0,0,(float)screen_w,64*app_scale(),app_scroll>4?app_card():app_container());
    app_button(APP_MENU,"Меню",0,app_muted(),24);
    app_text("My App",88,18,0.70f,app_fg());
    app_button(APP_THEME,"Тема",0,app_muted(),24);
    app_button(APP_MORE,"Ещё",0,app_muted(),24);
    app_button(APP_FAB,"Права",app_hero(),app_onhero(),16);
    rect(0,(h-80)*app_scale(),(float)screen_w,80*app_scale(),app_container());
    const char *nav[]={"Главная","Права","Профиль"};
    for(int i=0;i<3;i++) {
        float x=60+i*120;
        if(i==app_nav) app_rect(x-52,h-64,104,40,20,app_tonal());
        app_button(APP_NAV0+i,NULL,0,app_fg(),16);
        app_center(nav[i],x,h-54,0.43f,i==app_nav?app_ontonal():app_muted());
    }
    if(app_snack_anim>0) {
        float sy=(1-app_ease(app_snack_anim))*70;
        app_rect(16,h-224+sy,328,50,4,app_gray(48));
        app_text(app_snack,28,h-210+sy,0.42f,app_gray(245));
        if(app_undo && app_snack_time>0) app_button(APP_SNACK_ACTION,app_undo==UNDO_DISMISS?"OK":app_undo==UNDO_TEXT?"Вернуть":app_undo==UNDO_BANNER?"Показать":"Отмена",0,0xffd0bcffu,4);
    }
    if(app_dialog_anim>0) {
        unsigned alpha=(unsigned)(82*app_ease(app_dialog_anim));
        if(alpha) rect(0,0,(float)screen_w,(float)screen_h,alpha<<24);
        float k=0.9f+0.1f*app_ease(app_dialog_anim);
        app_layer_opacity=app_ease(app_dialog_anim);
        app_rect(180-156*k,h/2-110*k,312*k,220*k,28*k,app_card());
        app_center(app_dialog_kind?"Подтверждение":"Меню",180,h/2-87,0.68f,app_fg());
        app_center(app_dialog_kind?"Выполнить действие?":"Здесь могло бы быть меню.",180,h/2-34,0.46f,app_muted());
        app_button(APP_DIALOG_CANCEL,"Отмена",0,app_primary(),20);
        app_button(APP_DIALOG_OK,app_dialog_kind?"Продолжить":"Закрыть",app_primary(),app_onprimary(),20);
        app_layer_opacity=1;
    }
}
