/* Fixed-view 2D horror scene. */
enum { HIDE_STORY, HIDE_WAITING, HIDE_ARREST, HIDE_END };
static int hide_state, hide_light, hide_notice;
static float hide_time, hide_notice_time;

static float hide_scale(void) { return fminf(screen_w / 800.0f, screen_h / 450.0f); }
static float hide_left(void) { return (screen_w - 800.0f * hide_scale()) * 0.5f; }
static float hide_top(void) { return (screen_h - 450.0f * hide_scale()) * 0.5f; }
static void hrect(float x, float y, float w, float h, uint32_t c) {
    float s = hide_scale(); rect(hide_left()+x*s, hide_top()+y*s, w*s, h*s, c);
}
static void hcircle(float x, float y, float r, uint32_t c) {
    float s = hide_scale(); circle(hide_left()+x*s, hide_top()+y*s, r*s, c);
}
static void hline(float x, float y, float x2, float y2, float width, uint32_t c) {
    float s = hide_scale(); line(hide_left()+x*s, hide_top()+y*s, hide_left()+x2*s, hide_top()+y2*s, width*s, c);
}
static void htext(const char *str, float x, float y, float size, uint32_t c) {
    float s = hide_scale(); text_scaled(str, hide_left()+x*s, hide_top()+y*s, c, size*s);
}
static void hcenter(const char *str, float x, float y, float size, uint32_t c) {
    htext(str, x - text_ink_width(str)*size*0.5f, y, size, c);
}
static void hide_reset(void) {
    hide_state = HIDE_STORY; hide_light = hide_notice = 0;
    hide_time = hide_notice_time = 0;
}
static void hide_update(void) {
    float step = (float)clamp(dt, 0, 0.05);
    hide_time += step;
    if (hide_notice_time > 0) hide_notice_time = fmaxf(0, hide_notice_time-step);
    if (hide_state == HIDE_ARREST && hide_time >= 2.5f) {
        hide_state = HIDE_END; hide_time = 0;
    }
}
static void hide_action(int action) {
    if (hide_state == HIDE_STORY && action == 0) {
        hide_state = HIDE_WAITING; hide_time = 0;
    } else if (hide_state == HIDE_WAITING && action == 1) {
        hide_light = !hide_light; hide_notice_time = 0;
    } else if (hide_state == HIDE_WAITING && action == 2) {
        if (hide_light) { hide_state = HIDE_ARREST; hide_time = 0; hide_notice_time = 0; }
        else { hide_notice = 1; hide_notice_time = 3.0f; }
    } else if (hide_state == HIDE_END && action == 0) hide_reset();
}
static int hin(float x, float y, float bx, float by, float w, float h) {
    return x >= bx && x <= bx+w && y >= by && y <= by+h;
}
static void hide_touch(float px, float py, int action, int id) {
    (void)id;
    if (action != 0 || hide_scale() <= 0) return;
    float x = (px-hide_left())/hide_scale(), y = (py-hide_top())/hide_scale();
    if ((hide_state == HIDE_STORY || hide_state == HIDE_END) && hin(x,y,270,375,260,55)) hide_action(0);
    else if (hide_state == HIDE_WAITING && hin(x,y,68,378,292,52)) hide_action(1);
    else if (hide_state == HIDE_WAITING && hin(x,y,440,378,292,52)) hide_action(2);
}
static void hide_button(float x, float y, float w, const char *label, int selected) {
    hrect(x,y,w,52, selected ? 0xff8a8972u : 0xff45494au);
    hrect(x+2,y+2,w-4,48,selected ? 0xff353c35u : 0xff1a2022u);
    hrect(x+8,y+7,3,38,selected ? 0xffc6b783u : 0xff656e6cu);
    hcenter(label,x+w/2,y+13,0.62f,0xffe6e7e0u);
}
static void hide_person(float x, int investigator, int lit, int caught) {
    uint32_t coat = investigator ? (lit ? 0xff46545bu : 0xff1d282eu) : (lit ? 0xff343334u : 0xff161b1cu);
    uint32_t skin = lit ? 0xffa8957du : 0xff504d46u;
    hrect(x-21,235,16,65,0xff151a1bu); hrect(x+5,235,16,65,0xff151a1bu);
    hrect(x-29,159,58,80,coat); hrect(x-33,168,10,57,coat); hrect(x+23,168,10,57,coat);
    hcircle(x,142,21,skin);
    if (investigator) {
        hrect(x-23,122,46,9,0xff222e33u); hrect(x-17,112,34,12,0xff28383eu);
        hrect(x+7,178,8,10,lit ? 0xffb4a56au : 0xff4d4b35u);
        if (caught) { hline(x+23,181,x+65,176,9,coat); hcircle(x+66,176,5,skin); }
    } else {
        hrect(x-20,126,40,12,0xff1b1d1cu);
        hrect(x-11,142,7,3,lit ? 0xffbe554au : 0xff6b302du);
        hrect(x+5,142,7,3,lit ? 0xffbe554au : 0xff6b302du);
        if (caught) {
            hline(x-23,176,x-52,150,9,coat); hline(x+23,176,x+52,150,9,coat);
            hrect(x-56,145,8,8,0xffb7bdb5u); hrect(x+48,145,8,8,0xffb7bdb5u);
        }
    }
}
static void hide_room(void) {
    int lit = hide_light || hide_state == HIDE_ARREST || hide_state == HIDE_END;
    uint32_t wall = lit ? 0xff66665eu : 0xff222a2au;
    uint32_t panel = lit ? 0xff50534eu : 0xff1b2425u;
    hrect(0,0,800,450,0xff0d1112u);
    hrect(26,22,748,288,wall);
    hrect(26,258,748,52,lit ? 0xff3c3832u : 0xff151b1bu);
    hrect(26,247,748,9,lit ? 0xff343b39u : 0xff101919u);
    hrect(48,57,190,190,panel); hrect(58,66,170,172,lit ? 0xff323b3bu : 0xff111a1bu);
    hrect(67,76,152,152,lit ? 0xff252e30u : 0xff0b1415u);
    hline(143,76,143,228,5,lit ? 0xff525953u : 0xff202a29u);
    hline(67,152,219,152,5,lit ? 0xff525953u : 0xff202a29u);
    hrect(560,71,140,176,panel); hrect(571,83,118,164,lit ? 0xff303331u : 0xff101818u);
    hrect(578,90,104,145,lit ? 0xff44443du : 0xff1b2422u);
    hcircle(670,171,3,lit ? 0xffa39571u : 0xff4c4a39u);
    hline(400,22,400,48,3,0xff121a19u); hrect(374,47,52,9,lit ? 0xffbcb393u : 0xff404740u);
    hrect(382,56,36,5,lit ? 0xffd3c7a3u : 0xff252e2au);
    float officer_x = hide_state >= HIDE_ARREST ? 270.0f + 120.0f * fminf(hide_time/2.0f,1.0f) : 270.0f;
    if (hide_state == HIDE_END) officer_x = 390.0f;
    hide_person(officer_x,1,lit,hide_state >= HIDE_ARREST);
    hide_person(475,0,lit,hide_state >= HIDE_ARREST);
    /* The player looks through the wardrobe doors. */
    hrect(0,0,38,340,0xff101413u); hrect(762,0,38,340,0xff101413u);
    hrect(38,0,14,340,0xff29251fu); hrect(748,0,14,340,0xff29251fu);
    hrect(0,0,800,17,0xff111411u); hrect(0,310,800,13,0xff111411u);
    hrect(388,0,8,323,0xff171914u);
    hrect(32,324,736,2,0xff62645cu);
    htext("ШКАФ  /  01",50,30,0.42f,0xffe4e6ddu);
    htext(lit ? "СВЕТ ВКЛ" : "СВЕТ ВЫКЛ",632,30,0.42f,0xffe4e6ddu);
}
static void hide_draw(void) {
    rect(0,0,(float)screen_w,(float)screen_h,0xff090d0eu);
    hide_room();
    if (hide_state == HIDE_STORY) {
        hrect(100,65,600,265,0xf2151919u);
        hrect(100,65,4,265,0xffb2a57bu);
        htext("ENJOER",130,90,1.00f,0xffeeeee8u);
        htext("УКРЫТИЕ",130,133,0.54f,0xffeeeee8u);
        htext("НА ВАС НАПАЛ МАНЬЯК.",130,190,0.53f,0xffeeeeeeu);
        htext("ВЫ УБЕЖАЛИ И СПРЯТАЛИСЬ В ШКАФУ.",130,218,0.53f,0xffeeeeeeu);
        htext("РЯДОМ СТОИТ СЛЕДОВАТЕЛЬ. ПОЗОВИТЕ ЕГО.",130,246,0.53f,0xffeeeeeeu);
        hide_button(270,375,260,"СПРЯТАТЬСЯ",0);
    } else if (hide_state == HIDE_WAITING) {
        if (hide_notice_time > 0 && hide_notice) hcenter("СЛИШКОМ ТЕМНО. ВКЛЮЧИТЕ СВЕТ.",400,342,0.50f,0xffeeeeeeu);
        else hcenter("ВЫ В ШКАФУ. СЛЕДОВАТЕЛЬ РЯДОМ.",400,342,0.46f,0xffeeeeeeu);
        hide_button(68,378,292,hide_light ? "СВЕТ: ВКЛ" : "СВЕТ: ВЫКЛ",hide_light);
        hide_button(440,378,292,"КРИЧАТЬ О ПОМОЩИ",0);
    } else if (hide_state == HIDE_ARREST) {
        hcenter("ПОМОГИТЕ! ОН ЗДЕСЬ!",400,347,0.65f,0xffeeeeeeu);
    } else {
        hrect(140,100,520,165,0xf2171d1cu);
        hcenter("СЛЕДОВАТЕЛЬ АРЕСТОВАЛ МАНЬЯКА",400,129,0.62f,0xffeeeeeeu);
        hcenter("ТЕПЕРЬ ВЫ В БЕЗОПАСНОСТИ.",400,181,0.55f,0xffeeeeeeu);
        hide_button(270,375,260,"ИГРАТЬ СНОВА",0);
    }
}
