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
        if (t > 0.5f && (plat::pressed(plat::BTN_ACCEPT) || plat::pressed(plat::BTN_START) || g_touch.tapped)) { click(); go = true; return false; }
        if (plat::pressed(plat::BTN_BACK)) return false;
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
            if (t > 0.2f && (plat::pressed(plat::BTN_ACCEPT) || g_touch.tapped)) { click(); return false; }
            if (plat::pressed(plat::BTN_BACK)) { click(); back = true; return false; }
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
        if (plat::pressed(plat::BTN_BACK) || scroll > total + 20) return false;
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

// Devuelve el índice del equipo o -1 si se volvió.
int selectTeam(const std::string& tip, int start, int exclude) {
    const int N = (int)teams().size();
    int sel = std::max(0, std::min(N - 1, start));
    if (sel == exclude) sel = (sel + 1) % N;
    float t = 0, slide = 0;
    int result = -2;
    loop([&](float dt) {
        t += dt;
        slide *= 0.8f;
        int d = 0;
        if (plat::pressed(plat::BTN_RIGHT) || plat::pressed(plat::BTN_DOWN)) d = 1;
        if (plat::pressed(plat::BTN_LEFT) || plat::pressed(plat::BTN_UP)) d = -1;
        if (g_touch.tapIn(-g_view.ox, 0, 70 + g_view.ox, 230)) d = -1;
        if (g_touch.tapIn(330, 0, 70 + g_view.ox, 230)) d = 1;
        if (d) {
            do sel = (sel + d + N) % N; while (sel == exclude);
            slide = (float)d * 40; moveSound();
        }
        if (plat::pressed(plat::BTN_ACCEPT) || g_touch.tapIn(70, 0, 260, 230) || g_touch.tapIn(70, 255, 260, 45)) { click(); result = sel; return false; }
        if (plat::pressed(plat::BTN_BACK)) { click(); result = -1; return false; }
        return true;
    }, [&] {
        drawBackPattern(t);
        const TeamDef& d = teams()[sel];
        textC(fontMedium(), tip, 200, 4, 1, { 255, 230, 120, 255 });
        if (plat::Image* b = image("assets/images/hud/selectBack.png")) blit(b, SDL_Rect{ 0, 0, 400, 139 }, 0, 24);
        // Capitán sobre la base, con el nombre del equipo.
        if (plat::Image* base = image("assets/images/hud/selectBase.png")) {
            const int f = (int)(t * 10) % 12;
            blit(base, SDL_Rect{ 0, f * 21, 64, 21 }, 70 - 32 - slide, 122);
        }
        drawCaptain(sel, 70 - slide, 132, 2.0f, 20, t);
        textC(fontBig(), d.name, 245 - slide * 0.5f, 34, std::min(1.0f, 250.0f / std::max(1.0f, textW(fontBig(), d.name))));
        const PlayerDef& cap = d.players[std::max(0, std::min(10, d.captain - 1))];
        text(fontSmall(), text("info_captain") + cap.name, 140, 74);
        text(fontSmall(), text("info_formation") + d.formation.substr(0, 1) + "-" + d.formation.substr(1, 1) + "-" + d.formation.substr(2), 140, 86);
        const char* keys[4] = { "stat_attack", "stat_medium", "stat_defense", "stat_goalkeeper" };
        const int vals[4] = { d.offense, d.middle, d.defense, d.goalKeeper };
        for (int i = 0; i < 4; i++) {
            text(fontSmall(), text(keys[i]), 140, 102 + i * 11);
            text(fontSmall(), stars(vals[i]), 214, 102 + i * 11, 1, { 255, 220, 80, 255 });
        }
        // Información en el panel de abajo.
        {
            const SDL_FRect r = R(6, 168, 388, 124);
            plat::fillRoundRect(r, 8 * g_view.k, { 70, 110, 200, 255 });
            plat::fillRoundRect({ r.x + g_view.k, r.y + g_view.k, r.w - 2 * g_view.k, r.h - 2 * g_view.k }, 7 * g_view.k, { 0, 18, 52, 235 });
        }
        float y = 176;
        auto para = [&](const std::string& head, const std::string& body, SDL_Color c) {
            text(fontSmall(), head, 16, y, 1, c);
            float x = 16 + textW(fontSmall(), head);
            std::string word, line;
            // Corte de líneas simple por palabras.
            auto flush = [&] { text(fontSmall(), line, x, y); y += 11; x = 16; line.clear(); };
            for (size_t i = 0; i <= body.size(); i++) {
                const char c2 = i < body.size() ? body[i] : ' ';
                if (c2 == ' ' || c2 == '\n') {
                    const std::string cand = line.empty() ? word : line + " " + word;
                    if (x + textW(fontSmall(), cand) > 384 && !line.empty()) { flush(); line = word; }
                    else line = cand;
                    word.clear();
                    if (c2 == '\n') flush();
                } else word += c2;
            }
            if (!line.empty()) flush();
            y += 3;
        };
        para(text("info_general"), d.info, { 140, 200, 255, 255 });
        para(text("info_theGood"), d.advantages, { 120, 255, 120, 255 });
        para(text("info_theBad"), d.disadvantages, { 255, 130, 120, 255 });
        // Flechas.
        const float a = 0.5f + 0.5f * std::sin(t * 6);
        const SDL_Color yc = { 255, 220, 60, (Uint8)(150 + 105 * a) };
        auto tri = [&](float x, float y0, bool right) {
            const float k = g_view.k, ox = g_view.ox;
            const float s = right ? 1.0f : -1.0f;
            plat::fillTriangle({ (x + ox) * k, (y0 - 10) * k }, { (x + ox + 12 * s) * k, y0 * k }, { (x + ox) * k, (y0 + 10) * k }, yc);
        };
        tri(14, 92, false); tri(386, 92, true);
        char buf[16]; snprintf(buf, sizeof buf, "%d/%d", sel + 1, N);
        text(fontSmall(), buf, 390 - textW(fontSmall(), buf), 152);
    });
    return result;
}

// ---------------- Presentación del partido ----------------
bool versusScreen(const std::string& title, int a, int b) {
    float t = 0; bool go = false;
    loop([&](float dt) {
        t += dt;
        if (t > 0.6f && (plat::pressed(plat::BTN_ACCEPT) || plat::pressed(plat::BTN_START) || g_touch.tapped)) { click(); go = true; return false; }
        if (plat::pressed(plat::BTN_BACK)) { click(); return false; }
        return true;
    }, [&] {
        drawBackPattern(t);
        textC(fontBig(), title, 200, 14, std::min(1.0f, 380.0f / std::max(1.0f, textW(fontBig(), title))), { 255, 220, 80, 255 });
        if (plat::Image* p = image("assets/images/hud/selectPanel.png")) {
            blitScaled(p, SDL_Rect{ 0, 0, 192, 64 }, 16, 60, 160, 150, 220);
            blitScaled(p, SDL_Rect{ 0, 0, 192, 64 }, 224, 60, 160, 150, 220);
        }
        drawCaptain(a, 96, 170, 2.0f, 20, t);
        drawCaptain(b, 304, 170, 2.0f, 24, t);
        const TeamDef& A = teams()[a];
        const TeamDef& B = teams()[b];
        textC(fontMedium(), A.name, 96, 180, std::min(1.0f, 150 / std::max(1.0f, textW(fontMedium(), A.name))), { 120, 180, 255, 255 });
        textC(fontMedium(), B.name, 304, 180, std::min(1.0f, 150 / std::max(1.0f, textW(fontMedium(), B.name))), { 255, 130, 120, 255 });
        textC(fontBig(), text("versus"), 200, 112);
        if (t > 0.6f && blink(t)) if (plat::Image* pe = image("assets/lang/images/hud/pressEnter.png")) blit(pe, SDL_Rect{ 56, 8, 400, 48 }, 0, 232);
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
            const int b = selectTeam(text(std::string("selectTip_") + m + "_2"), lastB == a ? (a + 1) % (int)teams().size() : lastB, a);
            if (b < 0) continue;
            lastA = a; lastB = b;
            if (!versusScreen(text("vsAmistoso"), a, b)) continue;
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
        if (t > 0.8f && (plat::pressed(plat::BTN_ACCEPT) || plat::pressed(plat::BTN_BACK) || g_touch.tapped)) { click(); return false; }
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
        if (!strcmp(g, "select")) { selectTeam(text("selectTip_cup"), 2, -1); return; }
        if (!strcmp(g, "menu")) { mainMenu(); return; }
        if (!strcmp(g, "versus")) { versusScreen(text("vsCalcarFinal"), 0, 5); return; }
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
