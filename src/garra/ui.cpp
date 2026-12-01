#include "ui.h"
#include "../launcher/settings.h"
#include <cmath>

namespace garra {

View g_view;
Touch g_touch;

void beginView() {
    if (vc::settings().stretch) {
        plat::setView43(true, 512);
        g_view.k = 384.0f / 300.0f;
        g_view.w = 400;
    } else {
        plat::setView43(false, plat::SCREEN_W);
        g_view.k = plat::SCREEN_H / 300.0f;
        g_view.w = plat::SCREEN_W / g_view.k;
    }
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

void drawBackPattern(float t) {
    plat::Image* p = image("assets/images/hud/backPattern.png");
    if (!p) { plat::fillScreen({ 0, 40, 110, 255 }); return; }
    plat::fillScreen({ 0, 51, 128, 255 });
    const float off = std::fmod(t * 12.0f, 256.0f);
    const float x0 = -g_view.ox - 256 - off, y0 = -256 + off * 0.5f;
    for (float y = y0; y < 300; y += 256)
        for (float x = x0; x < g_view.w - g_view.ox; x += 256) blit(p, SDL_Rect{ 0, 0, 256, 256 }, x, y);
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
        if (vc::settings().stretch) { px = px / plat::SCREEN_W * 400; py = py / plat::SCREEN_H * 300; }
        else { px = px / g_view.k - g_view.ox; py = py / g_view.k; }
        if (!wasDown) { sx = px; sy = py; maxMove = 0; }
        x = px; y = py;
        maxMove = std::max(maxMove, std::hypot(px - sx, py - sy));
    } else if (wasDown && maxMove < 18) { tapped = true; tx = sx; ty = sy; }
    wasDown = down;
}

bool Touch::hoverIn(float rx, float ry, float rw, float rh) const {
    float hx, hy;
    if (!plat::pointerHover(&hx, &hy)) return false;
    if (vc::settings().stretch) { hx = hx / plat::SCREEN_W * 400; hy = hy / plat::SCREEN_H * 300; }
    else { hx = hx / g_view.k - g_view.ox; hy = hy / g_view.k; }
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
    if (plat::pressed(plat::BTN_ACCEPT)) {
        if (sel >= 0 && sel < n && items[sel].enabled) { click(); return sel; }
    }
    if (plat::pressed(plat::BTN_BACK) && cancel) { click(); *cancel = true; }
    return -1;
}

}
