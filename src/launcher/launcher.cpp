#include "launcher.h"
#include "settings.h"
#include "../garra/game.h"
#include "../garra/ui.h"
#include "../platform.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

namespace vc {

namespace {

// Ajustes del port (los mismos del XA y del Vascolet) con la estética del menú de Garra Fútbol:
// fondo azul, barras de selección y letras del juego. Todo se dibuja en unidades de 400x300.
using garra::g_touch;
const SDL_Color WHITE = { 255, 255, 255, 255 }, YELLOW = { 255, 220, 60, 255 };

enum Page { HOME, OPTIONS, GRAPHICS, CONTROLS, SOUND, MAPPING, PAD };

struct Row {
    std::string label;
    std::function<std::string()> value;   // texto a la derecha (nullptr = abre un submenú)
    std::function<void(int)> change;      // d = +1 / -1 (tocar o aceptar = +1)
};

std::string T(const char* utf8) { return garra::decodeText(utf8); }
const char* onOff(int v) { return v ? "Si" : "No"; }

// ---- Página "Mando": acciones del juego y dibujo de un mando Xbox Series X|S ----
const int PAD_ACTIONS = 8;
const int PAD_ACTION_IDS[PAD_ACTIONS] = { plat::BIND_LEFT, plat::BIND_RIGHT, plat::BIND_UP, plat::BIND_DOWN, plat::BIND_JUMP, plat::BIND_SHOOT, plat::BIND_BACK, plat::BIND_PAUSE };
const char* const PAD_ACTION_NAMES[PAD_ACTIONS] = { "Izquierda", "Derecha", "Arriba", "Abajo", "Tirar / barrida (S)", "Pase / cambio (X)", "Volver", "Pausa" };
std::string padLabel(int b) {
    switch (b) {
        case -1: return "-";
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return "Cruz izq.";
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return "Cruz der.";
        case SDL_CONTROLLER_BUTTON_DPAD_UP: return "Cruz arriba";
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return "Cruz abajo";
        case SDL_CONTROLLER_BUTTON_BACK: return "View";
        case SDL_CONTROLLER_BUTTON_START: return "Menu (Start)";
        case SDL_CONTROLLER_BUTTON_GUIDE: return "Xbox";
        default: return plat::padName(b);
    }
}

void circle(float cx, float cy, float r, SDL_Color c) { plat::fillRoundRect({ cx - r, cy - r, r * 2, r * 2 }, r, c); }

// Mando Xbox Series X|S dibujado con figuras (en coordenadas lógicas). El botón de la acción elegida va en amarillo.
void drawPadDiagram(float cx, float cy, float k, int hot) {
    const SDL_Color body = { 236, 236, 240, 255 }, edge = { 40, 40, 46, 255 }, dark = { 58, 58, 66, 255 }, hl = { 255, 222, 60, 255 };
    auto hotc = [&](int b, SDL_Color c) { return b == hot ? hl : c; };
    plat::fillRoundRect({ cx - 112 * k, cy - 70 * k, 64 * k, 22 * k }, 10 * k, hotc(SDL_CONTROLLER_BUTTON_LEFTSHOULDER, dark));
    plat::fillRoundRect({ cx + 48 * k, cy - 70 * k, 64 * k, 22 * k }, 10 * k, hotc(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, dark));
    circle(cx - 78 * k, cy + 30 * k, 50 * k, edge); circle(cx + 78 * k, cy + 30 * k, 50 * k, edge);
    plat::fillRoundRect({ cx - 124 * k, cy - 56 * k, 248 * k, 98 * k }, 44 * k, edge);
    circle(cx - 78 * k, cy + 30 * k, 46 * k, body); circle(cx + 78 * k, cy + 30 * k, 46 * k, body);
    plat::fillRoundRect({ cx - 120 * k, cy - 52 * k, 240 * k, 90 * k }, 42 * k, body);
    circle(cx - 70 * k, cy - 14 * k, 17 * k, edge); circle(cx - 70 * k, cy - 14 * k, 12 * k, hotc(SDL_CONTROLLER_BUTTON_LEFTSTICK, dark));
    circle(cx + 32 * k, cy + 22 * k, 17 * k, edge); circle(cx + 32 * k, cy + 22 * k, 12 * k, hotc(SDL_CONTROLLER_BUTTON_RIGHTSTICK, dark));
    const float dx = cx - 32 * k, dy = cy + 22 * k, a = 9 * k, l = 26 * k;
    plat::fillRoundRect({ dx - a, dy - l, a * 2, l * 2 }, 3 * k, edge);
    plat::fillRoundRect({ dx - l, dy - a, l * 2, a * 2 }, 3 * k, edge);
    plat::fillRoundRect({ dx - a + 2 * k, dy - l + 2 * k, a * 2 - 4 * k, l - 4 * k }, 2 * k, hotc(SDL_CONTROLLER_BUTTON_DPAD_UP, dark));
    plat::fillRoundRect({ dx - a + 2 * k, dy + 2 * k, a * 2 - 4 * k, l - 4 * k }, 2 * k, hotc(SDL_CONTROLLER_BUTTON_DPAD_DOWN, dark));
    plat::fillRoundRect({ dx - l + 2 * k, dy - a + 2 * k, l - 4 * k, a * 2 - 4 * k }, 2 * k, hotc(SDL_CONTROLLER_BUTTON_DPAD_LEFT, dark));
    plat::fillRoundRect({ dx + 2 * k, dy - a + 2 * k, l - 4 * k, a * 2 - 4 * k }, 2 * k, hotc(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, dark));
    circle(cx, cy - 34 * k, 10 * k, hotc(SDL_CONTROLLER_BUTTON_GUIDE, SDL_Color{ 90, 90, 98, 255 }));
    circle(cx - 18 * k, cy - 10 * k, 6 * k, hotc(SDL_CONTROLLER_BUTTON_BACK, dark));
    circle(cx + 18 * k, cy - 10 * k, 6 * k, hotc(SDL_CONTROLLER_BUTTON_START, dark));
    struct Face { int b; float x, y; SDL_Color c; const char* t; };
    const Face faces[4] = { { SDL_CONTROLLER_BUTTON_A, 70, 4, { 60, 170, 60, 255 }, "A" }, { SDL_CONTROLLER_BUTTON_B, 92, -18, { 210, 50, 50, 255 }, "B" },
                            { SDL_CONTROLLER_BUTTON_X, 48, -18, { 50, 110, 220, 255 }, "X" }, { SDL_CONTROLLER_BUTTON_Y, 70, -40, { 230, 180, 30, 255 }, "Y" } };
    for (const Face& f : faces) {
        if (f.b == hot) circle(cx + f.x * k, cy + f.y * k, 15 * k, hl);
        circle(cx + f.x * k, cy + f.y * k, 11 * k, f.c);
        garra::fontSmall().drawCentered(f.t, cx + f.x * k, cy + f.y * k - 4 * k * 1.1f, 1.1f * k, WHITE);
    }
}

class Launcher {
public:
    void runOptions();
private:
    Page page = HOME;
    int capturing = -1;
    int sel = 0;
    Page back = HOME;
    std::vector<Row> rows;
    bool hasNext = false; Page nextPage = HOME; int nextSel = 0;
    float t = 0;

    void go(Page p, int s = 0) { hasNext = true; nextPage = p; nextSel = s; }
    void switchPage();
    void buildRows();
    bool update(float dt);
    void draw();
    void updateList(); void drawList();
    void updateMapping(); void drawMapping();
    static const char* pageTitle(Page p);
    void backdrop();
};

const char* Launcher::pageTitle(Page p) {
    switch (p) {
        case OPTIONS: return "Pantalla y controles";
        case GRAPHICS: return "Pantalla";
        case CONTROLS: return "Controles";
        case PAD: return "Mando";
        case SOUND: return "Sonido";
        default: return "";
    }
}

void Launcher::switchPage() {
    hasNext = false;
    const Page p = nextPage; const int s = nextSel;
    if (page == MAPPING && p != MAPPING) {
        plat::touchLayoutGet(settings().touchPos);
        plat::touchMapEdit(false);
        settings().save();
    }
    page = p; sel = s;
    if (p == MAPPING) plat::touchMapEdit(true);
    buildRows();
}

void Launcher::buildRows() {
    rows.clear();
    auto toggle = [](int Settings::* f) { return [f](int) { settings().*f ^= 1; }; };
    auto cycle = [](int Settings::* f, int n) { return [f, n](int d) { settings().*f = (settings().*f + n + d) % n; }; };
    switch (page) {
        case OPTIONS:
            back = HOME;
            rows = { { "Pantalla", nullptr, [this](int) { go(GRAPHICS); } },
                     { "Controles", nullptr, [this](int) { go(CONTROLS); } },
                     { "Sonido", nullptr, [this](int) { go(SOUND); } } };
            break;
        case GRAPHICS: {
            back = OPTIONS;
#ifndef __ANDROID__
            rows.push_back({ "Pantalla completa", [] { return std::string(onOff(settings().fullscreen)); }, toggle(&Settings::fullscreen) });
#endif
            static const char* SHARP[3] = { "No", "Media", "Alta" };
            rows.push_back({ "Suavizado", [] { return std::string(onOff(settings().smooth)); }, toggle(&Settings::smooth) });
            rows.push_back({ "Nitidez", [] { return std::string(SHARP[settings().sharpness % 3]); }, cycle(&Settings::sharpness, 3) });
            rows.push_back({ "Efecto TV", [] { return std::string(onOff(settings().tvEffect)); }, toggle(&Settings::tvEffect) });
            break;
        }
        case CONTROLS:
            back = OPTIONS;
            rows.push_back({ "Estilo", [] { return std::string(TOUCH_STYLES[settings().touchStyle % 2]); }, cycle(&Settings::touchStyle, 2) });
            rows.push_back({ "Joystick", [] { return std::string(settings().stickType ? "Moderno" : "Clásico"); }, toggle(&Settings::stickType) });
            rows.push_back({ "Tamaño", [] { return std::to_string(STICK_SIZES[settings().stickSize & 3]) + "%"; }, cycle(&Settings::stickSize, 4) });
            if (settings().touchStyle == 0)   // XO usa los colores de la ayuda del juego
                rows.push_back({ "Color", [] { return std::string(STICK_THEMES[settings().stickTheme % 5]); }, [this](int d) { settings().stickTheme = (settings().stickTheme + 5 + d) % 5; } });
            rows.push_back({ "Opacidad", [] { return settings().touchAlpha ? std::to_string(settings().touchAlpha) + "%" : std::string("No"); },
                             [](int d) { int& a = settings().touchAlpha; a = ((a / 25) + 5 + d) % 5 * 25; } });
            rows.push_back({ "Mapeo de botones", nullptr, [this](int) { go(MAPPING); } });
            rows.push_back({ "Mando", nullptr, [this](int) { go(PAD); } });
            break;
        case PAD: {
            back = CONTROLS;
            for (int i = 0; i < PAD_ACTIONS; i++) {
                const int a = PAD_ACTION_IDS[i];
                rows.push_back({ PAD_ACTION_NAMES[i], [this, a] { return capturing == a ? std::string("...") : padLabel(plat::binding(a).pad); },
                                 [this, a](int d) {
                                     if (d < 0) { plat::clearPadBinding(a); plat::saveBindings(); }
                                     else { capturing = a; plat::beginCapture(); }
                                 } });
            }
            rows.push_back({ "Restablecer", [] { return std::string(""); }, [](int) { plat::resetBindings(); plat::saveBindings(); } });
            break;
        }
        case SOUND: {
            back = OPTIONS;
            auto vol = [](int Settings::* f) { return [f](int d) { int& v = settings().*f; v = (v + 110 + d * 10) % 110; }; };
            rows.push_back({ "Música", [] { return std::to_string(settings().music) + "%"; }, vol(&Settings::music) });
            rows.push_back({ "Efectos", [] { return std::to_string(settings().sfx) + "%"; }, vol(&Settings::sfx) });
            break;
        }
        default: break;
    }
}

// ---------------- Listas ----------------
float rowH(int n) { return std::min(26.0f, 210.0f / std::max(1, n + 1)); }
const float LIST_W = 300;
float g_listShift = 0;    // la página del mando corre la lista a la izquierda
float listX() { return 200 - LIST_W * 0.5f - g_listShift; }
float listY0(int n) { return std::max(56.0f, (300 - (n + 1) * rowH(n)) * 0.5f + 16); }

void Launcher::updateList() {
    if (capturing >= 0) {
        plat::Binding b{ -1, -1 };
        const int r = plat::captureResult(&b);
        if (r == 1 && b.pad >= 0) { plat::setBinding(capturing, plat::Binding{ -1, b.pad }); plat::saveBindings(); capturing = -1; garra::click(); }
        else if (r == 1) plat::beginCapture();
        else if (r < 0) capturing = -1;
        return;
    }
    const int n = (int)rows.size();             // la fila n es "Volver"
    const float RH = rowH(n);
    if (plat::pressed(plat::BTN_DOWN)) { sel = (sel + 1) % (n + 1); garra::moveSound(); }
    if (plat::pressed(plat::BTN_UP)) { sel = (sel + n) % (n + 1); garra::moveSound(); }
    bool act = garra::accept();
    int d = 0;
    if (plat::pressed(plat::BTN_RIGHT)) d = 1;
    if (plat::pressed(plat::BTN_LEFT)) d = -1;
    const float x = listX(), y0 = listY0(n);
    for (int i = 0; i <= n; i++) {
        const float y = y0 + i * RH + (i == n ? 6 : 0);
        if (g_touch.hoverIn(x, y, LIST_W, RH) || g_touch.pressIn(x, y, LIST_W, RH)) sel = i;
        if (g_touch.tapIn(x, y, LIST_W, RH)) { sel = i; act = true; }
    }
    if (sel == n) {
        if (act) { garra::click(); go(back, 0); }
    } else if (act || (d && rows[sel].value)) {
        garra::click();
        rows[sel].change(act ? 1 : d);
        if (!hasNext) { settings().apply(); settings().save(); if (page == CONTROLS) { const int keep = sel; buildRows(); sel = std::min(keep, (int)rows.size()); } }
    }
    if (!hasNext && garra::goBack()) { garra::click(); go(back, 0); }
}

void Launcher::backdrop() {
    if (plat::drawBackdrop()) {
        garra::beginView();
        garra::fillRect(-garra::g_view.ox, 0, garra::g_view.w, 300, { 0, 0, 40, 170 });
    } else garra::drawBackPattern(t);
}

void Launcher::drawList() {
    backdrop();
    using namespace garra;
    g_listShift = page == PAD && g_view.w > 470 ? std::min(90.0f, g_view.w * 0.15f) : 0;
    const int n = (int)rows.size();
    const float RH = rowH(n);
    const float x = listX(), y0 = listY0(n);
    if (page == PAD) {
        const int a = sel < PAD_ACTIONS ? PAD_ACTION_IDS[sel] : -1;
        const float right = x + LIST_W + 10, avail = 400 + g_view.ox - right;
        const float k = std::min(0.9f, (avail - 10) / 250.0f);
        if (k > 0.3f) {
            const float cxu = right + avail * 0.5f;
            drawPadDiagram((cxu + g_view.ox) * g_view.k, 150 * g_view.k, k * g_view.k, a >= 0 ? plat::binding(a).pad : -2);
            textC(fontSmall(), plat::padConnected() ? "Mando conectado" : T("Conectá un mando"), cxu, 150 + 85 * k, 1, plat::padConnected() ? YELLOW : WHITE);
        }
    }
    textC(fontBig(), T(pageTitle(page)), 200 - g_listShift, y0 - 40, std::min(1.0f, 380.0f / std::max(1.0f, textW(fontBig(), T(pageTitle(page))))), YELLOW);
    plat::Image* bar = image("assets/images/hud/menu/selector.png");
    for (int i = 0; i <= n; i++) {
        const bool hot = sel == i, last = i == n;
        const float y = y0 + i * RH + (last ? 6 : 0);
        const float w = last ? 130 : LIST_W, bx = last ? 200 - g_listShift - 65 : x;
        if (bar) blitScaled(bar, SDL_Rect{ 0, hot ? 0 : 24, 256, 24 }, bx, y, w, RH - 2, hot ? 255 : 190);
        const float sc = std::min(0.8f, (RH - 8) / 16.0f);
        const float ty = y + (RH - 2 - 16 * sc) * 0.5f;
        if (last) { textC(fontMedium(), "Volver", 200 - g_listShift, ty, sc, hot ? WHITE : SDL_Color{ 190, 205, 235, 255 }); continue; }
        text(fontMedium(), T(rows[i].label.c_str()), x + 8, ty, sc, hot ? WHITE : SDL_Color{ 190, 205, 235, 255 });
        if (rows[i].value) {
            const std::string v = T(rows[i].value().c_str());
            text(fontMedium(), v, x + LIST_W - 8 - textW(fontMedium(), v, sc), ty, sc, YELLOW);
        } else {
            const float ax = x + LIST_W - 14, ay = y + (RH - 2) * 0.5f, k = g_view.k, ox = g_view.ox;
            plat::fillTriangle({ (ax - 4 + ox) * k, (ay - 5) * k }, { (ax + 4 + ox) * k, ay * k }, { (ax - 4 + ox) * k, (ay + 5) * k }, YELLOW);
        }
    }
    if (page == PAD) {
        if (capturing >= 0) {
            fillRect(-g_view.ox, 0, g_view.w, 300, { 0, 0, 0, 160 });
            textC(fontMedium(), T("Apretá el botón del mando"), 200, 130, 1, YELLOW);
            textC(fontSmall(), "(Escape para cancelar)", 200, 156);
        } else textC(fontSmall(), "A: cambiar   Izquierda: borrar", 200, 288);
    }
}

// ---------------- Mapeo de botones táctiles ----------------
void Launcher::updateMapping() {
    if (g_touch.tapIn(200 - 140, 140, 130, 24)) { garra::click(); plat::touchLayoutReset(); }
    else if (g_touch.tapIn(210, 140, 130, 24) || garra::goBack() || garra::accept()) {
        garra::click();
        go(CONTROLS, 5);   // al salir se guarda la posición de los botones
    }
}

void Launcher::drawMapping() {
    backdrop();
    using namespace garra;
    textC(fontMedium(), T("Arrastrá cada botón a donde quieras"), 200, 100, 1, YELLOW);
    plat::Image* bar = image("assets/images/hud/menu/selector.png");
    if (bar) { blitScaled(bar, SDL_Rect{ 0, 24, 256, 24 }, 60, 140, 130, 24); blitScaled(bar, SDL_Rect{ 0, 0, 256, 24 }, 210, 140, 130, 24); }
    textC(fontMedium(), "Restablecer", 125, 144);
    textC(fontMedium(), "Listo", 275, 144);
}

bool Launcher::update(float dt) {
    t += dt;
    if (page == MAPPING) updateMapping();
    else updateList();
    if (hasNext) switchPage();
    return page != HOME;
}

void Launcher::draw() {
    if (page == MAPPING) drawMapping();
    else drawList();
}

void Launcher::runOptions() {
    plat::setTouchOverlay(false);
    go(OPTIONS); switchPage();
    garra::loop([&](float dt) { return update(dt); }, [&] { draw(); });
    if (page == MAPPING) { go(HOME); switchPage(); }
}

}  // namespace

void runOptionsMenu() {
    Launcher l;
    l.runOptions();
}

void runLauncher() {
    settings().load();
    settings().apply();
    plat::setCursorMenus(true);
    plat::setTouchOverlay(false);   // en los menús se toca la pantalla (y los botones Aceptar / Atrás)
    garra::run();
    plat::stopMusic();
}

}
