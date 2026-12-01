#include "ui.h"
#include "../launcher/settings.h"
#include <cmath>

namespace garra {

View g_view;
Touch g_touch;
bool g_menuButtons = true;

static bool menuButtonsShown() { return g_menuButtons && plat::touchControlsAvailable(); }
static SDL_FRect backRect() { return { -g_view.ox + 6, 300 - 34, 62, 28 }; }
static SDL_FRect acceptRect() { return { 400 + g_view.ox - 68, 300 - 34, 62, 28 }; }
static bool inRect(const SDL_FRect& r, float x, float y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }

bool accept() { return plat::pressed(plat::BTN_ACCEPT) || g_touch.acceptTap; }
bool goBack() { return plat::pressed(plat::BTN_BACK) || g_touch.backTap; }

// Tecla verde redondeada como las de la ayuda del juego, con texto blanco.
static void greenKey(const SDL_FRect& r, const std::string& label, bool down) {
    const float k = g_view.k;
    SDL_FRect f = R(r.x, r.y + (down ? 2 : 0), r.w, r.h - 2);
    plat::fillRoundRect({ f.x, f.y + 3 * k, f.w, f.h }, 8 * k, { 4, 24, 4, 220 });          // sombra / lateral
    plat::fillRoundRect(f, 8 * k, { 8, 40, 8, 255 });                                         // contorno
    plat::fillRoundRect({ f.x + 1.5f * k, f.y + 1.5f * k, f.w - 3 * k, f.h - 3 * k }, 7 * k, down ? SDL_Color{ 20, 120, 20, 255 } : SDL_Color{ 30, 160, 30, 255 });
    plat::fillRoundRect({ f.x + 3 * k, f.y + 2.5f * k, f.w - 6 * k, (f.h - 6 * k) * 0.45f }, 5 * k, { 120, 235, 110, down ? (Uint8)90 : (Uint8)150 });   // brillo
    fontSmall().drawCentered(label, f.x + f.w * 0.5f, f.y + (f.h - 8 * k) * 0.5f, k, { 255, 255, 255, 255 });
}

void drawMenuButtons() {
    if (!menuButtonsShown()) return;
    const SDL_FRect b = backRect(), a = acceptRect();
    greenKey(b, decodeText("Atrás"), g_touch.down && inRect(b, g_touch.sx, g_touch.sy));
    greenKey(a, "Aceptar", g_touch.down && inRect(a, g_touch.sx, g_touch.sy));
}

void beginView() {
    plat::setView43(false, plat::SCREEN_W);
    g_view.k = plat::SCREEN_H / 300.0f;
    g_view.w = plat::SCREEN_W / g_view.k;
    g_view.ox = (g_view.w - 400) * 0.5f;
}

SDL_FRect R(float x, float y, float w, float h) {
    const float k = g_view.k;
    return SDL_FRect{ (x + g_view.ox) * k, y * k, w * k, h * k };
}

void blit(plat::Image* img, SDL_Rect src, float x, float y, bool flip, uint8_t alpha, float scale) {
    if (!img) return;
    plat::drawImage(img, src, R(x, y, src.w * scale, src.h * scale), flip, alpha);
}

void blitScaled(plat::Image* img, SDL_Rect src, float x, float y, float w, float h, uint8_t alpha) {
    if (!img) return;
    plat::drawImage(img, src, R(x, y, w, h), false, alpha);
}

void fillRect(float x, float y, float w, float h, SDL_Color c) {
    SDL_Renderer* r = plat::renderer();
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    const SDL_FRect f = R(x, y, w, h);
    SDL_RenderFillRectF(r, &f);
}

void text(BitmapFont& f, const std::string& s, float x, float y, float scale, SDL_Color c) {
    const float k = g_view.k;
    f.draw(s, (x + g_view.ox) * k, y * k, scale * k, c);
}
void textC(BitmapFont& f, const std::string& s, float cx, float y, float scale, SDL_Color c) {
    const float k = g_view.k;
    f.drawCentered(s, (cx + g_view.ox) * k, y * k, scale * k, c);
}
float textW(BitmapFont& f, const std::string& s, float scale) { return f.width(s, scale); }

void drawBackPattern(float t, bool red) {
    plat::Image* p = image(red ? "assets/images/hud/backPattern2.png" : "assets/images/hud/backPattern.png");
    if (!p) { plat::fillScreen(red ? SDL_Color{ 110, 10, 8, 255 } : SDL_Color{ 0, 40, 110, 255 }); return; }
    plat::fillScreen(red ? SDL_Color{ 113, 10, 8, 255 } : SDL_Color{ 0, 51, 128, 255 });
    // La baldosa del dibujo ocupa 150x162 dentro de la imagen de 256x256.
    const float TW = 150, TH = 162;
    const float ox = std::fmod(t * 12.0f, TW), oy = std::fmod(t * 6.0f, TH);
    const float x0 = -g_view.ox - TW + ox - std::fmod(-g_view.ox, TW), y0 = -TH + oy;
    for (float y = y0; y < 300; y += TH)
        for (float x = x0; x < g_view.w - g_view.ox; x += TW) blitScaled(p, SDL_Rect{ 0, 0, 150, 162 }, x, y, TW + 0.6f, TH + 0.6f);
}

void drawTitleLogo(float cx, float y, float w) {
    // Logo "Garra Fútbol" de mainScreen.png (la parte de arriba de la pantalla de título).
    if (plat::Image* m = image("assets/images/misc/mainScreen.png")) {
        const SDL_Rect src = { 0, 14, 400, 166 };
        const float h = w * src.h / src.w;
        blitScaled(m, src, cx - w * 0.5f, y, w, h);
    }
}

void Touch::poll() {
    tapped = false;
    float px, py;
    down = plat::pointerDown(&px, &py);
    if (down) {
        px = px / g_view.k - g_view.ox; py = py / g_view.k;
        if (!wasDown) { sx = px; sy = py; maxMove = 0; }
        x = px; y = py;
        maxMove = std::max(maxMove, std::hypot(px - sx, py - sy));
    } else if (wasDown && maxMove < 18) { tapped = true; tx = sx; ty = sy; }
    wasDown = down;
    acceptTap = backTap = false;
    if (tapped && menuButtonsShown()) {
        if (inRect(backRect(), tx, ty)) { backTap = true; tapped = false; }
        else if (inRect(acceptRect(), tx, ty)) { acceptTap = true; tapped = false; }
    }
}

bool Touch::hoverIn(float rx, float ry, float rw, float rh) const {
    float hx, hy;
    if (!plat::pointerHover(&hx, &hy)) return false;
    hx = hx / g_view.k - g_view.ox; hy = hy / g_view.k;
    static float lx = -1, ly = -1;
    const bool moved = hx != lx || hy != ly;
    lx = hx; ly = hy;
    return moved && hx >= rx && hx < rx + rw && hy >= ry && hy < ry + rh;
}

void click() { playSfx("menuSelect"); }
void moveSound() { playSfx("menuMove"); }

void drawInfoPanel(const std::string& info) {
    plat::Image* p = image("assets/images/hud/infoPanel.png");
    const float x = 200 - 150, y = 300 - 42;
    if (p) blit(p, SDL_Rect{ 0, 0, 299, 35 }, x, y);
    if (!info.empty()) textC(fontSmall(), info, 200, y + 9 + (info.find('\n') == std::string::npos ? 4 : 0));
}

int menuList(const std::vector<MenuItem>& items, int& sel, float y0, bool* cancel, bool draw) {
    const int n = (int)items.size();
    const float RH = n > 7 ? 19.0f : 22.0f, BW = 256;
    if (draw) {
        plat::Image* bar = image("assets/images/hud/menu/selector.png");
        for (int i = 0; i < n; i++) {
            const float y = y0 + i * RH;
            const bool hot = i == sel;
            if (bar) blitScaled(bar, SDL_Rect{ 0, hot ? 0 : 24, 256, 24 }, 200 - BW * 0.5f, y, BW, RH - 2, hot ? 255 : 170);
            BitmapFont& f = items[i].enabled ? fontMedium() : fontMedium();
            const SDL_Color c = !items[i].enabled ? SDL_Color{ 120, 120, 140, 255 } : hot ? SDL_Color{ 255, 255, 255, 255 } : SDL_Color{ 190, 205, 235, 255 };
            const float sc = std::min(1.0f, (BW - 16) / std::max(1.0f, textW(f, items[i].label + (items[i].value.empty() ? "" : "  " + items[i].value))));
            const float ty = y + (RH - 2 - 16 * sc) * 0.5f;
            if (items[i].value.empty()) textC(f, items[i].label, 200, ty, sc, c);
            else {
                text(f, items[i].label, 200 - BW * 0.5f + 8, ty, sc, c);
                const float vw = textW(f, items[i].value, sc);
                text(f, items[i].value, 200 + BW * 0.5f - 8 - vw, ty, sc, SDL_Color{ 255, 220, 60, 255 });
            }
        }
        if (sel >= 0 && sel < n) drawInfoPanel(items[sel].info);
        return -1;
    }
    if (cancel) *cancel = false;
    auto step = [&](int d) {
        for (int k = 0; k < n; k++) { sel = (sel + d + n) % n; if (items[sel].enabled) break; }
        moveSound();
    };
    if (plat::pressed(plat::BTN_DOWN)) step(1);
    if (plat::pressed(plat::BTN_UP)) step(-1);
    for (int i = 0; i < n; i++) {
        const float y = y0 + i * RH;
        if (!items[i].enabled) continue;
        if ((g_touch.hoverIn(200 - BW * 0.5f, y, BW, RH) || g_touch.pressIn(200 - BW * 0.5f, y, BW, RH)) && sel != i) sel = i;
        if (g_touch.tapIn(200 - BW * 0.5f, y, BW, RH)) { sel = i; click(); return i; }
    }
    if (accept()) {
        if (sel >= 0 && sel < n && items[sel].enabled) { click(); return sel; }
    }
    if (goBack() && cancel) { click(); *cancel = true; }
    return -1;
}

}
