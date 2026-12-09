/* Material-style interface drawn with Vulkan 2D primitives. */
enum { APP_NONE, APP_MENU, APP_THEME, APP_MORE, APP_BANNER, APP_INPUT,
       APP_CHIP0, APP_CHIP1, APP_CHIP2, APP_CHIP3, APP_FILLED, APP_TONAL, APP_OUTLINED,
       APP_DARK, APP_NOTIF, APP_AUTOSAVE, APP_LOG, APP_FAB, APP_NAV0, APP_NAV1, APP_NAV2,
       APP_SNACK_ACTION, APP_DIALOG_CANCEL, APP_DIALOG_OK, APP_SCRIM };
enum { UNDO_NONE, UNDO_CHIP, UNDO_BANNER, UNDO_TEXT, UNDO_FAB, UNDO_FILLED, UNDO_DISMISS };
typedef struct { float x,y,w,h; } AppBox;
static int app_page, app_dark, app_notif, app_autosave, app_category, app_previous_category;
static int app_pointer, app_pressed, app_scrolling, app_dialog, app_dialog_kind;
static int app_ripple_button, app_nav, app_banner, app_count, app_undo, app_input_focus;
static float app_down_x, app_down_y, app_down_scroll, app_scroll, app_ripple_x, app_ripple_y, app_ripple_time;
static float app_snack_time, app_progress_time;
static int app_progress;
static char app_input[384], app_old_input[384], app_snack[384], app_log[2048];
static const char *app_categories[] = {"Java", "Kotlin", "Compose", "Flutter"};

static float app_scale(void) { return fmaxf(0.1f, fminf(screen_w/360.0f, screen_h/480.0f)); }
static float app_left(void) { return (screen_w-360.0f*app_scale())*0.5f; }
static float app_height(void) { return screen_h/app_scale(); }
static float app_max_scroll(void) { return fmaxf(0, (1370.0f+app_count*60)-(app_height()-80)); }
static uint32_t app_gray(unsigned v) { return 0xff000000u | v | (v<<8) | (v<<16); }
static uint32_t app_surface(void) { return app_gray(app_dark ? 20 : 250); }
static uint32_t app_container(void) { return app_gray(app_dark ? 34 : 242); }
static uint32_t app_card(void) { return app_gray(app_dark ? 43 : 233); }
static uint32_t app_high(void) { return app_gray(app_dark ? 54 : 227); }
static uint32_t app_fg(void) { return app_gray(app_dark ? 230 : 29); }
static uint32_t app_muted(void) { return app_gray(app_dark ? 199 : 73); }
static uint32_t app_outline(void) { return app_gray(app_dark ? 148 : 121); }
static uint32_t app_primary(void) { return app_dark ? 0xffd0bcffu : 0xff6750a4u; }
static uint32_t app_onprimary(void) { return app_dark ? 0xff381e72u : 0xffffffffu; }
static uint32_t app_tonal(void) { return app_dark ? 0xff4a4458u : 0xffe8def8u; }
static uint32_t app_ontonal(void) { return app_dark ? 0xffe8def8u : 0xff1d192bu; }
static uint32_t app_hero(void) { return app_dark ? 0xff4f378bu : 0xffeaddffu; }
static uint32_t app_onhero(void) { return app_dark ? 0xffeaddffu : 0xff21005du; }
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
    app_progress=40; app_progress_time=0; app_input_focus=0; app_input[0]=app_old_input[0]=app_log[0]=0;
    app_log_add("Приложение запущено (Material You)");
}
static AppBox app_box(int id) {
    float h=app_height();
    switch(id) {
    case APP_MENU:return (AppBox){8,8,48,48}; case APP_THEME:return (AppBox){256,8,48,48}; case APP_MORE:return (AppBox){304,8,48,48};
    case APP_BANNER:return (AppBox){284,150,60,56}; case APP_INPUT:return (AppBox){16,232,328,56};
    case APP_CHIP0:return (AppBox){16,334,64,32}; case APP_CHIP1:return (AppBox){88,334,70,32};
    case APP_CHIP2:return (AppBox){166,334,82,32}; case APP_CHIP3:return (AppBox){256,334,88,32};
    case APP_FILLED:return (AppBox){16,420,98,40}; case APP_TONAL:return (AppBox){122,420,96,40}; case APP_OUTLINED:return (AppBox){226,420,118,40};
    case APP_DARK:return (AppBox){16,476,328,56}; case APP_NOTIF:return (AppBox){16,532,328,56}; case APP_AUTOSAVE:return (AppBox){16,588,328,56};
    case APP_LOG:return (AppBox){16,1060+app_count*60,328,110};
    case APP_FAB:return (AppBox){288,h-152,56,56};
    case APP_NAV0:return (AppBox){0,h-80,120,80}; case APP_NAV1:return (AppBox){120,h-80,120,80}; case APP_NAV2:return (AppBox){240,h-80,120,80};
    case APP_SNACK_ACTION:return (AppBox){265,h-224,70,50};
    case APP_DIALOG_CANCEL:return (AppBox){156,h/2+65,85,42}; case APP_DIALOG_OK:return (AppBox){240,h/2+65,96,42};
    default:return (AppBox){0,0,0,0};
    }
}
static int app_inside(AppBox b,float x,float y) { return x>=b.x && x<b.x+b.w && y>=b.y && y<b.y+b.h; }
static int app_is_content(int id) { return id >= APP_BANNER && id <= APP_LOG; }
static int app_hit(float x,float y) {
    if (app_dialog) {
        if(app_inside(app_box(APP_DIALOG_CANCEL),x,y)) return APP_DIALOG_CANCEL;
        if(app_inside(app_box(APP_DIALOG_OK),x,y)) return APP_DIALOG_OK;
        return APP_SCRIM;
    }
    if (app_snack_time>0 && app_undo && app_inside(app_box(APP_SNACK_ACTION),x,y)) return APP_SNACK_ACTION;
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
    if (id==APP_THEME || id==APP_DARK) { app_dark=!app_dark; app_log_add(app_dark?"Тема: тёмная":"Тема: светлая"); }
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
    else if(id==APP_FAB) { if(app_count<8) app_count++; app_log_add("Добавлен контакт"); app_show_snack("Контакт добавлен",UNDO_FAB); }
    else if(id>=APP_NAV0 && id<=APP_NAV2) { app_nav=id-APP_NAV0; app_log_add("Навигация изменена"); }
    else if(id==APP_SNACK_ACTION) { int undo=app_undo; app_undo=UNDO_NONE; if(undo==UNDO_DISMISS) { app_snack_time=0; return; } if(undo==UNDO_CHIP) app_category=app_previous_category; else if(undo==UNDO_BANNER) app_banner=1; else if(undo==UNDO_TEXT) snprintf(app_input,sizeof(app_input),"%s",app_old_input); else if(undo==UNDO_FAB && app_count>0) app_count--; app_log_add("Действие отменено"); app_show_snack("Действие отменено",UNDO_NONE); }
    else if(id==APP_DIALOG_CANCEL || id==APP_DIALOG_OK || id==APP_SCRIM) { app_dialog=0; app_show_snack(id==APP_DIALOG_OK?"Действие выполнено":"Отменено пользователем",UNDO_NONE); }
}
static void app_update(void) {
    float step=(float)clamp(dt,0,0.05);
    if(app_ripple_button && (app_ripple_time+=step)>0.55f) app_ripple_button=0;
    if(app_snack_time>0) app_snack_time=fmaxf(0,app_snack_time-step);
    app_progress_time+=step; if(app_progress_time>=1.5f) { app_progress_time-=1.5f; app_progress=(app_progress+1)%101; }
    if(app_input_focus) {
        if(app_input_focus==1) keyboard_get_text_to(app_input,sizeof(app_input));
        else keyboard_get_text_to(app_log,sizeof(app_log));
        if(keyboard_enter_pressed()) { if(app_input_focus==1) app_submit(); else app_set_keyboard(0); }
        else if(!keyboard_visible()) app_input_focus=0;
    }
}
static void app_touch(float px,float py,int action,int id) {
    if(action==3) { app_pointer=-1; app_pressed=app_scrolling=0; return; }
    float s=app_scale(),x=(px-app_left())/s,y=py/s;
    if(action==0 && app_pointer==-1) { app_pointer=id; app_down_x=x; app_down_y=y; app_down_scroll=app_scroll; app_scrolling=0; app_pressed=app_hit(x,y); app_ripple_button=app_pressed; app_ripple_time=0; app_ripple_x=x; app_ripple_y=y+(app_is_content(app_pressed)?app_scroll:0); }
    else if(id==app_pointer && action==2) {
        if(!app_dialog && app_down_y>=64 && app_down_y<app_height()-80 && fabsf(y-app_down_y)>6) { app_scrolling=1; app_pressed=0; app_ripple_button=0; app_scroll=(float)clamp(app_down_scroll+app_down_y-y,0,app_max_scroll()); }
    } else if(id==app_pointer && action==1) { int hit=app_hit(x,y), prev=app_pressed; app_pointer=-1; app_pressed=0; if(!app_scrolling && prev && hit==prev) app_activate(prev); app_scrolling=0; }
}
static int app_back(void) { if(app_dialog) { app_dialog=0; return 1; } if(app_input_focus) { app_set_keyboard(0); return 1; } if(app_scroll>0) { app_scroll=0; return 1; } return 0; }
static void app_rect(float x,float y,float w,float h,float r,uint32_t c) { float s=app_scale(); roundrect(app_left()+x*s,y*s,w*s,h*s,r*s,c); }
static void app_text(const char *str,float x,float y,float size,uint32_t c) { float s=app_scale(); text_scaled_color(str,app_left()+x*s,y*s,c,size*s); }
static void app_center(const char *str,float x,float y,float size,uint32_t c) { app_text(str,x-text_ink_width(str)*size*0.5f,y,size,c); }
static void app_circle(float x,float y,float r,uint32_t c) { float s=app_scale(); circle(app_left()+x*s,y*s,r*s,c); }
static void app_line(float x,float y,float x2,float y2,float w,uint32_t c) { float s=app_scale(); line(app_left()+x*s,y*s,app_left()+x2*s,y2*s,w*s,c); }
static void app_clip(float x,float y,float w,float h) { float s=app_scale(); ds_gfx_scissor(app_left()+x*s,y*s,w*s,h*s); }
static void app_button(int id,const char *label,uint32_t bg,uint32_t fg,float radius) {
    AppBox b=app_box(id); if(app_is_content(id)) b.y-=app_scroll;
    if((bg>>24)!=0) app_rect(b.x,b.y,b.w,b.h,radius,bg);
    if(app_pressed==id) app_rect(b.x,b.y,b.w,b.h,radius,app_dark?0x22ffffffu:0x22000000u);
    if(app_ripple_button==id && app_ripple_time<0.55f) {
        float p=app_ripple_time/0.55f, r=fmaxf(b.w,b.h)*1.3f*(1-(1-p)*(1-p));
        unsigned a=(unsigned)(50*(1-p));
        if(a>0) { app_clip(b.x,b.y,b.w,b.h); app_circle(app_ripple_x,app_ripple_y-(app_is_content(id)?app_scroll:0),r,(a<<24)|(app_dark?0xffffffu:0)); ds_gfx_scissor(0,0,0,0); if(app_is_content(id)) app_clip(0,64,360,app_height()-144); }
    }
    if(label) app_center(label,b.x+b.w/2,b.y+(b.h-16)/2,0.48f,fg);
}
static void app_switch(int id,const char *label,int checked) {
    AppBox b=app_box(id); b.y-=app_scroll;
    app_text(label,b.x+16,b.y+17,0.50f,app_fg());
    app_rect(274,b.y+12,52,32,16,checked?app_primary():app_outline());
    if(!checked) app_rect(276,b.y+14,48,28,14,app_high());
    app_circle(checked?310:290,b.y+28,checked?12:8,checked?app_onprimary():app_outline());
}
static void app_draw(void) {
    float h=app_height(), sc=app_scroll;
    rect(0,0,(float)screen_w,(float)screen_h,app_surface());
    app_clip(0,64,360,h-144);
    app_rect(16,72-sc,328,78,16,app_hero());
    app_text("Материальный дизайн",36,87-sc,0.75f,app_onhero());
    app_text("Material You · Adaptive · Modern",36,117-sc,0.43f,app_onhero());
    if(app_banner) {
        app_rect(16,162-sc,328,56,12,app_hero());
        app_circle(38,190-sc,10,app_onhero());
        app_center("i",38,181-sc,0.48f,app_hero());
        app_text("Демонстрация интерфейса",56,170-sc,0.43f,app_onhero());
        app_text("Android Material Design 3",56,188-sc,0.43f,app_onhero());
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
    app_rect(32,703-sc,296,4,2,app_high()); app_rect(32,703-sc,296*app_progress/100.0f,4,2,app_primary());
    app_text("Недавние",16,751-sc,0.43f,app_primary());
    app_rect(16,782-sc,328,218+app_count*60,12,app_card());
    const char *names[]={"Анна Смирнова","Максим Петров","Команда разработки"};
    const char *subs[]={"Привет! Как дела?","Созвон в 15:00","Новый релиз готов"};
    const char *initial[]={"А","М","К"};
    for(int i=0;i<3;i++) { float y=794+i*67-sc; app_circle(52,y+20,20,i==0?0xff7d5260u:(i==1?app_primary():app_muted())); app_center(initial[i],52,y+10,0.50f,0xffffffffu); app_text(names[i],84,y,0.50f,app_fg()); app_text(subs[i],84,y+25,0.43f,app_muted()); }
    const char *added[]={"Ольга","Иван","Сергей","Мария","Дмитрий","Наталья","Алексей","Елена"};
    for(int i=0;i<app_count;i++) {
        float y=991+i*60-sc; app_circle(52,y+20,20,app_primary());
        app_center("+",52,y+10,0.5f,app_onprimary()); app_text(added[i],84,y,0.50f,app_fg());
        app_text("Добавлено только что",84,y+25,0.43f,app_muted());
    }
    app_text("Журнал",16,1034+app_count*60-sc,0.43f,app_primary());
    app_rect(16,1060+app_count*60-sc,328,110,4,app_outline()); app_rect(17,1061+app_count*60-sc,326,108,3,app_surface());
    app_text("Лог событий",28,1070+app_count*60-sc,0.43f,app_muted());
    { const char *p=app_log; int rows=0; char linebuf[96]; while(*p && rows<3) { size_t n=strcspn(p,"\n"); if(n>=sizeof(linebuf)) n=sizeof(linebuf)-1; memcpy(linebuf,p,n); linebuf[n]=0; app_text(linebuf,28,1092+app_count*60+rows*22-sc,0.40f,app_fg()); p=strchr(p,'\n'); if(!p) break; ++p; ++rows; } }
    ds_gfx_scissor(0,0,0,0);
    app_rect(0,0,360,64,0,app_scroll>4?app_card():app_container());
    app_button(APP_MENU,NULL,0,app_fg(),24); app_line(22,24,42,24,2,app_muted()); app_line(22,32,42,32,2,app_muted()); app_line(22,40,42,40,2,app_muted());
    app_text("My App",64,18,0.70f,app_fg());
    app_button(APP_THEME,NULL,0,app_muted(),24);
    if(app_dark) {
        app_circle(280,32,6,app_muted());
        for(int i=0;i<8;i++) { float a=(float)i*0.78539816f; app_line(280+9*cosf(a),32+9*sinf(a),280+13*cosf(a),32+13*sinf(a),2,app_muted()); }
    } else { app_circle(280,32,10,app_muted()); app_circle(284,28,9,app_scroll>4?app_card():app_container()); }
    app_button(APP_MORE,NULL,0,app_muted(),24); for(int i=0;i<3;i++) app_circle(328,24+i*8,2,app_muted());
    app_button(APP_FAB,"+",app_hero(),app_onhero(),16);
    app_rect(0,h-80,360,80,0,app_container());
    const char *nav[]={"Главная","Поиск","Профиль"};
    for(int i=0;i<3;i++) {
        float x=60+i*120, y=h-56; uint32_t c=i==app_nav?app_ontonal():app_muted();
        if(i==app_nav) app_rect(x-32,h-72,64,32,16,app_tonal());
        app_button(APP_NAV0+i,NULL,0,app_fg(),16);
        if(i==0) { app_line(x-10,y-1,x,y-10,2,c); app_line(x,y-10,x+10,y-1,2,c); app_rect(x-7,y-1,14,9,1,c); }
        else if(i==1) { app_circle(x-2,y-2,8,c); app_circle(x-2,y-2,5,i==app_nav?app_tonal():app_container()); app_line(x+4,y+4,x+10,y+10,2,c); }
        else { app_circle(x,y-5,6,c); app_rect(x-9,y+3,18,7,4,c); }
        app_center(nav[i],x,h-39,0.38f,app_fg());
    }
    if(app_snack_time>0) { app_rect(16,h-224,328,50,4,app_gray(48)); app_text(app_snack,28,h-210,0.42f,app_gray(245)); if(app_undo) app_button(APP_SNACK_ACTION,app_undo==UNDO_DISMISS?"OK":app_undo==UNDO_TEXT?"Вернуть":app_undo==UNDO_BANNER?"Показать":"Отмена",0,0xffd0bcffu,4); }
    if(app_dialog) {
        rect(0,0,(float)screen_w,(float)screen_h,0x52000000u);
        app_rect(24,h/2-110,312,220,28,app_card());
        app_center(app_dialog_kind?"Подтверждение":"Меню",180,h/2-87,0.68f,app_fg());
        app_center(app_dialog_kind?"Выполнить действие?":"Здесь могло бы быть меню.",180,h/2-34,0.46f,app_muted());
        app_button(APP_DIALOG_CANCEL,"Отмена",0,app_primary(),20);
        app_button(APP_DIALOG_OK,app_dialog_kind?"Продолжить":"Закрыть",app_primary(),app_onprimary(),20);
    }
}
