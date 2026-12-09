/* C application UI drawn by the 2D Vulkan renderer. */
enum { APP_HOME, APP_SETTINGS, APP_ABOUT };
enum { APP_NONE, APP_OPEN_SETTINGS, APP_OPEN_ABOUT, APP_BACK, APP_TOGGLE_ANIMATION };
static int app_page, app_animations, app_pointer, app_pressed, app_pending;
static int app_ripple_button;
static float app_ripple_x, app_ripple_y, app_ripple_time, app_delay;

typedef struct { float x, y, w, h; } AppBox;
static uint32_t app_gray(unsigned v) { return 0xff000000u | v | (v << 8) | (v << 16); }
static float app_scale(void) { return fminf(screen_w / 600.0f, screen_h / 480.0f); }
static float app_left(void) { return (screen_w - 600 * app_scale()) * 0.5f; }
static float app_top(void) { return (screen_h - 480 * app_scale()) * 0.5f; }
static AppBox app_box(int button) {
    switch (button) {
    case APP_OPEN_SETTINGS: return (AppBox){40, 250, 520, 64};
    case APP_OPEN_ABOUT: return (AppBox){40, 326, 520, 64};
    case APP_BACK: return (AppBox){32, 30, 56, 56};
    case APP_TOGGLE_ANIMATION: return (AppBox){40, 230, 520, 72};
    default: return (AppBox){0, 0, 0, 0};
    }
}
static int app_inside(AppBox b, float x, float y) {
    return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h;
}
static void app_reset(void) {
    app_page = APP_HOME; app_animations = 1; app_pointer = -1;
    app_pressed = app_pending = app_ripple_button = APP_NONE;
    app_ripple_time = app_delay = 0;
}
static void app_activate(int id) {
    if (id == APP_OPEN_SETTINGS) app_page = APP_SETTINGS;
    else if (id == APP_OPEN_ABOUT) app_page = APP_ABOUT;
    else if (id == APP_BACK) app_page = APP_HOME;
    else if (id == APP_TOGGLE_ANIMATION) app_animations = !app_animations;
}
static void app_update(void) {
    float step = (float)clamp(dt, 0, 0.05);
    if (app_ripple_button) {
        app_ripple_time += step;
        if (app_ripple_time > 0.55f && app_pointer == -1) app_ripple_button = APP_NONE;
    }
    if (app_pending) {
        app_delay -= step;
        if (app_delay <= 0) {
            int id = app_pending; app_pending = APP_NONE; app_ripple_button = APP_NONE;
            app_activate(id);
        }
    }
}
static int app_hit(float x, float y) {
    if (app_page != APP_HOME && app_inside(app_box(APP_BACK), x, y)) return APP_BACK;
    if (app_page == APP_HOME) {
        if (app_inside(app_box(APP_OPEN_SETTINGS), x, y)) return APP_OPEN_SETTINGS;
        if (app_inside(app_box(APP_OPEN_ABOUT), x, y)) return APP_OPEN_ABOUT;
    } else if (app_page == APP_SETTINGS && app_inside(app_box(APP_TOGGLE_ANIMATION), x, y))
        return APP_TOGGLE_ANIMATION;
    return APP_NONE;
}
static void app_touch(float px, float py, int action, int id) {
    if (action == 3) { app_pointer = -1; app_pressed = APP_NONE; app_ripple_button = APP_NONE; return; }
    float scale = app_scale();
    if (scale <= 0) return;
    float x = (px-app_left())/scale, y = (py-app_top())/scale;
    if (action == 0 && app_pointer == -1 && !app_pending) {
        int button = app_hit(x,y);
        if (!button) return;
        app_pointer = id; app_pressed = button;
        app_ripple_button = app_animations ? button : APP_NONE;
        app_ripple_x = x; app_ripple_y = y; app_ripple_time = 0;
    } else if (id == app_pointer && action == 1) {
        int button = app_pressed;
        app_pointer = -1; app_pressed = APP_NONE;
        if (button && app_hit(x,y) == button) {
            if (app_animations) { app_pending = button; app_delay = 0.18f; }
            else app_activate(button);
        } else app_ripple_button = APP_NONE;
    }
}
static int app_back(void) {
    if (app_page == APP_HOME) return 0;
    app_pending = app_pressed = app_ripple_button = APP_NONE;
    app_pointer = -1; app_page = APP_HOME; return 1;
}
static void app_text(const char *text, float x, float y, float size, unsigned tone) {
    float s = app_scale(); text_scaled(text, app_left()+x*s, app_top()+y*s, app_gray(tone), size*s);
}
static void app_rect(float x, float y, float w, float h, float r, unsigned tone) {
    float s = app_scale(); roundrect(app_left()+x*s, app_top()+y*s, w*s, h*s, r*s, app_gray(tone));
}
static void app_button(int id, const char *title, const char *description) {
    AppBox b = app_box(id); float s = app_scale(), l = app_left(), t = app_top();
    app_rect(b.x, b.y, b.w, b.h, 10, app_pressed == id ? 79 : 53);
    if (app_ripple_button == id) {
        float p = fminf(app_ripple_time / 0.45f, 1.0f);
        float radius = 12.0f + 540.0f * (1.0f - (1.0f-p)*(1.0f-p));
        unsigned alpha = (unsigned)(70.0f * (1.0f - p));
        ds_gfx_scissor(l+b.x*s,t+b.y*s,b.w*s,b.h*s);
        circle(l+app_ripple_x*s,t+app_ripple_y*s,radius*s,(alpha<<24)|0x00ffffffu);
        ds_gfx_scissor(0,0,0,0);
    }
    if (id == APP_BACK) { app_text("<", b.x+18,b.y+12,0.8f,245); return; }
    app_text(title,b.x+20,b.y+10,0.66f,245);
    if (description) app_text(description,b.x+20,b.y+37,0.45f,210);
    if (id == APP_TOGGLE_ANIMATION) {
        app_rect(b.x+b.w-80,b.y+21,52,30,15,app_animations ? 210 : 105);
        circle(l+(b.x+b.w-(app_animations ? 43 : 65))*s,t+(b.y+36)*s,10*s,app_gray(app_animations ? 40 : 230));
    } else app_text(">",b.x+b.w-36,b.y+18,0.66f,230);
}
static void app_draw(void) {
    rect(0,0,(float)screen_w,(float)screen_h,app_gray(18));
    app_rect(0,0,600,480,0,24);
    if (app_page == APP_HOME) {
        app_text("ENJOER",40,40,0.90f,248);
        app_text("ПРИЛОЖЕНИЕ",40,83,0.46f,200);
        app_rect(40,135,520,86,12,39);
        app_text("ДОБРО ПОЖАЛОВАТЬ",60,152,0.68f,246);
        app_text("ПРОСТОЙ ИНТЕРФЕЙС НА VULKAN",60,183,0.45f,204);
        app_button(APP_OPEN_SETTINGS,"НАСТРОЙКИ","АНИМАЦИЯ НАЖАТИЙ");
        app_button(APP_OPEN_ABOUT,"О ПРИЛОЖЕНИИ","ВЕРСИЯ И ИНФОРМАЦИЯ");
    } else {
        app_button(APP_BACK,"",NULL);
        app_text(app_page == APP_SETTINGS ? "НАСТРОЙКИ" : "О ПРИЛОЖЕНИИ",104,45,0.78f,248);
        if (app_page == APP_SETTINGS) {
            app_text("ВНЕШНИЙ ВИД",40,151,0.50f,200);
            app_text("ОТКЛИК ИНТЕРФЕЙСА",40,184,0.68f,248);
            app_button(APP_TOGGLE_ANIMATION,"АНИМАЦИЯ НАЖАТИЙ",app_animations ? "ВКЛЮЧЕНА" : "ВЫКЛЮЧЕНА");
            app_text("МОНОХРОМНЫЕ ЭЛЕМЕНТЫ: R = G = B",40,335,0.48f,200);
        } else {
            app_text("ENJOER  0.1",40,150,0.80f,248);
            app_text("ИНТЕРФЕЙС НА C И VULKAN",40,198,0.54f,220);
            app_text("РАБОТАЕТ БЕЗ ИНТЕРНЕТА",40,231,0.54f,220);
            app_text("НАЖМИТЕ НАЗАД, ЧТОБЫ ВЕРНУТЬСЯ",40,302,0.47f,200);
        }
    }
}
