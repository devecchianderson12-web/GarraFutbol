// Partido de Garra Fútbol: cancha del original (3072x1024 en pantalla) con el mundo en 3D del motor:
// x a lo largo (-1440..1440), z a lo ancho (-720..720, arriba..abajo) y altura. La proyección reproduce
// la perspectiva de la imagen de la cancha (las líneas de fondo inclinadas).
// El comportamiento sale de las reglas (GameScripts) del original: tiros según cuánto se aprieta el botón,
// pase bajo/alto, barrida, cabezazo, cambio de jugador, golero, saques, festejos y lamentos.
#include "match.h"
#include "ui.h"
#include "../launcher/launcher.h"
#include "../launcher/settings.h"
#include <cmath>
#include <cstdlib>
#include <algorithm>
#include <cstring>
#include <functional>
#include <vector>

// Registro de jugadas (tiros, atajadas, goles) solo en la versión de PC para pruebas.
#ifdef HOST
#define GLOG(...) plat::log(__VA_ARGS__)
#else
#define GLOG(...) ((void)0)
#endif

namespace garra {

namespace {

constexpr float FX = 1440, FZ = 720;           // medio largo y medio ancho de la cancha
// Valores del original (garrafut.exe): travesaño a 78.08, puntería hasta 93.7 del centro del arco.
constexpr float GOAL_Z = 112, GOAL_H = 78.08f, GOAL_D = 95, AIM_Z = 93.696f;
constexpr float G = 480;                        // gravedad de la pelota (SoccerBall: -480)
constexpr float PG = 800;                       // gravedad de los saltos de los jugadores
constexpr float BOUNCE = 0.65f, BOUNCE_MIN = 20; // rebote: vertical y horizontal x0.65; deja de picar bajo 20
constexpr float ROLL_FRICTION = 100, AIR_DRAG = 0.35f;
constexpr float SHOT_H = 63.08f, SHOT_APEX = 156.16f;   // altura de llegada de los tiros y techo de la parábola
const float SPEEDS[4] = { 0.75f, 1.0f, 1.3f, 1.7f };

float frand() { return (float)rand() / (float)RAND_MAX; }
float frand(float a, float b) { return a + (b - a) * frand(); }
float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
float len(float x, float z) { return std::sqrt(x * x + z * z); }

// Escala horizontal según la profundidad (línea de fondo: x de pantalla 2620 arriba, 2975 abajo).
float depthScale(float z) { return (1084.0f + (z + FZ) * 355.0f / (2 * FZ)) / FX; }
SDL_FPoint proj(float x, float z, float alt) { return { 1536 + x * depthScale(z), 510 + z * 0.5f - alt }; }

enum State { ST_RUN, ST_KICK, ST_SLIDE, ST_FALL, ST_HEADER, ST_THROW, ST_GKDIVE, ST_GKHOLD, ST_CELEB, ST_SAD };
enum Phase { PH_KICKOFF, PH_PLAY, PH_OUT, PH_THROWIN, PH_CORNER, PH_GOALKICK, PH_GOAL, PH_HALFTIME, PH_END };

struct Player {
    int team = 0, idx = 0;            // idx 0 = golero
    const PlayerDef* def = nullptr;
    plat::Image* img = nullptr;
    float x = 0, z = 0, vx = 0, vz = 0, alt = 0, valt = 0;
    float fx = 1, fz = 0;             // hacia dónde mira
    State st = ST_RUN; float stT = 0, stDur = 0;
    float cool = 0;                   // no puede tocar la pelota hasta que llegue a 0
    float tx = 0, tz = 0;             // destino de la IA
    int anim = 20, af = 0; float at = 0;
    float decide = 0;                 // próxima decisión de la IA con la pelota
    bool bestJump = false, tackleAfter = false;   // golero: "salto mejor" y barrida al caer
    float speed() const { return 118 + 42 * def->speed; }
    bool gk() const { return idx == 0; }
    bool busy() const { return st == ST_FALL || st == ST_SLIDE || st == ST_KICK || st == ST_HEADER || st == ST_GKDIVE; }
};

struct Ball {
    float x = 0, z = 0, y = 0, vx = 0, vz = 0, vy = 0;
    int owner = -1, lastTeam = -1, lastTouch = -1;
    int passTo = -1;                  // jugador al que va el pase
    float spin = 0;
};

struct Pad {
    float dx = 0, dz = 0;
    bool s = false, x = false, sP = false, sR = false, xP = false, xR = false;
};

struct Team {
    const TeamDef* def = nullptr;
    int side = 1;                     // 1 = ataca hacia la derecha
    int goals = 0;
    int human = -1;                   // -1 CPU, 0 J1, 1 J2
    int sel = 9;                      // jugador manejado
    float chargeS = -1, chargeX = -1; // tiempo apretando cada botón (-1 = suelto)
};

struct Sign { std::string img; float t = -1; };

class Match {
public:
    explicit Match(const MatchSetup& s);
    MatchResult run();

private:
    MatchSetup setup;
    Team tm[2];
    Player pl[22];
    Ball ball;
    Phase phase = PH_KICKOFF;
    float phaseT = 0;
    int half = 0;
    float clock = 0, halfLen = 180;
    int kickTeam = 0, restartTeam = 0, restartKind = 0, taker = -1, goalTeam = 0, firstKick = 0;
    float restartX = 0, restartZ = 0;
    int lastScorer = -1;
    float bannerT = -1;
    Sign sign;
    float camX = 0, camY = 0;
    bool paused = false; int pauseSel = 0; bool pauseConfirm = false;
    bool quit = false, finished = false;
    float fade = 1;                   // negro al empezar y en los cambios de posición
    float endT = 0;
    Pad pads[2];
    uint8_t prevKeys[2][6] = {};
    float realT = 0;

    Player& P(int i) { return pl[i]; }
    Player* owner() { return ball.owner >= 0 ? &pl[ball.owner] : nullptr; }
    float rivalGoalX(int t) const { return tm[t].side * FX; }
    float ownGoalX(int t) const { return -tm[t].side * FX; }

    void readPads();
    void startKickoff(int team, bool resetAll);
    void placeFormation(int t, bool kickoff);
    void formationTarget(Player& p, float& x, float& z);
    void update(float dt, float rdt);
    void updateHuman(Team& t, Player& p, const Pad& pad, float dt);
    void updateAI(Player& p, float dt);
    void updateCarrierAI(Player& p, float dt);
    void updateGK(Player& p, float dt);
    void movePlayer(Player& p, float dt);
    void updateBall(float dt);
    void checkPossession(float dt);
    void kickBall(Player& p, float tx, float tz, float speed, float vy, int passTo = -1);
    void shoot(Player& p, float charge, float aim, bool chip);
    void gkJump(Player& p, float vy, float h, float predict);
    bool pass(Player& p, bool high, float dirx, float dirz);
    int bestPassTarget(Player& p, float dirx, float dirz, bool high);
    void header(Player& p);
    void slide(Player& p);
    void giveBall(int i);
    void goalScored(int team);
    void ballOut(bool sideline);
    void setupRestart();
    void doRestartKick(bool human, const Pad* pad);
    void showSign(const char* name) { sign.img = name; sign.t = 0; }
    void switchPlayer(Team& t, bool nearestToBall);
    int nearestTo(int team, float x, float z, int exclude = -1, bool allowGK = false);
    void setAnim(Player& p, int id) { if (p.anim != id) { p.anim = id; p.af = 0; p.at = 0; } }
    void stepAnim(Player& p, float dt);
    int dirIndex(const Player& p) const;
    void celebrate(int team);

    void draw();
    void drawWorld();
    void drawHud();
    void drawPause();
    void updatePause();
};

Match::Match(const MatchSetup& s) : setup(s) {
    halfLen = s.minutes * 60.0f * 0.5f;
    for (int t = 0; t < 2; t++) {
        tm[t].def = &teams()[s.team[t]];
        tm[t].side = t == 0 ? 1 : -1;
        tm[t].human = s.mode == MODE_CPUvsCPU ? -1 : s.mode == MODE_1PvsCPU ? (t == 0 ? 0 : -1) : t;
        tm[t].sel = 9;
    }
    // Si los dos equipos usan la misma camiseta, el visitante usa camiseta blanca o negra.
    std::string shirt[2] = { tm[0].def->tshirt, tm[1].def->tshirt };
    if (shirt[0] == shirt[1]) shirt[1] = shirt[0] == "white" ? "black" : "white";
    for (int t = 0; t < 2; t++)
        for (int i = 0; i < 11; i++) {
            Player& p = pl[t * 11 + i];
            p.team = t; p.idx = i;
            p.def = &tm[t].def->players[i];
            const TeamDef& d = *tm[t].def;
            p.img = i == 0 ? coloredPlayer(p.def->hair, p.def->skin, p.def->eyes, d.gkTshirt, d.gkShort, d.gkSocks, d.gkGloves)
                           : coloredPlayer(p.def->hair, p.def->skin, p.def->eyes, shirt[t], d.shorts, d.socks, "");
        }
    firstKick = rand() % 2;
    startKickoff(firstKick, true);
}

void Match::placeFormation(int t, bool kickoff) {
    for (int i = 0; i < 11; i++) {
        Player& p = pl[t * 11 + i];
        float x, z;
        if (kickoff) {
            if (i == 0) { x = ownGoalX(t) + tm[t].side * 40; z = 0; }
            else {
                const SDL_FPoint f = formation(tm[t].def->formation)[i - 1];
                x = tm[t].side * std::min(-60.0f, -FX + f.x * FX * 1.3f);
                z = (f.y - 0.5f) * 2 * FZ * 0.85f;
            }
        } else formationTarget(p, x, z);
        p.x = p.tx = x; p.z = p.tz = z;
        p.vx = p.vz = 0; p.alt = 0; p.valt = 0; p.st = ST_RUN; p.cool = 0;
        p.fx = (float)tm[t].side; p.fz = 0;
        setAnim(p, 20 + dirIndex(p));
    }
}

void Match::startKickoff(int team, bool resetAll) {
    kickTeam = team;
    phase = PH_KICKOFF; phaseT = 0;
    if (resetAll) { placeFormation(0, true); placeFormation(1, true); fade = 1; }
    ball = Ball{};
    // Saca el centrodelantero (el último de la formación) y espera un compañero al lado.
    const int a = team * 11 + 10, b = team * 11 + 9;
    pl[a].x = -tm[team].side * 6; pl[a].z = 0;
    pl[b].x = -tm[team].side * 30; pl[b].z = 60;
    pl[a].tx = pl[a].x; pl[a].tz = pl[a].z; pl[b].tx = pl[b].x; pl[b].tz = pl[b].z;
    giveBall(a);
    taker = a;
    for (int t = 0; t < 2; t++) tm[t].sel = t == team ? 10 : 9;
    showSign("kickOff");
}

void Match::formationTarget(Player& p, float& x, float& z) {
    const Team& t = tm[p.team];
    if (p.gk()) { x = ownGoalX(p.team) + t.side * 40; z = clampf(ball.z * 0.15f, -90, 90); return; }
    const SDL_FPoint f = formation(t.def->formation)[p.idx - 1];
    const bool attacking = ball.owner >= 0 && pl[ball.owner].team == p.team;
    // Posición base (0 = arco propio, 1 = arco rival) corrida según dónde está la pelota.
    float bx = (-FX + f.x * 2 * FX) * t.side;
    bx += ball.x * 0.5f + (attacking ? 200.0f : -160.0f) * t.side;
    const float limit = FX - 120;
    x = clampf(bx, -limit, limit);
    // Los defensores no pasan mucho la mitad; los delanteros no bajan tanto.
    if (f.x < 0.3f) x = t.side > 0 ? std::min(x, 300.0f) : std::max(x, -300.0f);
    z = (f.y - 0.5f) * 2 * FZ * 0.8f + ball.z * 0.3f;
    z = clampf(z, -FZ + 40, FZ - 40);
}

int Match::dirIndex(const Player& p) const {
    if (std::fabs(p.fz) > std::fabs(p.fx) * 0.9f) return p.fz > 0 ? 0 : 4;
    return p.fx > 0 ? 2 : 6;
}

void Match::stepAnim(Player& p, float dt) {
    auto& anims = playerSheet().anims;
    auto it = anims.find(p.anim);
    if (it == anims.end() || it->second.frames.empty()) return;
    const Anim& a = it->second;
    float rate = 1;
    if (p.anim <= 6) rate = clampf(len(p.vx, p.vz) / 150.0f, 0.4f, 1.6f);
    p.at += dt * 60 * rate;
    int guard = 0;
    while (p.af < (int)a.frames.size() && p.at >= a.frames[p.af].ticks && guard++ < 64) {
        p.at -= a.frames[p.af].ticks;
        if (p.af + 1 < (int)a.frames.size()) p.af++;
        else if (a.loop == 1) p.af = 0;
        else { p.at = 0; break; }
    }
}

int Match::nearestTo(int team, float x, float z, int exclude, bool allowGK) {
    int best = -1; float bd = 1e9f;
    for (int i = team * 11; i < team * 11 + 11; i++) {
        if (i == exclude || (!allowGK && pl[i].gk())) continue;
        const float d = len(pl[i].x - x, pl[i].z - z);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

void Match::switchPlayer(Team& t, bool) {
    const int team = (int)(&t - tm);
    const float px = ball.x + ball.vx * 0.25f, pz = ball.z + ball.vz * 0.25f;
    const int cur = team * 11 + t.sel;
    int n = nearestTo(team, px, pz, cur);
    if (n >= 0) t.sel = n - team * 11;
}

void Match::giveBall(int i) {
    Player& p = pl[i];
    ball.owner = i; ball.lastTeam = p.team; ball.lastTouch = i; ball.passTo = -1;
    ball.vx = ball.vz = ball.vy = 0; ball.y = 0;
    p.decide = frand(0.25f, 0.6f);
    if (tm[p.team].human >= 0 && !p.gk()) tm[p.team].sel = p.idx;
}

void Match::kickBall(Player& p, float tx, float tz, float speed, float vy, int passTo) {
    const float dx = tx - ball.x, dz = tz - ball.z, d = std::max(1.0f, len(dx, dz));
    ball.owner = -1;
    ball.vx = dx / d * speed; ball.vz = dz / d * speed; ball.vy = vy;
    ball.lastTeam = p.team; ball.lastTouch = (int)(&p - pl); ball.passTo = passTo;
    p.cool = 0.3f;
    p.fx = dx / d; p.fz = dz / d;
    p.st = ST_KICK; p.stT = 0; p.stDur = 0.25f;
    setAnim(p, 40 + dirIndex(p));
    playSfx(speed > 1000 ? "player/powerKick" : "player/kick");
}

// Tiro al arco (KickToGoal del original): la fuerza depende de cuánto se mantuvo el botón. La pelota se
// patea para llegar al arco a una altura 63.08 x nivel (+- dispersión), con la parábola limitada a 156.
void Match::shoot(Player& p, float charge, float aim, bool chip) {
    float speed, lvl, spread;
    if (chip) { speed = 396; lvl = 0.75f; spread = 0.5f; }
    else if (charge < 0.1f) { speed = 660; lvl = 0.1f; spread = 0; }
    else if (charge < 0.3f) { speed = 660; lvl = 0.5f; spread = 16; }
    else if (charge < 0.6f) { speed = 990; lvl = 0.8f; spread = 16; }
    else { speed = 1155; lvl = 1.0f; spread = 64; }
    speed *= 0.85f + 0.15f * p.def->power;
    const float gx = rivalGoalX(p.team);
    const float tz = clampf(aim, -1, 1) * AIM_Z;
    float dx = gx - ball.x, dz = tz - ball.z;
    // Desvío de la dirección según la imprecisión del jugador.
    const float ang = frand(-1, 1) * p.def->inaccuracy * (chip ? 0.6f : 1.2f) * 3.14159f / 180;
    const float c = std::cos(ang), sn = std::sin(ang);
    const float rx = dx * c - dz * sn, rz = dx * sn + dz * c;
    dx = rx; dz = rz;
    const float dist = std::max(1.0f, len(dx, dz)), t = dist / speed;
    const float h = SHOT_H * lvl + frand(-spread, spread) * std::max(0.5f, p.def->inaccuracy * 0.5f);
    float vy = (h - ball.y + 0.5f * G * t * t) / t;
    if (ball.y + vy * vy / (2 * G) > SHOT_APEX) vy = std::sqrt(2 * G * std::max(0.0f, SHOT_APEX - ball.y));
    kickBall(p, ball.x + dx, ball.z + dz, speed, std::max(0.0f, vy));
    if (!chip && charge >= 0.6f) ball.spin = 1;
    GLOG("TIRO equipo %d nivel %.2f vel %.0f vy %.0f dist %.0f", p.team, lvl, speed, vy, dist);
}

int Match::bestPassTarget(Player& p, float dirx, float dirz, bool high) {
    const int team = p.team, me = (int)(&p - pl);
    const float dl = len(dirx, dirz);
    int best = -1; float bs = -1e9f;
    for (int i = team * 11 + 1; i < team * 11 + 11; i++) {
        if (i == me) continue;
        const Player& q = pl[i];
        const float vx = q.x - p.x, vz = q.z - p.z, d = len(vx, vz);
        if (d < 50 || d > (high ? 1300 : 900)) continue;
        float score = 0;
        if (dl > 0.1f) {
            const float c = (vx * dirx + vz * dirz) / (d * dl);
            if (c < 0.35f) continue;
            score += c * 3;
        }
        score += (vx * tm[team].side) / 700.0f;            // hacia adelante
        score -= std::fabs(d - (high ? 500 : 280)) / 600.0f;
        // Compañero libre: lejos de los rivales y de la línea del pase.
        float open = 1e9f;
        for (int j = (1 - team) * 11; j < (1 - team) * 11 + 11; j++) {
            const Player& o = pl[j];
            open = std::min(open, len(o.x - q.x, o.z - q.z));
            if (!high) {
                const float t = clampf(((o.x - p.x) * vx + (o.z - p.z) * vz) / (d * d), 0, 1);
                const float lx = p.x + vx * t - o.x, lz = p.z + vz * t - o.z;
                if (len(lx, lz) < 26 && t > 0.1f) score -= 1.2f;
            }
        }
        score += std::min(open, 200.0f) / 120.0f;
        if (score > bs) { bs = score; best = i; }
    }
    return best;
}

bool Match::pass(Player& p, bool high, float dirx, float dirz) {
    int q = bestPassTarget(p, dirx, dirz, high);
    if (q < 0) q = bestPassTarget(p, 0, 0, high);
    if (q < 0) {   // nadie: pelotazo hacia adelante
        kickBall(p, ball.x + tm[p.team].side * 400, ball.z + dirz * 200, high ? 520 : 480, high ? 300 : 0);
        return true;
    }
    Player& r = pl[q];
    const float d = len(r.x - ball.x, r.z - ball.z);
    if (high) {
        const float vy = 280 + d * 0.08f, t = 2 * vy / G;
        const float lx = r.x + r.vx * t * 0.6f, lz = r.z + r.vz * t * 0.6f;
        kickBall(p, lx, lz, std::min(900.0f, len(lx - ball.x, lz - ball.z) / t), vy, q);
        r.tx = lx; r.tz = lz;
    } else {
        const float sp = clampf(d * 1.4f + 200, 300, 720), t = d / sp;
        kickBall(p, r.x + r.vx * t * 0.7f, r.z + r.vz * t * 0.7f, sp, 0, q);
    }
    if (tm[p.team].human >= 0) tm[p.team].sel = r.idx;
    return true;
}

void Match::header(Player& p) {
    p.st = ST_HEADER; p.stT = 0; p.stDur = 0.45f; p.valt = 230;
    setAnim(p, 30 + dirIndex(p));
    const float gx = rivalGoalX(p.team);
    const float toGoal = std::fabs(gx - ball.x);
    ball.owner = -1; ball.lastTeam = p.team; ball.lastTouch = (int)(&p - pl);
    p.cool = 0.3f;
    if (toGoal < 520 && std::fabs(ball.z) < 420) {
        // Cerca del arco: sale con la fuerza de un súper tiro.
        const float tz = frand(-GOAL_Z * 0.8f, GOAL_Z * 0.8f);
        const float dx = gx - ball.x, dz = tz - ball.z, d = len(dx, dz);
        ball.vx = dx / d * 1000; ball.vz = dz / d * 1000; ball.vy = -60;
        playSfx("player/powerKick");
    } else {
        // Cabezazo hacia donde mira (dirección normalizada) y un poco hacia el arco rival.
        float hx = p.fx, hz = p.fz;
        const float hl = len(hx, hz);
        if (hl < 0.01f) { hx = (float)tm[p.team].side; hz = 0; } else { hx /= hl; hz /= hl; }
        ball.vx = hx * 420; ball.vz = hz * 420; ball.vy = 120;
        playSfx("player/kick");
    }
}

void Match::slide(Player& p) {
    p.st = ST_SLIDE; p.stT = 0; p.stDur = ball.owner == (int)(&p - pl) ? 0.25f : 0.35f;
    float l = len(p.fx, p.fz);
    if (l < 0.01f) { p.fx = (float)tm[p.team].side; p.fz = 0; l = 1; }
    p.vx = p.fx / l * 320; p.vz = p.fz / l * 320;
    setAnim(p, 10);
    playSfx("player/slide");
}

void Match::readPads() {
    // J1: controles de la plataforma (teclado, mando o táctiles). S = patear/barrida, X = pase/cambio.
    Pad& a = pads[0];
    a.dx = (plat::held(plat::BTN_RIGHT) ? 1.0f : 0.0f) - (plat::held(plat::BTN_LEFT) ? 1.0f : 0.0f);
    a.dz = (plat::held(plat::BTN_DOWN) ? 1.0f : 0.0f) - (plat::held(plat::BTN_UP) ? 1.0f : 0.0f);
    a.s = plat::held(plat::BTN_JUMP); a.x = plat::held(plat::BTN_SHOOT);
    a.sP = plat::pressed(plat::BTN_JUMP); a.sR = plat::released(plat::BTN_JUMP);
    a.xP = plat::pressed(plat::BTN_SHOOT); a.xR = plat::released(plat::BTN_SHOOT);
    // J2 (modo dos jugadores): I J K L para moverse, U patear, O pase.
    const Uint8* k = SDL_GetKeyboardState(nullptr);
    const uint8_t now[6] = { k[SDL_SCANCODE_J], k[SDL_SCANCODE_L], k[SDL_SCANCODE_I], k[SDL_SCANCODE_K], k[SDL_SCANCODE_U], k[SDL_SCANCODE_O] };
    Pad& b = pads[1];
    b.dx = (float)now[1] - now[0]; b.dz = (float)now[3] - now[2];
    b.sP = now[4] && !prevKeys[1][4]; b.sR = !now[4] && prevKeys[1][4]; b.s = now[4];
    b.xP = now[5] && !prevKeys[1][5]; b.xR = !now[5] && prevKeys[1][5]; b.x = now[5];
    memcpy(prevKeys[1], now, 6);
    for (Pad* p : { &a, &b }) {
        const float l = len(p->dx, p->dz);
        if (l > 1) { p->dx /= l; p->dz /= l; }
    }
}

// ---------------- Jugador manejado por una persona ----------------
void Match::updateHuman(Team& t, Player& p, const Pad& pad, float dt) {
    const int me = (int)(&p - pl);
    const bool hasBall = ball.owner == me;
    if (!p.busy() && p.st == ST_RUN) {
        const float sp = p.speed() * (hasBall ? 0.92f : 1.0f);
        p.vx = pad.dx * sp; p.vz = pad.dz * sp;
        if (pad.dx != 0 || pad.dz != 0) { p.fx = pad.dx; p.fz = pad.dz; }
    }
    if (hasBall) {
        if (pad.sP) t.chargeS = 0;
        if (t.chargeS >= 0) {
            t.chargeS += dt;
            if (!pad.s || t.chargeS >= 0.6f) {
                // Apuntar: arriba = palo de arriba, abajo = palo de abajo; hacia atrás = picarla.
                const float aim = pad.dz < -0.3f ? -1.0f : pad.dz > 0.3f ? 1.0f : 0;
                const bool chip = pad.dx * t.side < -0.5f && t.chargeS < 0.3f;
                shoot(p, t.chargeS, aim, chip);
                t.chargeS = -1;
            }
        }
        if (pad.xP) t.chargeX = 0;
        if (t.chargeX >= 0 && ball.owner == me) {
            t.chargeX += dt;
            if (!pad.x || t.chargeX >= 0.35f) {
                pass(p, t.chargeX >= 0.15f, pad.dx != 0 || pad.dz != 0 ? pad.dx : p.fx, pad.dx != 0 || pad.dz != 0 ? pad.dz : p.fz);
                t.chargeX = -1;
            }
        }
        return;
    }
    t.chargeS = t.chargeX = -1;
    if (p.busy()) return;
    // Pelota alta cerca: cabezazo (fácil = botón de pase, difícil = botón de patear).
    const bool headerBtn = setup.hardHeader ? pad.sP : pad.xP;
    const float bd = len(ball.x - p.x, ball.z - p.z);
    if (headerBtn && ball.owner < 0 && ball.y > 30 && ball.y < 110 && bd < 60) {
        header(p);
        return;
    }
    if (pad.sP) { slide(p); return; }
    if (pad.xP) { switchPlayer(t, true); moveSound(); }
}

// ---------------- Inteligencia de la máquina ----------------
void Match::updateCarrierAI(Player& p, float dt) {
    Team& t = tm[p.team];
    const float gx = rivalGoalX(p.team);
    const float dGoal = len(gx - p.x, -p.z);
    // Rival más cercano adelante.
    float nd = 1e9f; const Player* near = nullptr;
    for (int j = (1 - p.team) * 11; j < (1 - p.team) * 11 + 11; j++) {
        const float d = len(pl[j].x - p.x, pl[j].z - p.z);
        if (d < nd) { nd = d; near = &pl[j]; }
    }
    // Conducir hacia el arco esquivando al rival más cercano.
    float dx = gx - p.x, dz = (std::fabs(p.x - gx) < 500 ? 0 : p.z * 0.3f) - p.z;
    const float dl = std::max(1.0f, len(dx, dz));
    dx /= dl; dz /= dl;
    if (near && nd < 110) {
        const float ax = p.x - near->x, az = p.z - near->z, al = std::max(1.0f, len(ax, az));
        const float w = (110 - nd) / 110 * 1.2f;
        dx += ax / al * w * 0.6f; dz += az / al * w;
        const float l = len(dx, dz); dx /= l; dz /= l;
    }
    if (std::fabs(p.z) > FZ - 60) dz -= p.z > 0 ? 0.6f : -0.6f;
    const float sp = p.speed() * 0.9f;
    p.vx = dx * sp; p.vz = dz * sp; p.fx = dx; p.fz = dz;
    p.decide -= dt;
    if (p.decide > 0) return;
    p.decide = frand(0.1f, 0.6f);   // KickLv0-4: demora de 0.1 a 0.6 s
    if (dGoal < 560 && std::fabs(p.z) < 450) {
        const float r = frand();
        if (dGoal < 300 || r < 0.55f) {
            const float charge = dGoal < 260 ? frand(0, 0.3f) : dGoal < 420 ? frand(0.1f, 0.6f) : frand(0.3f, 0.7f);
            shoot(p, charge, frand(-0.9f, 0.9f), false);
            return;
        }
    }
    if (near && nd < 75 && frand() < 0.65f) { pass(p, frand() < 0.3f, dx, dz); return; }
    if (frand() < 0.12f) pass(p, frand() < 0.4f, t.side, 0);
}

// Salto del golero hacia donde va a estar la pelota (JumpAgainstTheBall: vertical, horizontal, anticipación).
void Match::gkJump(Player& p, float vy, float h, float predict) {
    const float bx = ball.x + ball.vx * predict, bz = ball.z + ball.vz * predict;
    float dx = bx - p.x, dz = bz - p.z;
    const float d = len(dx, dz);
    if (d * 4 <= h) { dx *= 4; dz *= 4; }          // ya está cerca: se acomoda sin pasarse
    else if (d > 0.01f) { dx = dx / d * h; dz = dz / d * h; }
    p.vx = dx; p.vz = dz;
    p.valt = vy; p.alt = 0.01f;
    p.st = ST_GKDIVE; p.stT = 0; p.stDur = 2.0f;
    if (len(dx, dz) > 1) { p.fx = dx; p.fz = dz; }
    const bool side = std::fabs(dz) > std::fabs(dx) * 0.7f && len(dx, dz) > 120;
    if (side) setAnim(p, dz > 0 ? 102 : 100);
    else setAnim(p, vy >= 240 ? 30 + dirIndex(p) : 320);
}

void Match::updateGK(Player& p, float dt) {
    const Team& t = tm[p.team];
    const float gx = ownGoalX(p.team);
    const int me = (int)(&p - pl);
    if (p.st == ST_GKHOLD) {
        p.vx = p.vz = 0;
        if (p.stT > 0.5f) {
            // Saque del golero: pelotazo a un compañero adelantado.
            p.st = ST_RUN;
            int best = -1; float bs = -1e9f;
            for (int i = p.team * 11 + 1; i < p.team * 11 + 11; i++) {
                const float sc = pl[i].x * t.side + frand(0, 400);
                if (sc > bs) { bs = sc; best = i; }
            }
            ball.owner = me; ball.y = 18;
            const float tx = best >= 0 ? pl[best].x : gx + t.side * 900, tz = best >= 0 ? pl[best].z : 0;
            kickBall(p, tx, tz, frand(650, 750), 120, best);
            setAnim(p, 310 + (t.side < 0 ? 2 : 0));
        }
        return;
    }
    const float bd = len(ball.x - p.x, ball.z - p.z);
    // Pelota suelta cerca (105): salta hacia ella (3 de cada 4 salto normal, 1 "el mejor salto").
    if (ball.owner < 0 && bd < 105 && p.cool <= 0) {
        float vy = 200, h = 400, pr = 0.1f;
        if (bd > 70 && ball.y <= 40 && ball.vy < 0) { vy = 100; h = 460; }
        const float landT = ball.vy > 0 || ball.y > 0 ? (ball.vy + std::sqrt(std::max(0.0f, ball.vy * ball.vy + 2 * G * ball.y))) / G : 0;
        const float lx = ball.x + ball.vx * landT, lz = ball.z + ball.vz * landT;
        if (ball.y > 30 && (len(ball.x - p.x, ball.z - p.z) < 60 || len(lx - p.x, lz - p.z) < 30)) { vy = 240; h = 60; pr = 0; }
        if (ball.y > 60) vy = 300;
        p.bestJump = rand() % 4 == 0;
        gkJump(p, vy, h, pr);
        GLOG("SALTO golero %d vy %.0f h %.0f pelota %.0f alto %.0f", p.team, vy, h, len(ball.vx, ball.vz), ball.y);
        return;
    }
    // Defensa: rival con la pelota a menos de 100 -> saltito hacia la pelota y a veces barrida.
    if (ball.owner >= 0 && pl[ball.owner].team != p.team && bd < 100 && p.stT > 0.1f) {
        p.tackleAfter = rand() % 2 == 0;
        p.bestJump = false;
        gkJump(p, 60, 400, 0);
        return;
    }
    // Ubicación: sobre la línea entre la pelota y el centro del arco, cerca de la línea.
    const float ax = ball.x - gx, az = ball.z;
    const float ad = std::max(1.0f, len(ax, az));
    const float out = 30;
    float tx = gx + ax / ad * out, tz = az / ad * out;
    if (std::fabs(ball.x - gx) < 700) tz = clampf(ball.z * 0.22f, -GOAL_Z + 22, GOAL_Z - 22);
    tx = gx + t.side * std::max(24.0f, std::fabs(tx - gx));
    // Pelota suelta dentro del área y sin rival más cerca: sale a buscarla.
    const int rival = nearestTo(1 - p.team, ball.x, ball.z, -1, false);
    const float rd = rival >= 0 ? len(pl[rival].x - ball.x, pl[rival].z - ball.z) : 1e9f;
    if (ball.owner < 0 && std::fabs(ball.x - gx) < 270 && std::fabs(ball.z) < 330 && bd < rd + 30) { tx = ball.x; tz = ball.z; }
    p.tx = tx; p.tz = tz;
    const float dx = p.tx - p.x, dz = p.tz - p.z, d = len(dx, dz);
    const float sp = std::min(p.speed() * 1.1f, d * 6);
    if (d > 2) { p.vx = dx / d * sp; p.vz = dz / d * sp; } else p.vx = p.vz = 0;
    p.fx = ball.x - p.x; p.fz = ball.z - p.z;
    (void)dt;
}

void Match::updateAI(Player& p, float dt) {
    if (p.gk()) { if (p.st == ST_RUN || p.st == ST_GKHOLD) updateGK(p, dt); return; }
    if (p.busy() || p.st != ST_RUN) return;
    const int me = (int)(&p - pl);
    if (ball.owner == me) { updateCarrierAI(p, dt); return; }
    Team& t = tm[p.team];
    const Player* own = owner();
    const bool weHave = own && own->team == p.team;
    float tx, tz;
    formationTarget(p, tx, tz);
    // El que va a buscar la pelota: el más cercano del equipo (si no la tenemos).
    bool chaser = false;
    if (!weHave) {
        const float px = ball.x + ball.vx * 0.3f, pz = ball.z + ball.vz * 0.3f;
        int c = nearestTo(p.team, px, pz);
        // Con una persona manejando, la máquina ayuda solo si el elegido está lejos.
        if (t.human >= 0) {
            const Player& h = pl[p.team * 11 + t.sel];
            const float hd = len(h.x - px, h.z - pz);
            const int c2 = nearestTo(p.team, px, pz, p.team * 11 + t.sel);
            c = hd < 260 ? -1 : c2;
        }
        chaser = c == me;
        if (!chaser && !own && ball.passTo == me) chaser = true;
    } else if (ball.passTo == me) chaser = false;
    if (ball.passTo == me && !own) { tx = p.tx; tz = p.tz; if (ball.vy == 0 && ball.y < 1) { tx = ball.x; tz = ball.z; } }
    else if (chaser) {
        tx = ball.x + ball.vx * 0.2f; tz = ball.z + ball.vz * 0.2f;
        if (own) {
            // Marca y barre al azar cuando está a menos de 80.
            const float d = len(own->x - p.x, own->z - p.z);
            if (d < 80 && frand() < dt * 0.9f * p.def->marking) {
                p.fx = own->x - p.x; p.fz = own->z - p.z;
                const float l = len(p.fx, p.fz); p.fx /= l; p.fz /= l;
                slide(p);
                return;
            }
        }
    }
    const float dx = tx - p.x, dz = tz - p.z, d = len(dx, dz);
    float sp = p.speed();
    if (!chaser && d < 120) sp *= 0.5f + d / 240.0f;
    if (d > 4) { p.vx = dx / d * sp; p.vz = dz / d * sp; p.fx = dx / d; p.fz = dz / d; }
    else { p.vx = p.vz = 0; p.fx = ball.x - p.x; p.fz = ball.z - p.z; }
    // Cabezazo automático.
    if (ball.owner < 0 && ball.y > 30 && ball.y < 100 && len(ball.x - p.x, ball.z - p.z) < 26 && p.cool <= 0) header(p);
}

void Match::movePlayer(Player& p, float dt) {
    p.stT += dt;
    p.cool -= dt;
    bool landed = false;
    if (p.alt > 0 || p.valt > 0) { p.alt += p.valt * dt; p.valt -= PG * dt; if (p.alt <= 0) { p.alt = 0; p.valt = 0; landed = true; } }
    switch (p.st) {
        case ST_KICK:
            if (p.stT >= p.stDur) p.st = ST_RUN;
            p.vx *= 0.9f; p.vz *= 0.9f;
            break;
        case ST_SLIDE:
            p.vx *= 1 - 1.2f * dt; p.vz *= 1 - 1.2f * dt;
            if (p.stT >= p.stDur + 0.25f) { p.st = ST_RUN; p.vx = p.vz = 0; }
            break;
        case ST_FALL:
            p.vx *= 1 - 4 * dt; p.vz *= 1 - 4 * dt;
            if (p.stT >= p.stDur) p.st = ST_RUN;
            break;
        case ST_HEADER:
            if (p.stT >= p.stDur && p.alt <= 0) p.st = ST_RUN;
            break;
        case ST_GKDIVE:
            if (landed || p.stT >= p.stDur) {
                if (p.tackleAfter) {   // GOAL_KEEPER_TACKLE: barrida hacia la pelota
                    p.tackleAfter = false;
                    p.fx = ball.x - p.x; p.fz = ball.z - p.z;
                    const float l = std::max(1.0f, len(p.fx, p.fz)); p.fx /= l; p.fz /= l;
                    slide(p); p.stDur = 0.35f;
                } else {
                    const bool wasSide = p.anim == 100 || p.anim == 102;
                    p.st = ST_FALL; p.stT = 0; p.stDur = wasSide ? 0.45f : 0.2f;
                    p.vx *= 0.3f; p.vz *= 0.3f;
                    if (!wasSide) setAnim(p, 20 + dirIndex(p));
                }
            }
            break;
        default: break;
    }
    p.x += p.vx * dt; p.z += p.vz * dt;
    p.x = clampf(p.x, -FX - 160, FX + 160);
    p.z = clampf(p.z, -FZ - 60, FZ + 60);
    // Animación según el estado.
    const int d = dirIndex(p);
    switch (p.st) {
        case ST_RUN:
            if (p.gk() && ball.owner < 0 && len(p.vx, p.vz) < 10) setAnim(p, 320);
            else if (len(p.vx, p.vz) > 10) setAnim(p, d);
            else setAnim(p, 20 + d);
            break;
        case ST_GKHOLD: setAnim(p, 300); break;
        case ST_THROW: break;
        case ST_SLIDE: if (p.anim != 10) setAnim(p, 10); break;
        case ST_FALL: if (p.anim != 80 && p.anim != 82 && p.anim != 100 && p.anim != 102) setAnim(p, p.fx >= 0 ? 80 : 82); break;
        default: break;
    }
    stepAnim(p, dt);
}

void Match::checkPossession(float dt) {
    // Robo al que conduce: por contacto, según la marca del que roba y la habilidad del que lleva.
    if (Player* o = owner()) {
        if (o->st == ST_GKHOLD) return;
        for (int j = (1 - o->team) * 11; j < (1 - o->team) * 11 + 11; j++) {
            Player& q = pl[j];
            if (q.busy() || q.cool > 0) continue;
            if (len(q.x - ball.x, q.z - ball.z) < 13) {
                const float chance = 3.0f * q.def->marking / std::max(0.3f, o->def->skill) * (0.5f + 0.5f * o->def->drivingFail);
                if (frand() < chance * dt) {
                    o->cool = 0.5f;
                    giveBall(j);
                    playSfx("player/step");
                    return;
                }
            }
        }
        return;
    }
    // Pelota suelta: la agarra el primero que llega (el golero con las manos, dentro del área).
    for (int i = 0; i < 22; i++) {
        Player& p = pl[i];
        if (p.cool > 0 || p.st == ST_FALL || p.st == ST_HEADER) continue;
        const float d = len(ball.x - p.x, ball.z - p.z);
        if (p.gk() && (p.st == ST_RUN || p.st == ST_GKDIVE || p.st == ST_SLIDE)) {
            const bool inArea = std::fabs(ball.x - ownGoalX(p.team)) < 300 && std::fabs(ball.z) < 360;
            const float reach = p.st == ST_GKDIVE ? 30.0f : 22.0f;
            if (inArea && d < reach && ball.y >= p.alt - 6 && ball.y <= p.alt + 70) {
                const float sp = len(ball.vx, ball.vz);
                float sure = 0.4f + 0.08f * tm[p.team].def->goalKeeper - sp / 2400.0f;
                if (p.bestJump) sure += 0.2f;
                if (p.st == ST_RUN && d < 14) sure += 0.15f;
                if (sp < 320 || frand() < sure) {
                    giveBall(i);
                    p.st = ST_GKHOLD; p.stT = 0; p.vx = p.vz = 0; p.valt = 0; p.alt = 0;
                    p.tackleAfter = false;
                    playSfx("player/catch");
                    GLOG("ATAJADA golero %d vel %.0f alto %.0f salto %d", p.team, sp, ball.y, (int)(p.alt > 1));
                    if (sp > 450) playSfx("tribuna/shortSuccess");
                } else {
                    // Rebote contra el golero.
                    const float s2 = std::max(160.0f, sp * 0.4f);
                    const float rx = -ball.vx, rz = ball.vz + frand(-sp, sp) * 0.6f, rl = std::max(1.0f, len(rx, rz));
                    ball.vx = rx / rl * s2; ball.vz = rz / rl * s2; ball.vy = frand(90, 220);
                    ball.lastTeam = p.team; ball.lastTouch = i; p.cool = 0.35f;
                    playSfx("tribuna/shortSuccess");
                    GLOG("REBOTE golero %d vel %.0f", p.team, sp);
                }
                return;
            }
            continue;
        }
        if (p.busy() && p.st != ST_SLIDE) continue;
        if (p.st == ST_SLIDE) {
            if (d < 22 && ball.y < 22) {
                ball.vx = p.vx * 0.8f + frand(-60, 60); ball.vz = p.vz * 0.8f + frand(-60, 60); ball.vy = 40;
                ball.lastTeam = p.team; ball.lastTouch = i; p.cool = 0.3f;
            }
            continue;
        }
        const float reach = 13 + std::min(10.0f, len(ball.vx, ball.vz) / 60.0f);
        if (d < reach && ball.y < 28) { giveBall(i); return; }
    }
}

void Match::updateBall(float dt) {
    if (Player* o = owner()) {
        if (o->st == ST_GKHOLD || o->st == ST_THROW) {
            const float fl = std::max(0.01f, len(o->fx, o->fz));
            ball.x = o->x + o->fx / fl * 5; ball.z = o->z + 1; ball.y = o->st == ST_THROW ? 44 : 16;
            return;
        }
        // Barrida al que lleva la pelota.
        for (int j = (1 - o->team) * 11; j < (1 - o->team) * 11 + 11; j++) {
            Player& q = pl[j];
            if (q.st == ST_SLIDE && q.stT < q.stDur + 0.1f && len(q.x - ball.x, q.z - ball.z) < 22) {
                if (frand() < o->def->block * 0.22f) continue;   // aguanta la barrida
                ball.owner = -1;
                ball.vx = q.vx * 0.8f + frand(-80, 80); ball.vz = q.vz * 0.8f + frand(-80, 80); ball.vy = 60;
                ball.lastTeam = q.team; ball.lastTouch = j;
                q.cool = 0.25f;
                o->st = ST_FALL; o->stT = 0; o->stDur = 0.8f; o->cool = 0.8f;
                o->vx = q.vx * 0.4f; o->vz = q.vz * 0.4f;
                setAnim(*o, q.vx >= 0 ? 80 : 82);
                return;
            }
        }
        // Conducción: la pelota va adelante del jugador (16 unidades).
        const float l = std::max(0.01f, len(o->fx, o->fz));
        const float tx = o->x + o->fx / l * 14, tz = o->z + o->fz / l * 8;
        ball.x += (tx - ball.x) * std::min(1.0f, dt * 18);
        ball.z += (tz - ball.z) * std::min(1.0f, dt * 18);
        ball.y = 0; ball.vx = o->vx; ball.vz = o->vz; ball.vy = 0;
        ball.spin += len(o->vx, o->vz) * dt / 30;
        return;
    }
    const float px = ball.x, pz = ball.z;
    const bool onGround = ball.y <= 0 && ball.vy <= 0;
    ball.x += ball.vx * dt; ball.z += ball.vz * dt;
    if (!onGround) { ball.y += ball.vy * dt - 0.5f * G * dt * dt; ball.vy -= G * dt; }
    if (ball.y <= 0) {
        ball.y = 0;
        if (ball.vy < 0) {
            // Pique: la vertical rebota con 0.65 y la horizontal pierde 35%.
            ball.vy = -ball.vy * BOUNCE;
            if (ball.vy <= BOUNCE_MIN) ball.vy = 0;
            ball.vx *= BOUNCE; ball.vz *= BOUNCE;
        }
    }
    float sp = len(ball.vx, ball.vz);
    if (sp > 1300) {   // velocidad máxima de la pelota
        ball.vx *= 1300 / sp; ball.vz *= 1300 / sp; sp = 1300;
    }
    if (sp > 0) {
        // Rodando: frena 100 por segundo; en el aire, 35% de su velocidad por segundo.
        const float dec = (ball.y <= 0 && ball.vy == 0 ? ROLL_FRICTION : sp * AIR_DRAG) * dt;
        const float ns = std::max(0.0f, sp - dec);
        ball.vx *= ns / sp; ball.vz *= ns / sp;
    }
    ball.spin += sp * dt / 30;
    if (phase != PH_PLAY) {
        // Dentro del arco después del gol: la red frena la pelota.
        if (phase == PH_GOAL && std::fabs(ball.x) > FX) {
            if (std::fabs(ball.x) > FX + GOAL_D) { ball.x = (ball.x > 0 ? 1 : -1) * (FX + GOAL_D); ball.vx = -ball.vx * 0.15f; }
            if (std::fabs(ball.z) > GOAL_Z - 4) { ball.z = (ball.z > 0 ? 1 : -1) * (GOAL_Z - 4); ball.vz = -ball.vz * 0.2f; }
            if (ball.y > GOAL_H - 6) { ball.y = GOAL_H - 6; ball.vy = -std::fabs(ball.vy) * 0.2f; }
        }
        return;
    }
    // Cruce de la línea de fondo: gol, palo o afuera.
    if (std::fabs(ball.x) > FX && std::fabs(px) <= FX) {
        const float az = std::fabs(ball.z);
        const bool postZ = az > GOAL_Z - 6 && az < GOAL_Z + 6 && ball.y < GOAL_H + 4;
        const bool bar = az < GOAL_Z + 4 && ball.y > GOAL_H - 5 && ball.y < GOAL_H + 5;
        if (postZ || bar) {
            ball.x = px; ball.vx = -ball.vx * 0.5f;
            if (postZ) ball.vz += (ball.z > 0 ? -1 : 1) * std::fabs(ball.vx) * 0.3f;
            else ball.vy = std::fabs(ball.vy) * 0.6f + 60;
            playSfx("palo");
            return;
        }
        if (az < GOAL_Z && ball.y < GOAL_H) {
            // Gol para el equipo que ataca hacia ese lado.
            const int scorer = (ball.x > 0) == (tm[0].side > 0) ? 0 : 1;
            goalScored(scorer);
            return;
        }
        ballOut(false);
        return;
    }
    if (std::fabs(ball.z) > FZ + 4 && std::fabs(pz) <= FZ + 4) { ballOut(true); return; }
}

void Match::goalScored(int team) {
    tm[team].goals++;
    GLOG("GOL equipo %d (%d-%d) alto %.0f z %.0f", team, tm[0].goals, tm[1].goals, ball.y, ball.z);
    goalTeam = team;
    phase = PH_GOAL; phaseT = 0;
    lastScorer = ball.lastTeam == team ? ball.lastTouch : -1;
    bannerT = 0;
    showSign("goal");
    playSfx("silbato/gol");
    playSfx("tribuna/success");
    celebrate(team);
}

void Match::celebrate(int team) {
    for (int i = 0; i < 22; i++) {
        Player& p = pl[i];
        p.vx = p.vz = 0;
        static const int WIN[4] = { 200, 210, 220, 230 }, SAD[7] = { 90, 92, 94, 96, 100, 102, 104 };
        if (p.team == team) { p.st = ST_CELEB; setAnim(p, WIN[rand() % 4]); }
        else { p.st = ST_SAD; setAnim(p, SAD[rand() % 7]); }
    }
    ball.owner = -1;
}

void Match::ballOut(bool sideline) {
    phase = PH_OUT; phaseT = 0;
    ball.owner = -1;
    playSfx("silbato/corto");
    const int other = ball.lastTeam < 0 ? 0 : 1 - ball.lastTeam;
    if (sideline) {
        restartTeam = other;
        restartX = clampf(ball.x, -FX + 20, FX - 20);
        restartZ = ball.z > 0 ? FZ : -FZ;
        restartKind = 1;   // 1 = lateral
        showSign("throwIn");
    } else {
        const bool rightSide = ball.x > 0;
        // Equipo que defiende ese arco.
        const int def = (tm[0].side > 0) == rightSide ? 1 : 0;
        if (ball.lastTeam == def) {
            restartTeam = 1 - def; restartKind = 2;   // córner
            restartX = rightSide ? FX - 6 : -FX + 6;
            restartZ = ball.z > 0 ? FZ - 6 : -FZ + 6;
            showSign("cornerKick");
        } else {
            restartTeam = def; restartKind = 3;       // saque de arco
            restartX = rightSide ? FX - 110 : -FX + 110;
            restartZ = 0;
            showSign("goalKick");
        }
    }
}

void Match::setupRestart() {
    ball.vx = ball.vz = ball.vy = 0;
    ball.x = restartX; ball.z = restartZ; ball.y = 0;
    ball.passTo = -1;
    if (restartKind == 3) taker = restartTeam * 11;
    else taker = nearestTo(restartTeam, restartX, restartZ);
    Player& p = pl[taker];
    p.x = restartX; p.z = restartZ;
    if (restartKind == 1) p.z += restartZ > 0 ? 4 : -4;
    p.vx = p.vz = 0; p.st = ST_RUN;
    p.fx = restartKind == 1 ? 0 : (float)tm[restartTeam].side; p.fz = restartKind == 1 ? (restartZ > 0 ? -1.0f : 1.0f) : 0;
    if (restartKind == 2) { p.fx = restartX > 0 ? -1.0f : 1.0f; p.fz = restartZ > 0 ? -0.5f : 0.5f; }
    giveBall(taker);
    if (restartKind == 1) { p.st = ST_THROW; setAnim(p, restartZ > 0 ? 52 : 50); }
    phase = restartKind == 1 ? PH_THROWIN : restartKind == 2 ? PH_CORNER : PH_GOALKICK;
    phaseT = 0;
    // Los rivales se alejan de la pelota.
    for (int j = (1 - restartTeam) * 11; j < (1 - restartTeam) * 11 + 11; j++) {
        Player& q = pl[j];
        const float d = len(q.x - ball.x, q.z - ball.z);
        if (d < 120) { q.x = ball.x + (q.x - ball.x) / std::max(1.0f, d) * 120; q.z = clampf(ball.z + (q.z - ball.z) / std::max(1.0f, d) * 120, -FZ, FZ); }
    }
    if (tm[restartTeam].human >= 0) tm[restartTeam].sel = p.idx == 0 ? tm[restartTeam].sel : p.idx;
}

void Match::doRestartKick(bool human, const Pad* pad) {
    Player& p = pl[taker];
    const Team& t = tm[p.team];
    if (phase == PH_THROWIN) {
        p.st = ST_RUN;
        setAnim(p, restartZ > 0 ? 56 : 54);
        ball.y = 40;
        float dx = 0, dz = restartZ > 0 ? -1.0f : 1.0f;
        if (human && pad && (pad->dx != 0 || pad->dz != 0)) { dx = pad->dx; dz = pad->dz; }
        else dx = t.side * 0.6f;
        int q = bestPassTarget(p, dx, dz, false);
        if (q < 0) q = nearestTo(p.team, p.x, p.z, taker);
        Player& r = pl[q];
        const float d = len(r.x - ball.x, r.z - ball.z);
        kickBall(p, r.x, r.z, clampf(d * 1.3f + 120, 220, 480), 150, q);
        p.st = ST_KICK; p.stDur = 0.4f;
        setAnim(p, restartZ > 0 ? 56 : 54);
        if (t.human >= 0) tm[p.team].sel = r.idx;
    } else if (phase == PH_CORNER) {
        const float gx = rivalGoalX(p.team);
        const float tx = gx - t.side * frand(120, 260), tz = frand(-160, 160);
        const float vy = 340, tt = 2 * vy / G;
        kickBall(p, tx, tz, len(tx - ball.x, tz - ball.z) / tt, vy);
    } else {   // saque de arco
        pass(p, true, t.side, frand(-0.6f, 0.6f));
    }
    phase = PH_PLAY; phaseT = 0;
    playSfx("silbato/corto");
}

void Match::update(float dt, float rdt) {
    realT += rdt;
    if (fade > 0) fade = std::max(0.0f, fade - rdt * 2.5f);
    if (sign.t >= 0) { sign.t += rdt; if (sign.t > 2.2f) sign.t = -1; }
    if (bannerT >= 0) { bannerT += rdt; if (bannerT > 3.0f) bannerT = -1; }
    phaseT += rdt;
    // Reloj: corre durante el juego y los saques.
    if (phase == PH_PLAY || phase == PH_OUT || phase == PH_THROWIN || phase == PH_CORNER || phase == PH_GOALKICK) {
        clock += rdt;
        if (clock >= halfLen && (phase == PH_PLAY || phase == PH_OUT)) {
            clock = halfLen;
            if (half == 0) {
                phase = PH_HALFTIME; phaseT = 0;
                showSign("firstTimeEnd");
                playSfx("silbato/final");
                for (auto& p : pl) { p.vx = p.vz = 0; p.st = ST_RUN; }
                ball.owner = -1;
            } else {
                phase = PH_END; phaseT = 0;
                showSign("endGame");
                playSfx("silbato/final");
                playSfx("tribuna/suspenseEnd");
                if (tm[0].goals != tm[1].goals) celebrate(tm[0].goals > tm[1].goals ? 0 : 1);
                else for (auto& p : pl) { p.vx = p.vz = 0; p.st = ST_SAD; setAnim(p, 20 + dirIndex(p)); }
            }
            return;
        }
    }
    switch (phase) {
        case PH_KICKOFF: {
            if (phaseT > 0.4f && phaseT - rdt <= 0.4f) playSfx("silbato/inicial");
            Player& p = pl[taker];
            const bool human = tm[kickTeam].human >= 0;
            bool go = false;
            if (phaseT > 0.5f) {
                if (human) { const Pad& pd = pads[tm[kickTeam].human]; go = pd.xP || pd.sP || phaseT > 6.0f; }
                else go = phaseT > 0.5f + 1.2f * frand() + 0.3f;
            }
            if (go) {
                const int mate = kickTeam * 11 + 9;
                kickBall(p, pl[mate].x, pl[mate].z, 260, 0, mate);
                if (human) tm[kickTeam].sel = 9;
                phase = PH_PLAY; phaseT = 0;
            }
            for (auto& q : pl) { q.vx = q.vz = 0; stepAnim(q, dt); }
            updateBall(dt);
            return;
        }
        case PH_GOAL:
            for (auto& p : pl) stepAnim(p, dt);
            updateBall(dt);
            if (phaseT > 3.2f) {
                fade = 1;
                startKickoff(1 - goalTeam, true);   // saca el que recibió el gol
            }
            return;
        case PH_HALFTIME:
            for (auto& p : pl) { p.vx = p.vz = 0; setAnim(p, 20 + dirIndex(p)); stepAnim(p, dt); }
            updateBall(dt);
            if (phaseT > 2.5f) {
                half = 1; clock = 0;
                tm[0].side = -tm[0].side; tm[1].side = -tm[1].side;
                fade = 1;
                startKickoff(1 - firstKick, true);
                showSign("secondHalf");
            }
            return;
        case PH_END:
            for (auto& p : pl) stepAnim(p, dt);
            updateBall(dt);
            if (phaseT > 4.5f) finished = true;
            return;
        case PH_OUT:
            updateBall(dt);
            for (auto& p : pl) { p.vx *= 0.9f; p.vz *= 0.9f; movePlayer(p, dt); }
            if (phaseT > 0.9f) setupRestart();
            return;
        default: break;
    }
    if (phase == PH_THROWIN || phase == PH_CORNER || phase == PH_GOALKICK) {
        Player& p = pl[taker];
        const int h = tm[p.team].human;
        const float wait = phase == PH_THROWIN ? 1.5f : phase == PH_CORNER ? 2.0f : 1.2f;
        if (h >= 0 && phase != PH_GOALKICK) {
            if (phaseT > 0.3f && (pads[h].xP || pads[h].sP || phaseT > 6.0f)) doRestartKick(true, &pads[h]);
        } else if (phaseT > wait) doRestartKick(false, nullptr);
        for (auto& q : pl) {
            if (&q == &p) { stepAnim(q, dt); continue; }
            if (q.team == p.team && tm[q.team].human >= 0 && q.idx == tm[q.team].sel && h >= 0) { q.vx = q.vz = 0; movePlayer(q, dt); continue; }
            updateAI(q, dt);
            movePlayer(q, dt);
        }
        updateBall(dt);
        return;
    }
    // ---- Juego ----
    for (int t = 0; t < 2; t++) {
        Team& T = tm[t];
        if (T.human < 0) continue;
        // Cambio automático cuando el elegido sale de la pantalla.
        Player& s = pl[t * 11 + T.sel];
        const SDL_FPoint sp = proj(s.x, s.z, 0);
        // Si el rival tiene la pelota, se pasa al compañero que está mucho más cerca de ella.
        if (ball.owner >= 0 && pl[ball.owner].team != t) {
            const int n = nearestTo(t, ball.x, ball.z);
            if (n >= 0 && n != t * 11 + T.sel && len(s.x - ball.x, s.z - ball.z) > len(pl[n].x - ball.x, pl[n].z - ball.z) * 1.6f + 60) T.sel = n - t * 11;
        }
        if (ball.owner != t * 11 + T.sel && (sp.x < camX - 20 || sp.x > camX + g_view.w + 20 || sp.y < camY - 10 || sp.y > camY + 330)) switchPlayer(T, true);
    }
    for (int i = 0; i < 22; i++) {
        Player& p = pl[i];
        const Team& T = tm[p.team];
        if (T.human >= 0 && T.sel == p.idx && !p.gk()) updateHuman(tm[p.team], p, pads[T.human], dt);
        else updateAI(p, dt);
        movePlayer(p, dt);
        if (p.st == ST_GKHOLD) p.stT += 0;   // (el tiempo lo lleva movePlayer)
    }
    updateBall(dt);
    if (phase == PH_PLAY) checkPossession(dt);
}

// ---------------- Dibujo ----------------
void Match::drawWorld() {
    const float vw = g_view.w;
    // Cámara: sigue a la pelota.
    const SDL_FPoint bp = proj(ball.x, ball.z, 0);
    float tx = bp.x - vw * 0.5f, ty = bp.y - 150;
    tx = vw >= 3072 ? (3072 - vw) * 0.5f : clampf(tx, 0, 3072 - vw);
    ty = clampf(ty, 0, 1024 - 300);
    static bool first = true;
    if (first || fade >= 0.99f) { camX = tx; camY = ty; first = false; }
    camX += (tx - camX) * 0.12f; camY += (ty - camY) * 0.12f;
    const float cx = std::floor(camX), cy = std::floor(camY);
    g_view.ox = 0;
    plat::fillScreen({ 20, 70, 20, 255 });
    // Cancha: [pitch2 espejado][pitch1 espejado][pitch1][pitch2].
    plat::Image* p1 = image("assets/images/bg/pitch1.png");
    plat::Image* p2 = image("assets/images/bg/pitch2.png");
    auto piece = [&](plat::Image* im, float x, int w, bool flip) {
        if (im && x + w > cx && x < cx + vw) plat::drawImage(im, SDL_Rect{ 0, 0, w, 1024 }, R(x - cx, -cy, (float)w, 1024), flip);
    };
    piece(p2, 0, 512, true); piece(p1, 512, 1024, true); piece(p1, 1536, 1024, false); piece(p2, 2560, 512, false);
    plat::Image* props = image("assets/images/bg/props.png");
    // Red de atrás de los arcos.
    blit(props, SDL_Rect{ 150, 0, 92, 79 }, 2769 - cx, 373 - cy);
    blit(props, SDL_Rect{ 150, 0, 92, 79 }, 3072 - 2769 - 92 - cx, 373 - cy, true);
    // Sombras.
    plat::Image* sh = image("assets/images/misc/shadows.png");
    for (auto& p : pl) { const SDL_FPoint s = proj(p.x, p.z, 0); blit(sh, SDL_Rect{ 3, 1, 22, 5 }, s.x - 11 - cx, s.y - 3 - cy); }
    { const SDL_FPoint s = proj(ball.x, ball.z, 0); blit(sh, SDL_Rect{ 2, 9, 14, 3 }, s.x - 7 - cx, s.y - 1 - cy); }
    // Marcas de los jugadores manejados.
    plat::Image* various = image("assets/images/misc/various.png");
    for (int t = 0; t < 2; t++) {
        if (tm[t].human < 0 || phase == PH_GOAL || phase == PH_END || phase == PH_HALFTIME) continue;
        const Player& p = pl[t * 11 + tm[t].sel];
        const SDL_FPoint s = proj(p.x, p.z, 0);
        blit(various, SDL_Rect{ tm[t].human == 0 ? 16 : 51, 12, 34, 11 }, s.x - 17 - cx, s.y - 6 - cy);
    }
    // Objetos ordenados por profundidad.
    struct Item { float y; int kind, i; };
    std::vector<Item> items;
    for (int i = 0; i < 22; i++) items.push_back({ proj(pl[i].x, pl[i].z, 0).y, 0, i });
    items.push_back({ proj(ball.x, ball.z, 0).y + 0.5f, 1, 0 });
    items.push_back({ 570, 2, 0 }); items.push_back({ 570, 2, 1 });
    items.push_back({ 150, 3, 0 }); items.push_back({ 150, 3, 1 }); items.push_back({ 870, 3, 2 }); items.push_back({ 870, 3, 3 });
    std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.y < b.y; });
    SpriteSheet& ps = playerSheet();
    SpriteSheet& bs = ballSheet();
    for (const Item& it : items) {
        if (it.kind == 0) {
            const Player& p = pl[it.i];
            auto a = ps.anims.find(p.anim);
            if (a == ps.anims.end() || a->second.frames.empty()) continue;
            const AnimFrame& f = a->second.frames[std::min(p.af, (int)a->second.frames.size() - 1)];
            const SDL_FPoint s = proj(p.x, p.z, p.alt);
            const float k = g_view.k;
            drawSprite(ps, p.img, f.frame, (s.x - cx) * k, (s.y - cy) * k, k, f.flip);
            // J1 / J2 arriba del elegido.
            if (tm[p.team].human >= 0 && tm[p.team].sel == p.idx && phase != PH_GOAL && phase != PH_END)
                blit(various, tm[p.team].human == 0 ? SDL_Rect{ 0, 15, 15, 10 } : SDL_Rect{ 0, 26, 16, 10 }, s.x - 8 - cx, s.y - 56 - cy);
        } else if (it.kind == 1) {
            const SDL_FPoint s = proj(ball.x, ball.z, ball.y);
            const bool moving = len(ball.vx, ball.vz) > 20 || ball.owner >= 0;
            int frame = 0;
            if (moving) {
                auto a = bs.anims.find(ball.y > 6 && ball.owner < 0 ? 10 : 0);
                if (a != bs.anims.end() && !a->second.frames.empty()) frame = a->second.frames[(int)ball.spin % a->second.frames.size()].frame;
            }
            const float k = g_view.k;
            drawSprite(bs, bs.img, frame, (s.x - cx) * k, (s.y - cy) * k, k, false);
        } else if (it.kind == 2) {
            if (it.i == 0) blit(props, SDL_Rect{ 0, 0, 149, 196 }, 2769 - cx, 374 - cy);
            else blit(props, SDL_Rect{ 0, 0, 149, 196 }, 154 - cx, 374 - cy, true);
        } else {
            const float x = it.i % 2 ? FX : -FX, z = it.i < 2 ? -FZ : FZ;
            const SDL_FPoint s = proj(x, z, 0);
            blit(props, SDL_Rect{ 242, 0, 7, 40 }, s.x - 1 - cx, s.y - 39 - cy);
        }
    }
}

void Match::drawHud() {
    g_view.ox = 0;
    const float W = g_view.w;
    plat::Image* various = image("assets/images/misc/various.png");
    // Marcador: barras de los equipos y caja con los goles.
    blit(various, SDL_Rect{ 87, 0, 135, 13 }, 6, 6);
    blit(various, SDL_Rect{ 87, 14, 135, 13 }, 6, 21);
    text(fontSmall(), tm[0].def->name, 12, 9);
    text(fontSmall(), tm[1].def->name, 12, 24);
    blit(various, SDL_Rect{ 87, 28, 76, 28 }, 145, 4);
    const std::string g0 = std::to_string(tm[0].goals), g1 = std::to_string(tm[1].goals);
    textC(fontMedium(), g0, 145 + 20, 11);
    textC(fontMedium(), g1, 145 + 56, 11);
    // Reloj: torta de tiempo y minutos de juego.
    plat::Image* timer = image("assets/images/hud/timer.png");
    const float prog = clampf(clock / std::max(1.0f, halfLen), 0, 1);
    const int fr = std::min(29, (int)(prog * 29.99f));
    blit(timer, SDL_Rect{ (fr % 4) * 16, (fr / 4) * 16, 16, 16 }, W - 106, 6);
    const int gm = (int)(prog * 45) + half * 45, gs = (int)(prog * 45 * 60) % 60;
    char buf[16]; snprintf(buf, sizeof buf, "%02d:%02d", gm, gs);
    text(fontMedium(), buf, W - 86, 6);
    // Minimapa.
    if (plat::Image* mm = image("assets/images/misc/minimap.png")) {
        const float mw = 96, mh = 48, mx = W * 0.5f - mw * 0.5f, my = 300 - mh - 4;
        blitScaled(mm, SDL_Rect{ 0, 0, 128, 64 }, mx, my, mw, mh, 170);
        for (auto& p : pl) {
            const float px = mx + 6 * 0.75f + (p.x + FX) / (2 * FX) * (mw - 12 * 0.75f) - 1.5f;
            const float py = my + 2 + (p.z + FZ) / (2 * FZ) * (mh - 4) - 1.5f;
            blitScaled(various, SDL_Rect{ p.team == 0 ? 0 : 5, 0, 4, 4 }, px, py, 3, 3);
        }
        const float bx = mx + 6 * 0.75f + (ball.x + FX) / (2 * FX) * (mw - 12 * 0.75f) - 1.5f;
        const float by = my + 2 + (ball.z + FZ) / (2 * FZ) * (mh - 4) - 1.5f;
        blitScaled(various, SDL_Rect{ 10, 0, 4, 4 }, bx, by, 3, 3);
    }
    // Carga del tiro.
    for (int t = 0; t < 2; t++)
        if (tm[t].human >= 0 && tm[t].chargeS >= 0) {
            const Player& p = pl[t * 11 + tm[t].sel];
            const SDL_FPoint s = proj(p.x, p.z, 0);
            const float f = clampf(tm[t].chargeS / 0.6f, 0, 1);
            fillRect(s.x - camX - 12, s.y - camY + 6, 24, 4, { 0, 0, 0, 180 });
            fillRect(s.x - camX - 11, s.y - camY + 7, 22 * f, 2, { (Uint8)(255), (Uint8)(220 - 180 * f), 40, 255 });
        }
    // Carteles del original (entran deslizándose).
    if (sign.t >= 0) {
        std::string path = "assets/lang/images/hud/signs/" + sign.img + ".png";
        if (plat::Image* s = image(path)) {
            const bool big = sign.img == "goal";
            const float t = sign.t;
            float x = W * 0.5f - 200;
            if (t < 0.3f) x += (1 - t / 0.3f) * (W * 0.5f + 200);
            else if (t > 1.9f) x -= (t - 1.9f) / 0.3f * (W * 0.5f + 200);
            blit(s, SDL_Rect{ 56, 0, 400, big ? 128 : 64 }, x, big ? 80 : 110);
        }
    }
    // Banner con el autor del gol.
    if (bannerT > 0.8f && lastScorer >= 0) {
        plat::Image* b = image("assets/images/misc/goalNameBanner.png");
        const float y = 214;
        blitScaled(b, SDL_Rect{ 0, 0, 512, 64 }, W * 0.5f - 200, y, 400, 50);
        const Player& p = pl[lastScorer];
        textC(fontMedium(), p.def->name, W * 0.5f, y + 10);
        textC(fontSmall(), tm[p.team].def->name, W * 0.5f, y + 30, 1, { 255, 230, 120, 255 });
    }
    if (phase == PH_END && phaseT > 1.5f) {
        const char* key = tm[0].goals > tm[1].goals ? "_win" : tm[0].goals < tm[1].goals ? "_fail" : "_draw";
        const char* mode = setup.cup ? "calcarCup" : setup.mode == MODE_1PvsCPU ? "1PvsCPU" : setup.mode == MODE_1Pvs2P ? "1Pvs2P" : "CPUvsCPU";
        textC(fontBig(), text(std::string(mode) + key), W * 0.5f, 190);
    }
    if (fade > 0) fillRect(0, 0, W, 300, { 0, 0, 0, (Uint8)(fade * 255) });
}

void Match::drawPause() {
    g_view.ox = (g_view.w - 400) * 0.5f;
    fillRect(-g_view.ox, 0, g_view.w, 300, { 0, 0, 0, 120 });
    plat::Image* bg = image("assets/images/pause/background.png");
    blitScaled(bg, SDL_Rect{ 0, 0, 401, 301 }, 0, 0, 400, 300, 235);
    std::vector<MenuItem> items;
    if (!pauseConfirm) items = { { text("pause_continue"), "" }, { "Opciones", "" }, { text("pause_exit"), "" } };
    else items = { { text("pause_exit_no"), "" }, { text("pause_exit_yes"), "" } };
    menuList(items, pauseSel, 120, nullptr, true);
}

void Match::updatePause() {
    std::vector<MenuItem> items(pauseConfirm ? 2 : 3);
    bool cancel = false;
    const int r = menuList(items, pauseSel, 120, &cancel, false);
    if (cancel || plat::pressed(plat::BTN_START)) {
        if (pauseConfirm) { pauseConfirm = false; pauseSel = 2; }
        else paused = false;
        return;
    }
    if (r < 0) return;
    if (!pauseConfirm) {
        if (r == 0) paused = false;
        else if (r == 1) {
            // Foto del partido sin el cartel de pausa para el fondo de las opciones.
            plat::beginFrame();
            beginView();
            drawWorld();
            drawHud();
            plat::captureBackdrop();
            vc::runOptionsMenu();
            plat::clearBackdrop();
            plat::setTouchOverlay(true);
            plat::setTouchShoot(true);
        } else { pauseConfirm = true; pauseSel = 0; }
    } else {
        if (r == 1) quit = true;
        else { pauseConfirm = false; pauseSel = 2; }
    }
}

void Match::draw() {
    drawWorld();
    drawHud();
    if (paused) drawPause();
}

MatchResult Match::run() {
    g_menuButtons = false;   // en el partido están los controles táctiles
    plat::setTouchOverlay(true);
    plat::setTouchShoot(true);
    plat::playMusic("assets/audio/music/tribunaNormal.ogg");
    loop([&](float dt) {
        if (quit || finished) return false;
        if (paused) { plat::setTouchOverlay(false); updatePause(); if (!paused) plat::setTouchOverlay(true); return !quit; }
        if (plat::pressed(plat::BTN_START) && phase != PH_END) { paused = true; pauseSel = 0; pauseConfirm = false; click(); return true; }
        readPads();
        float sdt = dt * SPEEDS[setup.speed & 3], rdt = dt;
#ifdef HOST
        // Pruebas: GARRA_FAST=n corre el partido n veces más rápido (en pasos chicos).
        static const int fast = getenv("GARRA_FAST") ? atoi(getenv("GARRA_FAST")) : 1;
        for (int k = 1; k < fast; k++) { readPads(); update(sdt, rdt); if (finished) return false; }
#endif
        update(sdt, rdt);
        return true;
    }, [&] { draw(); });
    plat::setTouchOverlay(false);
    g_menuButtons = true;
    plat::stopMusic();
    MatchResult r;
    r.goals[0] = tm[0].goals; r.goals[1] = tm[1].goals; r.quit = quit || plat::quitRequested();
    return r;
}

}  // namespace

MatchResult playMatch(const MatchSetup& s) {
    srand(plat::ticksMs());
    Match m(s);
    return m.run();
}

}
