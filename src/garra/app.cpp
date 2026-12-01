// Flujo del juego como en el original: logos, pantalla de título, menús de menu.xml, elección de equipos,
// presentación del partido, partido, menú de fin de partido y la Copa Calcar.
#include "game.h"
#include "match.h"
#include "ui.h"
#include "../launcher/launcher.h"
#include "../launcher/settings.h"
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace garra {

namespace {

const char* MENU_MUSIC = "assets/audio/music/garrasoccer.ogg";
bool g_quitGame = false;

vc::Settings& S() { return vc::settings(); }
void saveSettings() { S().save(); S().apply(); }

float blink(float t) { return std::fmod(t, 1.0f) < 0.65f ? 1.0f : 0.0f; }

void menuMusic() {
    if (!plat::musicPlaying()) plat::playMusic(MENU_MUSIC);
}

// ---------------- Logos ----------------
void splash() {
    const char* logos[2] = { "assets/images/splashScreens/batoviLogo.png", "assets/images/splashScreens/calcarLogo.png" };
    for (const char* l : logos) {
        float t = 0;
        loop([&](float dt) {
            t += dt;
            if (t > 0.4f && (plat::anyPressed() || g_touch.tapped)) t = std::max(t, 2.1f);
            return t < 2.5f;
        }, [&] {
            plat::fillScreen({ 255, 255, 255, 255 });
            if (plat::Image* i = image(l)) blit(i, SDL_Rect{ 0, 0, 400, 300 }, 0, 0);
            const float a = t < 0.4f ? 1 - t / 0.4f : t > 2.1f ? (t - 2.1f) / 0.4f : 0;
            if (a > 0) fillRect(-g_view.ox, 0, g_view.w, 300, { 0, 0, 0, (Uint8)(std::min(1.0f, a) * 255) });
        });
        if (plat::quitRequested()) return;
    }
}

// ---------------- Pantalla de título ----------------
bool titleScreen() {
    float t = 0;
    bool go = false;
    plat::playMusic("assets/audio/music/garra_soccer_intro.ogg", false);
    loop([&](float dt) {
        t += dt;
        if (t > 0.5f && (accept() || plat::pressed(plat::BTN_START) || g_touch.tapped)) { click(); go = true; return false; }
        if (goBack()) return false;
        return true;
    }, [&] {
        plat::fillScreen({ 255, 255, 255, 255 });
        if (plat::Image* m = image("assets/images/misc/mainScreen.png")) blit(m, SDL_Rect{ 0, 0, 400, 300 }, 0, 0);
        if (blink(t) > 0) if (plat::Image* p = image("assets/lang/images/hud/pressEnter.png")) blit(p, SDL_Rect{ 56, 8, 400, 48 }, 0, 192);
        if (t < 0.5f) fillRect(-g_view.ox, 0, g_view.w, 300, { 0, 0, 0, (Uint8)((1 - t / 0.5f) * 255) });
    });
    return go;
}

// ---------------- Ayuda y créditos ----------------
void showHelp(const std::vector<std::string>& pages) {
    for (size_t i = 0; i < pages.size() && !plat::quitRequested(); i++) {
        float t = 0; bool back = false;
        plat::Image* img = image("assets/lang/images/help/" + pages[i] + ".png");
        loop([&](float dt) {
            t += dt;
            if (t > 0.2f && (accept() || g_touch.tapped)) { click(); return false; }
            if (goBack()) { click(); back = true; return false; }
            return true;
        }, [&] {
            drawBackPattern(t);
            if (img) blit(img, SDL_Rect{ 0, 0, 512, 256 }, 200 - 256, 150 - 128 - 6);
            if (plat::Image* tip = image("assets/images/hud/tips/enterTip.png")) if (blink(t)) blit(tip, SDL_Rect{ 0, 0, 32, 32 }, 380, 270);
        });
        if (back) return;
    }
}

void credits() {
    struct Line { int kind; std::string s; };   // 0 nombre, 1 título, 2 imagen
    std::vector<Line> lines;
    auto d = plat::assetRead("assets/data/credits.dat");
    std::string all(d.begin(), d.end()), l;
    size_t a = 0;
    while (a <= all.size()) {
        size_t b = all.find('\n', a);
        if (b == std::string::npos) b = all.size();
        l = all.substr(a, b - a);
        a = b + 1;
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
        if (l.empty()) lines.push_back({ 0, "" });
        else if (l[0] == '$') lines.push_back({ 2, l.substr(1) });
        else if (l[0] == '#') lines.push_back({ 1, decodeText(l.substr(1)) });
        else lines.push_back({ 0, decodeText(l) });
    }
    auto imgFor = [](const std::string& n) -> plat::Image* {
        if (n == "credits1") return image("assets/lang/images/hud/credits1.jpg");
        if (n == "credits2") return image("assets/lang/images/hud/batovi.png");
        if (n == "credits3") return image("assets/lang/images/hud/calcar.png");
        return nullptr;
    };
    auto lineH = [](const Line& ln) { return ln.kind == 2 ? 72.0f : ln.kind == 1 ? 20.0f : 12.0f; };
    float total = 0; for (auto& ln : lines) total += lineH(ln);
    float t = 0, scroll = -300;
    loop([&](float dt) {
        t += dt;
        scroll += dt * (plat::held(plat::BTN_ACCEPT) || g_touch.down ? 90.0f : 28.0f);
        if (goBack() || scroll > total + 20) return false;
        return true;
    }, [&] {
        drawBackPattern(t);
        fillRect(-g_view.ox, 0, g_view.w, 300, { 0, 0, 0, 110 });
        float y = -scroll;
        for (auto& ln : lines) {
            const float h = lineH(ln);
            if (y > -80 && y < 310) {
                if (ln.kind == 2) { if (plat::Image* i = imgFor(ln.s)) blit(i, SDL_Rect{ 0, 0, 128, 64 }, 200 - 64, y + 4); }
                else if (ln.kind == 1) textC(fontMedium(), ln.s, 200, y + 2, 1, { 255, 220, 80, 255 });
                else textC(fontSmall(), ln.s, 200, y + 2);
            }
            y += h;
        }
        if (plat::Image* f = image("assets/images/hud/creditsFader.png")) {
            blitScaled(f, SDL_Rect{ 0, 0, 512, 64 }, -g_view.ox, 0, g_view.w, 40);
        }
        textC(fontMedium(), text("credits"), 200, 6);
    });
}

// ---------------- Elección de equipo ----------------
void drawCaptain(int team, float cx, float feetY, float scale, int anim, float t) {
    const TeamDef& d = teams()[team];
    const PlayerDef& p = d.players[std::max(0, std::min(10, d.captain - 1))];
    plat::Image* img = coloredPlayer(p.hair, p.skin, p.eyes, d.tshirt, d.shorts, d.socks, "");
    SpriteSheet& sh = playerSheet();
    auto it = sh.anims.find(anim);
    if (it == sh.anims.end() || it->second.frames.empty()) return;
    const Anim& a = it->second;
    int total = 0; for (auto& f : a.frames) total += f.ticks;
    int tick = (int)(t * 60) % std::max(1, total), idx = 0;
    for (; idx < (int)a.frames.size() - 1 && tick >= a.frames[idx].ticks; idx++) tick -= a.frames[idx].ticks;
    const float k = g_view.k;
    drawSprite(sh, img, a.frames[idx].frame, (cx + g_view.ox) * k, feetY * k, scale * k, a.frames[idx].flip);
}

std::string stars(int n) { return std::string((size_t)std::max(0, std::min(4, n)), (char)0x89); }

// Texto con cortes de línea por palabras dentro de un ancho; devuelve la Y siguiente.
float wrapText(const std::string& head, const std::string& body, float x0, float y, float maxX, SDL_Color c, float lineH) {
    std::string all = head + body, word, line;
    auto flush = [&] { text(fontSmall(), line, x0, y, 1, c); y += lineH; line.clear(); };
    for (size_t i = 0; i <= all.size(); i++) {
        const char ch = i < all.size() ? all[i] : ' ';
        if (ch == ' ' || ch == '\n') {
            const std::string cand = line.empty() ? word : line + " " + word;
            if (x0 + textW(fontSmall(), cand) > maxX && !line.empty()) { flush(); line = word; }
            else line = cand;
            word.clear();
            if (ch == '\n') flush();
        } else word += ch;
    }
    if (!line.empty()) flush();
    return y;
}

// Cuadro gris con las abreviaturas de los 16 equipos (4x4), como en el original.
const float GRID_X = 104, GRID_Y = 210, GRID_W = 192, GRID_H = 62;
SDL_FRect gridCell(int i) { return { GRID_X + 4 + (i % 4) * 46.0f, GRID_Y + 7 + (i / 4) * 12.0f, 46, 12 }; }

// Devuelve el índice del equipo o -1 si se volvió. "chosen": equipo ya elegido por el usuario (al elegir
// el rival la pantalla pasa a rojo y ese equipo queda marcado en blanco en el cuadro).
int selectTeam(const std::string& tip, int start, int chosen) {
    const int N = (int)teams().size();
    const bool rival = chosen >= 0;
    int sel = std::max(0, std::min(N - 1, start));
    float t = 0;
    int result = -2;
    loop([&](float dt) {
        t += dt;
        // Flechas: izquierda/derecha de a uno; arriba/abajo de fila en el cuadro.
        int d = 0;
        if (plat::pressed(plat::BTN_RIGHT)) d = 1;
        if (plat::pressed(plat::BTN_LEFT)) d = -1;
        if (plat::pressed(plat::BTN_DOWN)) d = 4;
        if (plat::pressed(plat::BTN_UP)) d = -4;
        if (g_touch.tapIn(-g_view.ox, 60, 34 + g_view.ox, 80)) d = -1;
        if (g_touch.tapIn(366, 60, 34 + g_view.ox, 80)) d = 1;
        if (d) { sel = (sel + d + N) % N; moveSound(); }
        for (int i = 0; i < N && i < 16; i++) {
            const SDL_FRect c = gridCell(i);
            if (!g_touch.tapIn(c.x, c.y, c.w, c.h)) continue;
            if (i == sel) { click(); result = sel; return false; }   // tocar el elegido otra vez = aceptar
            sel = i; moveSound();
        }
        if (accept() || g_touch.tapIn(34, 20, 332, 180)) { click(); result = sel; return false; }
        if (goBack()) { click(); result = -1; return false; }
        return true;
    }, [&] {
        drawBackPattern(t, rival);
        const TeamDef& d = teams()[sel];
        // Franja de arriba con el pedido.
        fillRect(-g_view.ox, 0, g_view.w, 22, { 0, 0, 0, 170 });
        text(fontMedium(), tip, 392 - textW(fontMedium(), tip, 0.8f), 5, 0.8f, { 255, 255, 255, 255 });
        if (!plat::touchControlsAvailable()) if (plat::Image* tipImg = image("assets/images/hud/tips/backTip(WIN).png")) blit(tipImg, blink(t) ? SDL_Rect{ 0, 0, 46, 18 } : SDL_Rect{ 0, 18, 46, 18 }, 6, 2);
        // Nombre del equipo.
        textC(fontBig(), d.name, 218, 30, std::min(0.85f, 270.0f / std::max(1.0f, textW(fontBig(), d.name))));
        // Paneles del original: el chico (fuerzas) a la izquierda y el grande (datos) a la derecha.
        if (plat::Image* b = image(rival ? "assets/images/hud/selectBack2.png" : "assets/images/hud/selectBack.png")) blit(b, SDL_Rect{ 0, 0, 400, 139 }, 0, 66);
        if (plat::Image* base = image(rival ? "assets/images/hud/selectBase2.png" : "assets/images/hud/selectBase.png")) blit(base, SDL_Rect{ 0, ((int)(t * 10) % 11) * 21, 64, 21 }, 49 - 32, 104);
        drawCaptain(sel, 49, 116, 1.0f, 20, t);
        const char* keys[4] = { "stat_attack", "stat_medium", "stat_defense", "stat_goalkeeper" };
        const int vals[4] = { d.offense, d.middle, d.defense, d.goalKeeper };
        for (int i = 0; i < 4; i++) {
            const std::string k = text(keys[i]);
            text(fontSmall(), k, 70 - textW(fontSmall(), k), 140 + i * 12);
            text(fontSmall(), stars(vals[i]), 71, 140 + i * 12);
        }
        const PlayerDef& cap = d.players[std::max(0, std::min(10, d.captain - 1))];
        float y = 73;
        text(fontSmall(), text("info_captain") + cap.name, 130, y); y += 20;
        text(fontSmall(), text("info_formation") + d.formation.substr(0, 1) + "-" + d.formation.substr(1, 1) + "-" + d.formation.substr(2), 130, y); y += 20;
        y = wrapText(text("info_general"), d.info, 130, y, 396, { 255, 255, 255, 255 }, 10) + 6;
        y = wrapText(text("info_theGood"), d.advantages, 130, y, 396, { 170, 205, 255, 255 }, 10) + 6;
        wrapText(text("info_theBad"), d.disadvantages, 130, y, 396, { 160, 160, 175, 255 }, 10);
        // Flechas a los costados.
        const float a = 0.5f + 0.5f * std::sin(t * 6);
        const SDL_Color yc = { 255, 220, 60, (Uint8)(150 + 105 * a) };
        auto tri = [&](float x, float y0, bool right) {
            const float k = g_view.k, ox = g_view.ox, sg = right ? 1.0f : -1.0f;
            plat::fillTriangle({ (x + ox) * k, (y0 - 9) * k }, { (x + ox + 11 * sg) * k, y0 * k }, { (x + ox) * k, (y0 + 9) * k }, yc);
        };
        tri(18 - g_view.ox * 0.5f, 92, false); tri(382 + g_view.ox * 0.5f, 92, true);
        // Cuadro gris de abreviaturas.
        {
            const SDL_FRect r = R(GRID_X, GRID_Y, GRID_W, GRID_H);
            const float k = g_view.k;
            plat::fillRoundRect(r, 7 * k, { 200, 200, 205, 255 });
            plat::fillRoundRect({ r.x + k, r.y + k, r.w - 2 * k, r.h - 2 * k }, 6 * k, { 30, 30, 34, 240 });
            for (int i = 0; i < N && i < 16; i++) {
                const SDL_FRect c = gridCell(i);
                std::string ab = teams()[i].shortName;
                const bool hot = i == sel;
                if (hot) ab = std::string(1, (char)0x89) + ab + std::string(1, (char)0x89);
                const SDL_Color col = hot || i == chosen ? SDL_Color{ 255, 255, 255, 255 } : SDL_Color{ 140, 140, 148, 255 };
                textC(fontSmall(), ab, c.x + c.w * 0.5f, c.y + 2, 1, col);
            }
        }
    });
    return result;
}

// ---------------- Presentación del partido ----------------
// humanA / humanB: -1 máquina, 0 = J1, 1 = J2 (se marca con la etiqueta como en el original).
bool versusScreen(const std::string& title, int a, int b, int humanA = 0, int humanB = -1) {
    float t = 0; bool go = false;
    loop([&](float dt) {
        t += dt;
        if (t > 0.6f && (accept() || plat::pressed(plat::BTN_START) || g_touch.tapped)) { click(); go = true; return false; }
        if (goBack()) { click(); return false; }
        return true;
    }, [&] {
        drawBackPattern(t);
        if (!plat::touchControlsAvailable()) if (plat::Image* tipImg = image("assets/images/hud/tips/backTip(WIN).png")) blit(tipImg, blink(t) ? SDL_Rect{ 0, 0, 46, 18 } : SDL_Rect{ 0, 18, 46, 18 }, 6, 2);
        textC(fontBig(), title, 200, 30, std::min(1.0f, 380.0f / std::max(1.0f, textW(fontBig(), title))));
        plat::Image* various = image("assets/images/misc/various.png");
        auto side = [&](int team, int human, float cx, float feet, bool red) {
            blit(various, SDL_Rect{ red ? 51 : 16, 0, 34, 11 }, cx - 17, feet - 6);
            drawCaptain(team, cx, feet, 1.0f, 20, t);
            if (human >= 0) blit(various, human == 0 ? SDL_Rect{ 0, 15, 15, 10 } : SDL_Rect{ 0, 26, 16, 10 }, cx - 8, feet - 56);
        };
        side(a, humanA, 40, 128, false);
        side(b, humanB, 360, 228, true);
        const TeamDef& A = teams()[a];
        const TeamDef& B = teams()[b];
        const float sa = std::min(0.62f, 270.0f / std::max(1.0f, textW(fontBig(), A.name)));
        const float sb = std::min(0.62f, 270.0f / std::max(1.0f, textW(fontBig(), B.name)));
        text(fontBig(), A.name, 82, 112, sa);
        textC(fontBig(), text("versus"), 200, 158);
        text(fontBig(), B.name, 320 - textW(fontBig(), B.name, sb), 212, sb);
        if (t > 0.6f) if (plat::Image* e = image("assets/images/hud/tips/enterTip.png")) blit(e, blink(t) ? SDL_Rect{ 0, 0, 32, 28 } : SDL_Rect{ 0, 32, 32, 28 }, 184, 262);
    });
    return go;
}

// ---------------- Menú de opciones al final del partido y de la copa ----------------
std::string runSmallMenu(const std::string& page, const std::string& title, bool friendly) {
    const MenuPage* mp = menuPage(page);
    if (!mp) return "";
    std::vector<MenuItem> items; std::vector<const MenuOption*> opts;
    for (auto& o : mp->options) {
        if (o.condFlag == "friendly" && !friendly) continue;
        items.push_back({ o.text, o.info });
        opts.push_back(&o);
    }
    int sel = 0; float t = 0; std::string res;
    std::string cur = page;
    loop([&](float dt) {
        t += dt;
        bool cancel = false;
        const int r = menuList(items, sel, 150, &cancel, false);
        if (cancel) {
            for (size_t i = 0; i < opts.size(); i++) if (opts[i]->text == mp->cancel) { res = opts[i]->action.empty() ? opts[i]->link : opts[i]->action; return false; }
            return true;
        }
        if (r >= 0) { res = opts[r]->action.empty() ? "link:" + opts[r]->link : opts[r]->action; return false; }
        return true;
    }, [&] {
        drawBackPattern(t);
        drawTitleLogo(200, 4, 240);
        textC(fontBig(), title, 200, 108, std::min(1.0f, 380.0f / std::max(1.0f, textW(fontBig(), title))));
        menuList(items, sel, 150, nullptr, true);
    });
    return res;
}

// ---------------- Partidos ----------------
MatchSetup baseSetup() {
    MatchSetup s;
    s.minutes = S().matchMinutes; s.speed = S().gameSpeed; s.hardHeader = S().hardHeader != 0;
    return s;
}

void playMusicAfterMatch() { plat::playMusic(MENU_MUSIC); }

void exhibition(MatchMode mode) {
    static int lastA = 0, lastB = 1;
    const char* m = mode == MODE_1PvsCPU ? "1PvsCPU" : mode == MODE_1Pvs2P ? "1Pvs2P" : "CPUvsCPU";
    bool choose = true;
    while (!plat::quitRequested()) {
        if (choose) {
            const int a = selectTeam(text(std::string("selectTip_") + m + "_1"), lastA, -1);
            if (a < 0) return;
            const int b = selectTeam(text(std::string("selectTip_") + m + "_2"), lastB, a);
            if (b < 0) continue;
            lastA = a; lastB = b;
            if (!versusScreen(text("vsAmistoso"), a, b, mode == MODE_CPUvsCPU ? -1 : 0, mode == MODE_1Pvs2P ? 1 : -1)) continue;
        }
        MatchSetup s = baseSetup();
        s.mode = mode; s.team[0] = lastA; s.team[1] = lastB; s.title = text("vsAmistoso");
        plat::stopMusic();
        MatchResult r = playMatch(s);
        playMusicAfterMatch();
        if (plat::quitRequested() || r.quit) return;
        const std::string title = std::to_string(r.goals[0]) + " - " + std::to_string(r.goals[1]);
        const std::string a = runSmallMenu("endMatchMenu", title, true);
        if (a == "change_teams") { choose = true; continue; }
        if (a == "again") { choose = false; continue; }
        return;
    }
}

// ---------------- Copa Calcar ----------------
// Rivales de las cuatro rondas: al azar (según el equipo y las copas ganadas) y de menor a mayor categoría.
std::vector<int> cupOpponents(int team) {
    const int N = (int)teams().size();
    std::vector<int> o;
    for (int i = 0; i < N; i++) if (i != team) o.push_back(i);
    uint32_t seed = 2166136261u ^ (uint32_t)(team * 7919 + S().cupWinners * 104729);
    for (int i = (int)o.size() - 1; i > 0; i--) { seed = seed * 1664525u + 1013904223u; std::swap(o[i], o[seed % (uint32_t)(i + 1)]); }
    o.resize(std::min<size_t>(4, o.size()));
    std::stable_sort(o.begin(), o.end(), [](int a, int b) { return teams()[a].category < teams()[b].category; });
    return o;
}

const char* ROUND_KEYS[4] = { "vsCalcarOctavos", "vsCalcarCuartos", "vsCalcarSemiFinal", "vsCalcarFinal" };

void winnerScreen(int team, bool fresh) {
    float t = 0;
    loop([&](float dt) {
        t += dt;
        if (t > 0.8f && (accept() || goBack() || g_touch.tapped)) { click(); return false; }
        return true;
    }, [&] {
        drawBackPattern(t);
        if (fresh) textC(fontBig(), text("CalcarCupVictory"), 200, 20, std::min(1.0f, 390.0f / std::max(1.0f, textW(fontBig(), text("CalcarCupVictory")))), { 255, 220, 80, 255 });
        textC(fontBig(), teams()[team].name, 200, 60, std::min(1.0f, 380.0f / std::max(1.0f, textW(fontBig(), teams()[team].name))));
        if (plat::Image* l = image("assets/images/misc/logo_calcar.png")) blit(l, SDL_Rect{ 0, 0, 64, 32 }, 168, 100, false, 255, 1);
        static const int poses[4] = { 200, 210, 220, 230 };
        for (int i = 0; i < 4; i++) drawCaptain(team, 80 + i * 80, 230, 1.6f, poses[(i + (int)(t / 2)) % 4], t + i * 0.3f);
        textC(fontMedium(), text("CalcarCupCongrats"), 200, 250, 1, { 255, 255, 255, 255 });
    });
}

void calcarCup(bool continuing) {
    if (!continuing || S().cupTeam < 0) {
        const int t = selectTeam(text("selectTip_cup"), 0, -1);
        if (t < 0) return;
        S().cupTeam = t; S().cupRound = 0; saveSettings();
    }
    while (!plat::quitRequested()) {
        const int me = S().cupTeam;
        if (me < 0) return;
        const std::vector<int> opp = cupOpponents(me);
        const int round = std::max(0, std::min(3, S().cupRound));
        const int rival = opp[round];
        const std::string title = text(ROUND_KEYS[round]);
        if (!versusScreen(title, me, rival)) return;
        MatchSetup s = baseSetup();
        s.mode = MODE_1PvsCPU; s.cup = true; s.team[0] = me; s.team[1] = rival; s.title = title;
        plat::stopMusic();
        MatchResult r = playMatch(s);
        playMusicAfterMatch();
        if (plat::quitRequested() || r.quit) return;
        const std::string score = std::to_string(r.goals[0]) + " - " + std::to_string(r.goals[1]);
        if (r.goals[0] > r.goals[1]) {
            if (round == 3) {
                S().cupWinners |= 1 << me; S().cupTeam = -1; S().cupRound = 0; saveSettings();
                winnerScreen(me, true);
                return;
            }
            S().cupRound = round + 1; saveSettings();
            const std::string a = runSmallMenu("versusCupMenu", text("calcarCup_win") + " " + score, false);
            if (a == "continue") continue;
            if (a == "link:versusCupMenuConfirm") {
                const std::string c = runSmallMenu("versusCupMenuConfirm", text("calcarCup_win") + " " + score, false);
                if (c == "quit_accept") return;
                continue;
            }
            return;
        }
        if (r.goals[0] == r.goals[1]) {
            // Empate: se vuelve a jugar la misma ronda.
            const std::string a = runSmallMenu("versusCupMenu", text("calcarCup_draw") + " " + score, false);
            if (a == "continue") continue;
            return;
        }
        S().cupTeam = -1; S().cupRound = 0; saveSettings();
        runSmallMenu("endMatchMenuHack", text("calcarCup_fail") + " " + score, false);
        return;
    }
}

// ---------------- Menú principal (menu.xml) ----------------
bool condOk(const std::string& c) {
    if (c.empty()) return true;
    if (c == "ContinueCalcarCup") return S().cupTeam >= 0;
    if (c == "cupHasBeenWonBefore") return S().cupWinners != 0;
    if (c == "winOnly") return true;     // en el port: "Pantalla" abre gráficos, controles y sonido
    if (c == "wideScreen") return false;
    if (c == "friendly") return true;
    if (c.compare(0, 12, "winCategory:") == 0) {
        const int cat = atoi(c.c_str() + 12);
        for (size_t i = 0; i < teams().size(); i++) if ((S().cupWinners >> i) & 1 && teams()[i].category == cat) return true;
        return false;
    }
    if (c.compare(0, 14, "teamWonTheCup:") == 0) {
        const int i = teamIndex(c.substr(14));
        return i >= 0 && ((S().cupWinners >> i) & 1);
    }
    return true;
}

std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> v; size_t a = 0;
    while (true) { size_t b = s.find(sep, a); v.push_back(s.substr(a, b - a)); if (b == std::string::npos) break; a = b + 1; }
    return v;
}

void mainMenu() {
    std::string page = "mainMenu";
    int sel = 0;
    float t = 0;
    struct Entry { MenuItem item; MenuOption opt; };
    std::vector<Entry> entries;
    auto build = [&] {
        entries.clear();
        const MenuPage* mp = menuPage(page);
        if (!mp) return;
        for (auto& o : mp->options) {
            if (!condOk(o.condFlag)) continue;
            Entry e{ { o.text, o.info }, o };
            if (o.link == "screenAdjust") {
                e.item.label = decodeText("Pantalla y controles");
                e.item.info = decodeText("Gráficos, controles táctiles,\nmando y volumen del sonido.");
                e.opt.link.clear(); e.opt.action = "portOptions";
            }
            if (o.action == "select:time:" + std::to_string(S().matchMinutes) || o.action == "select:speed:" + std::to_string(S().gameSpeed))
                e.item.label = std::string(1, (char)0x89) + " " + e.item.label;
            if (o.action == "switch:sound") e.item.value = S().music || S().sfx ? "Si" : "No";
            entries.push_back(e);
            // Opción extra del port (está en las reglas del original): cabezazo fácil o difícil.
            if (page == "options" && o.action == "switch:sound") {
                Entry h{ { "Cabezazo", decodeText("Fácil: con la tecla de pase.\nDifícil: con la tecla de tirar.") }, MenuOption{} };
                h.item.value = S().hardHeader ? decodeText("Difícil") : decodeText("Fácil");
                h.opt.action = "switch:header";
                entries.push_back(h);
            }
        }
        if (sel >= (int)entries.size()) sel = 0;
    };
    build();
    menuMusic();
    auto go = [&](const std::string& p, const std::string& sub) {
        page = p; sel = 0;
        build();
        // sublink = optionN: en la página nueva queda elegida esa opción.
        if (sub.size() > 6) sel = std::max(0, std::min((int)entries.size() - 1, atoi(sub.c_str() + 6)));
    };
#ifdef HOST
    if (const char* gp = getenv("GARRA_PAGE")) go(gp, "");
#endif
    std::vector<std::string> pendingHelp;
    std::string pending;
    auto update = [&](float dt) {
        t += dt;
        std::vector<MenuItem> items; for (auto& e : entries) items.push_back(e.item);
        bool cancel = false;
        int r = menuList(items, sel, 112, &cancel, false);
        if (cancel) {
            const MenuPage* mp = menuPage(page);
            if (mp && !mp->cancel.empty())
                for (size_t i = 0; i < entries.size(); i++) if (entries[i].opt.text == mp->cancel) { r = (int)i; break; }
            if (r < 0 && page != "mainMenu") { go("mainMenu", ""); return true; }
        }
        if (r < 0) return true;
        const MenuOption o = entries[r].opt;
        if (!o.link.empty()) { go(o.link, o.sublink); return true; }
        const std::vector<std::string> a = split(o.action, ':');
        if (a[0] == "quitGame") { g_quitGame = true; return false; }
        if (a[0] == "select" && a.size() >= 3) {
            if (a[1] == "time") S().matchMinutes = atoi(a[2].c_str());
            else S().gameSpeed = atoi(a[2].c_str());
            saveSettings();
            go("options", a[1] == "time" ? "option0" : "option1");
            return true;
        }
        if (o.action == "switch:sound") {
            static int keepM = 80, keepS = 80;
            if (S().music || S().sfx) { keepM = S().music; keepS = S().sfx; S().music = S().sfx = 0; }
            else { S().music = keepM ? keepM : 80; S().sfx = keepS ? keepS : 80; }
            saveSettings(); build();
            return true;
        }
        if (o.action == "switch:header") { S().hardHeader ^= 1; saveSettings(); build(); return true; }
        if (a[0] == "CalcarCup" && a.size() >= 3) {
            if (a[1] == "startNew" && a[2] == "new") {
                if (S().cupTeam >= 0) { go("confirmNewCup", ""); return true; }
                pending = "newCup"; return false;
            }
            if (a[1] == "startNew" && a[2] == "abort") { go("calcarCup", ""); return true; }
            if (a[1] == "startNew" && a[2] == "confirm") { S().cupTeam = -1; saveSettings(); pending = "newCup"; return false; }
        }
        if (a[0] == "CalcarCup" && a.size() >= 2 && a[1] == "continue") { pending = "continueCup"; return false; }
        if (a[0] == "startNewExhibition" && a.size() >= 2) { pending = "ex:" + a[1]; return false; }
        if (a[0] == "showHelp") { pendingHelp.assign(a.begin() + 1, a.end()); pending = "help"; return false; }
        if (a[0] == "gotoCredits") { pending = "credits"; return false; }
        if (a[0] == "winner" && a.size() >= 2) { pending = "winner:" + a[1]; return false; }
        if (o.action == "portOptions") { pending = "port"; return false; }
        return true;
    };
    auto draw = [&] {
        drawBackPattern(t);
        drawTitleLogo(200, 2, 250);
        std::vector<MenuItem> items; for (auto& e : entries) items.push_back(e.item);
        if (page == "confirmNewCup") textC(fontSmall(), text("CalcarCupStartNew"), 200, 96);
        menuList(items, sel, 112, nullptr, true);
    };
    while (!plat::quitRequested() && !g_quitGame) {
        pending.clear();
        loop(update, draw);
        if (pending.empty()) return;
        // Acciones que abren otra pantalla: al volver se sigue en el mismo menú.
        const std::string p = pending;
        if (p == "newCup") { calcarCup(false); go("calcarCup", ""); }
        else if (p == "continueCup") { calcarCup(true); go("calcarCup", ""); }
        else if (p.compare(0, 3, "ex:") == 0) {
            const std::string m = p.substr(3);
            exhibition(m == "1Pvs2P" ? MODE_1Pvs2P : m == "CPUvsCPU" ? MODE_CPUvsCPU : MODE_1PvsCPU);
        } else if (p == "help") showHelp(pendingHelp);
        else if (p == "credits") credits();
        else if (p.compare(0, 7, "winner:") == 0) { const int i = teamIndex(p.substr(7)); if (i >= 0) winnerScreen(i, false); }
        else if (p == "port") vc::runOptionsMenu();
        menuMusic();
        const int keep = sel;
        build();
        sel = std::min(keep, (int)entries.size() - 1);
    }
}

}  // namespace

void run() {
#ifdef HOST
    // Pruebas en PC: GARRA_TEST=match (CPU contra CPU), select (elegir equipo), menu (menú principal).
    if (const char* g = getenv("GARRA_TEST")) {
        if (!strcmp(g, "match")) { MatchSetup s = baseSetup(); s.mode = MODE_CPUvsCPU; s.team[0] = 3; s.team[1] = 9; playMatch(s); return; }
        if (!strcmp(g, "select")) { selectTeam(text("selectTip_cup"), 11, -1); return; }
        if (!strcmp(g, "rival")) { selectTeam(text("selectTip_1PvsCPU_2"), 5, 8); return; }
        if (!strcmp(g, "menu")) { mainMenu(); return; }
        if (!strcmp(g, "versus")) { versusScreen(text("vsAmistoso"), 11, 12); return; }
    }
#endif
    splash();
    while (!plat::quitRequested() && !g_quitGame) {
        if (!titleScreen()) return;
        plat::playMusic(MENU_MUSIC);
        mainMenu();
        return;
    }
}

}
