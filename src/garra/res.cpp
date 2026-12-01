#include "res.h"
#include <SDL_image.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace garra {

// ---------------- XML tolerante ----------------
// Los .xml del original no son XML válido (valores sin comillas: link = calcarCup), así que se leen a mano.
struct XNode {
    std::string name;
    std::vector<std::pair<std::string, std::string>> attrs;
    std::vector<XNode> kids;
    const std::string* attr(const char* k) const {
        for (auto& a : attrs) if (a.first == k) return &a.second;
        return nullptr;
    }
    std::string get(const char* k, const char* def = "") const { auto* a = attr(k); return a ? *a : def; }
    float num(const char* k, float def = 0) const { auto* a = attr(k); return a && !a->empty() ? (float)atof(a->c_str()) : def; }
    const XNode* kid(const char* n) const { for (auto& c : kids) if (c.name == n) return &c; return nullptr; }
};

static XNode parseXml(const std::vector<uint8_t>& d) {
    XNode root; root.name = "#root";
    std::vector<XNode*> stack{ &root };
    size_t i = 0, n = d.size();
    auto isSp = [](uint8_t c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
    while (i < n) {
        if (d[i] != '<') { i++; continue; }
        if (i + 3 < n && d[i + 1] == '!' && d[i + 2] == '-' && d[i + 3] == '-') {
            const char* e = strstr((const char*)d.data() + i, "-->");
            i = e ? (size_t)(e - (const char*)d.data()) + 3 : n;
            continue;
        }
        if (i + 1 < n && (d[i + 1] == '?' || d[i + 1] == '!')) { while (i < n && d[i] != '>') i++; i++; continue; }
        if (i + 1 < n && d[i + 1] == '/') {   // cierre
            while (i < n && d[i] != '>') i++;
            i++;
            if (stack.size() > 1) stack.pop_back();
            continue;
        }
        i++;
        XNode node;
        while (i < n && !isSp(d[i]) && d[i] != '>' && d[i] != '/') node.name += (char)d[i++];
        bool selfClose = false;
        while (i < n) {
            while (i < n && isSp(d[i])) i++;
            if (i >= n) break;
            if (d[i] == '>') { i++; break; }
            if (d[i] == '/') { selfClose = true; i++; continue; }
            std::string k, v;
            while (i < n && !isSp(d[i]) && d[i] != '=' && d[i] != '>' && d[i] != '/') k += (char)d[i++];
            while (i < n && isSp(d[i])) i++;
            if (i < n && d[i] == '=') {
                i++;
                while (i < n && isSp(d[i])) i++;
                if (i < n && (d[i] == '"' || d[i] == '\'')) {
                    const uint8_t q = d[i++];
                    while (i < n && d[i] != q) v += (char)d[i++];
                    i++;
                } else {
                    while (i < n && !isSp(d[i]) && d[i] != '>' && !(d[i] == '/' && i + 1 < n && d[i + 1] == '>')) v += (char)d[i++];
                }
            }
            if (!k.empty()) node.attrs.push_back({ k, v });
        }
        stack.back()->kids.push_back(std::move(node));
        if (!selfClose) stack.push_back(&stack.back()->kids.back());
    }
    return root;
}

static XNode loadXml(const std::string& name) { return parseXml(plat::assetRead(name)); }

// ---------------- Textos ----------------
std::string decodeText(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
        const unsigned char c = (unsigned char)s[i];
        if (c == '\\' && i + 1 < s.size()) {
            const char e = s[++i];
            switch (e) {
                case 'm': o += (char)0x80; break;
                case 'a': o += (char)0x81; break;
                case 'e': o += (char)0x82; break;
                case 'i': o += (char)0x83; break;
                case 'o': o += (char)0x84; break;
                case 'u': o += (char)0x85; break;
                case '!': o += (char)0x86; break;
                case '?': o += (char)0x87; break;
                case 'C': o += (char)0x89; break;
                case 'n': o += '\n'; break;
                default: o += (char)0x87; break;   // "\¡" mal escrito en el original: signo de pregunta abierto
            }
            continue;
        }
        // UTF-8 (textos del port) y Latin-1 (bytes sueltos del original).
        unsigned cp = c;
        if (c >= 0xC0 && i + 1 < s.size() && ((unsigned char)s[i + 1] & 0xC0) == 0x80) {
            cp = ((c & 0x1F) << 6) | ((unsigned char)s[i + 1] & 0x3F);
            i++;
            if (c >= 0xE0 && i + 1 < s.size()) { cp = ((cp & 0x3F) << 6) | ((unsigned char)s[i + 1] & 0x3F); i++; }
        }
        switch (cp) {
            case 0xF1: case 0xD1: o += (char)0x80; break;
            case 0xE1: o += (char)0x81; break;
            case 0xE9: o += (char)0x82; break;
            case 0xED: o += (char)0x83; break;
            case 0xF3: o += (char)0x84; break;
            case 0xFA: case 0xFC: o += (char)0x85; break;
            case 0xA1: o += (char)0x86; break;
            case 0xBF: o += (char)0x87; break;
            case 0xBA: case 0xB0: o += (char)0x88; break;
            case 0xC1: o += 'A'; break;
            case 0xC9: o += 'E'; break;
            case 0xCD: o += 'I'; break;
            case 0xD3: o += 'O'; break;
            case 0xDA: case 0xDC: o += 'U'; break;
            default: o += cp < 0x80 ? (char)cp : '?'; break;
        }
    }
    return o;
}

const std::string& text(const std::string& key) {
    static std::map<std::string, std::string> m;
    if (m.empty()) {
        XNode x = loadXml("assets/data/texts.xml");
        if (auto* d = x.kid("data")) if (auto* t = d->kid("texts"))
            for (auto& k : t->kids) m[k.get("key")] = decodeText(k.get("text"));
        m["#"] = "";
    }
    auto it = m.find(key);
    if (it != m.end()) return it->second;
    static std::string tmp; tmp = key; return tmp;
}

// ---------------- Imágenes y sonidos ----------------
plat::Image* image(const std::string& name) {
    static std::map<std::string, plat::Image*> cache;
    auto it = cache.find(name);
    if (it != cache.end()) return it->second;
    plat::Image* i = plat::loadImage(name);
    cache[name] = i;
    return i;
}

Mix_Chunk* sound(const std::string& name) { return plat::loadSound("assets/audio/fx/" + name + ".ogg"); }
void playSfx(const std::string& name) { if (Mix_Chunk* c = sound(name)) plat::playSound(c); }

static bool decodePng(const std::string& name, std::vector<uint8_t>& out, int& w, int& h) {
    auto d = plat::assetRead(name);
    if (d.empty()) return false;
    SDL_Surface* s = IMG_Load_RW(SDL_RWFromConstMem(d.data(), (int)d.size()), 1);
    if (!s) return false;
    SDL_Surface* c = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_RGBA32, 0);
    SDL_FreeSurface(s);
    if (!c) return false;
    w = c->w; h = c->h;
    out.resize((size_t)w * h * 4);
    for (int y = 0; y < h; y++) memcpy(out.data() + (size_t)y * w * 4, (uint8_t*)c->pixels + y * c->pitch, (size_t)w * 4);
    SDL_FreeSurface(c);
    return true;
}

// ---------------- Fuentes ----------------
bool BitmapFont::load(const std::string& file, int cellW, int cellH) {
    cw = cellW; ch = cellH; space = std::max(3, cellW / 2);
    std::vector<uint8_t> px; int w = 0, h = 0;
    if (!decodePng(file, px, w, h)) return false;
    img = plat::imageFromRGBA(w, h, px.data());
    for (int g = 0; g < 128; g++) {
        const int gx = (g % 32) * cw, gy = (g / 32) * ch;
        int maxx = -1;
        for (int y = gy; y < gy + ch && y < h; y++)
            for (int x = gx; x < gx + cw && x < w; x++)
                if (px[((size_t)y * w + x) * 4 + 3] > 0) maxx = std::max(maxx, x - gx);
        widths[g] = maxx + 1;
    }
    return img != nullptr;
}

// Índice de la letra en la grilla (0-127) o -1 si es espacio.
static int glyphIndex(unsigned char c) {
    if (c >= 0x80 && c <= 0x89) return 96 + (c - 0x80);
    if (c >= 33 && c <= 128) return c - 33;
    return -1;
}

float BitmapFont::width(const std::string& s, float scale) const {
    float w = 0, best = 0;
    for (unsigned char c : s) {
        if (c == '\n') { best = std::max(best, w); w = 0; continue; }
        const int g = glyphIndex(c);
        w += (g < 0 || widths[g] <= 0 ? space : widths[g]) + (g >= 0 ? 0 : 0);
    }
    return std::max(best, w) * scale;
}

void BitmapFont::draw(const std::string& s, float x, float y, float scale, SDL_Color tint) const {
    if (!img) return;
    plat::setDrawTint(tint);
    float cx = x;
    for (unsigned char c : s) {
        if (c == '\n') { cx = x; y += ch * scale; continue; }
        const int g = glyphIndex(c);
        if (g < 0 || widths[g] <= 0) { cx += space * scale; continue; }
        const SDL_Rect src = { (g % 32) * cw, (g / 32) * ch, widths[g], ch };
        plat::drawImage(img, src, SDL_FRect{ cx, y, widths[g] * scale, ch * scale });
        cx += widths[g] * scale;
    }
    plat::setDrawTint({ 255, 255, 255, 255 });
}

void BitmapFont::drawCentered(const std::string& s, float cx, float y, float scale, SDL_Color tint) const {
    size_t a = 0;
    while (a <= s.size()) {
        size_t b = s.find('\n', a);
        if (b == std::string::npos) b = s.size();
        const std::string line = s.substr(a, b - a);
        draw(line, cx - width(line, scale) * 0.5f, y, scale, tint);
        y += ch * scale;
        a = b + 1;
    }
}

static BitmapFont& lazyFont(BitmapFont& f, const char* file, int c) {
    if (!f.img) f.load(std::string("assets/lang/images/fonts/") + file, c, c);
    return f;
}
BitmapFont& fontSmall() { static BitmapFont f; return lazyFont(f, "smallFont.png", 8); }
BitmapFont& fontSmallOn() { static BitmapFont f; return lazyFont(f, "smallFontEnabled.png", 8); }
BitmapFont& fontSmallOff() { static BitmapFont f; return lazyFont(f, "smallFontDisabled.png", 8); }
BitmapFont& fontMedium() { static BitmapFont f; return lazyFont(f, "mediumFont.png", 16); }
BitmapFont& fontBig() { static BitmapFont f; return lazyFont(f, "bigFont.png", 32); }

// ---------------- Menú ----------------
const MenuPage* menuPage(const std::string& name) {
    static std::map<std::string, MenuPage> pages;
    if (pages.empty()) {
        XNode x = loadXml("assets/data/menu.xml");
        const XNode* def = x.kid("data") ? x.kid("data")->kid("menuDefinition") : nullptr;
        if (!def) return nullptr;
        // Las páginas están anidadas solo por sangría: se recorren todas en profundidad.
        // "option0", "option1"... son opciones; "options" es una página.
        auto isOption = [](const std::string& n) { return n.size() > 6 && n.compare(0, 6, "option") == 0 && isdigit((unsigned char)n[6]); };
        std::vector<const XNode*> todo{ def };
        while (!todo.empty()) {
            const XNode* n = todo.back(); todo.pop_back();
            for (auto& k : n->kids) {
                if (isOption(k.name)) continue;
                MenuPage p; p.name = k.name; p.cancel = decodeText(k.get("cancel"));
                for (auto& o : k.kids)
                    if (isOption(o.name))
                        p.options.push_back({ decodeText(o.get("textKey")), decodeText(o.get("info")), o.get("link"), o.get("action"),
                                              o.get("condFlag"), o.get("sublink") });
                pages[k.name] = p;
                todo.push_back(&k);
            }
        }
    }
    auto it = pages.find(name);
    return it == pages.end() ? nullptr : &it->second;
}

// ---------------- Colores ----------------
static SDL_Color hexColor(const std::string& h) {
    const unsigned v = (unsigned)strtoul(h.c_str(), nullptr, 16);
    return SDL_Color{ (Uint8)(v >> 16), (Uint8)(v >> 8), (Uint8)v, 255 };
}
static std::map<std::string, std::map<std::string, ColorPair>>& colorTable() {
    static std::map<std::string, std::map<std::string, ColorPair>> t;
    if (t.empty()) {
        XNode x = loadXml("assets/data/colors.xml");
        const XNode* c = x.kid("data") ? x.kid("data")->kid("colors") : nullptr;
        if (!c) return t;
        const std::pair<const char*, const char*> groups[] = { { "originalColors", "original" }, { "hairColors", "hair" }, { "skinColors", "skin" },
                                                              { "eyeColors", "eyes" }, { "basicColors", "basic" } };
        for (auto& g : groups)
            if (const XNode* n = c->kid(g.first))
                for (auto& k : n->kids) t[g.second][k.name] = { hexColor(k.get("c1")), hexColor(k.get("c2")) };
    }
    return t;
}
const ColorPair* colorOf(const std::string& group, const std::string& name) {
    auto& t = colorTable();
    auto g = t.find(group);
    if (g == t.end()) return nullptr;
    auto it = g->second.find(name);
    return it == g->second.end() ? nullptr : &it->second;
}

// ---------------- Equipos ----------------
const std::vector<TeamDef>& teams() {
    static std::vector<TeamDef> v;
    if (v.empty()) {
        XNode x = loadXml("assets/data/teams.xml");
        const XNode* t = x.kid("data") ? x.kid("data")->kid("teams") : nullptr;
        if (!t) return v;
        for (auto& n : t->kids) {
            TeamDef d;
            d.id = n.name; d.name = decodeText(n.get("name")); d.shortName = n.get("shortName");
            d.formation = n.get("formation", "442");
            d.info = decodeText(n.get("info")); d.advantages = decodeText(n.get("advantages")); d.disadvantages = decodeText(n.get("disadvantages"));
            d.tshirt = n.get("tshirt"); d.shorts = n.get("short"); d.socks = n.get("socks");
            d.gkTshirt = n.get("goalKeeperTshirt"); d.gkShort = n.get("goalKeeperShort"); d.gkSocks = n.get("goalKeeperSocks"); d.gkGloves = n.get("goalKeeperGloves");
            d.category = (int)n.num("category", 1); d.captain = (int)n.num("captain", 10);
            d.offense = (int)n.num("offense", 1); d.middle = (int)n.num("middle", 1); d.defense = (int)n.num("defense", 1); d.goalKeeper = (int)n.num("goalKeeper", 1);
            if (const XNode* ps = n.kid("players"))
                for (int i = 0; i < 11; i++)
                    if (const XNode* p = ps->kid(("Number" + std::to_string(i + 1)).c_str())) {
                        PlayerDef& q = d.players[i];
                        q.name = decodeText(p->get("name")); q.hair = p->get("hair"); q.skin = p->get("skin"); q.eyes = p->get("eyes");
                        q.skill = p->num("skill", 1); q.speed = p->num("speed", 1); q.marking = p->num("marking", 1);
                        q.drivingFail = p->num("drivingFail", 1); q.block = p->num("block", 1); q.power = p->num("power", 1); q.inaccuracy = p->num("inaccuracy", 2);
                    }
            v.push_back(d);
        }
        // El original los ordena por la letra del identificador (A_ = mejores ... O_ = peores).
        std::sort(v.begin(), v.end(), [](const TeamDef& a, const TeamDef& b) { return a.id < b.id; });
    }
    return v;
}
int teamIndex(const std::string& id) {
    auto& t = teams();
    for (size_t i = 0; i < t.size(); i++) if (t[i].id == id) return (int)i;
    return -1;
}

const std::vector<SDL_FPoint>& formation(const std::string& name) {
    static const std::vector<SDL_FPoint> f442 = { { 0.27f, 0.2f }, { 0.27f, 0.8f }, { 0.25f, 0.4f }, { 0.25f, 0.6f }, { 0.47f, 0.2f },
                                                  { 0.47f, 0.8f }, { 0.45f, 0.6f }, { 0.7f, 0.75f }, { 0.45f, 0.4f }, { 0.7f, 0.25f } };
    static const std::vector<SDL_FPoint> f433 = { { 0.27f, 0.2f }, { 0.27f, 0.8f }, { 0.25f, 0.4f }, { 0.25f, 0.6f }, { 0.47f, 0.25f },
                                                  { 0.7f, 0.8f }, { 0.47f, 0.75f }, { 0.7f, 0.5f }, { 0.45f, 0.5f }, { 0.7f, 0.2f } };
    static const std::vector<SDL_FPoint> f352 = { { 0.27f, 0.2f }, { 0.27f, 0.8f }, { 0.25f, 0.5f }, { 0.45f, 0.375f }, { 0.47f, 0.2f },
                                                  { 0.45f, 0.625f }, { 0.47f, 0.8f }, { 0.7f, 0.75f }, { 0.47f, 0.5f }, { 0.7f, 0.25f } };
    if (name == "433") return f433;
    if (name == "352") return f352;
    return f442;
}

// ---------------- Hojas de sprites ----------------
static int attrInt(const std::string& line, const char* key) {
    const std::string k = std::string(" ") + key + "=\"";
    const size_t p = line.find(k);
    return p == std::string::npos ? 0 : atoi(line.c_str() + p + k.size());
}

bool SpriteSheet::load(const std::string& base) {
    if (!decodePng(base + ".png", rgba, w, h)) return false;
    img = plat::imageFromRGBA(w, h, rgba.data());
    // Atlas: <frame ... name="jugador#G_III.png" w= h= x= y=/>
    std::map<std::pair<int, int>, SDL_Rect> rects;
    {
        auto d = plat::assetRead(base + ".xml");
        std::string s(d.begin(), d.end());
        size_t p = 0;
        while ((p = s.find("<frame ", p)) != std::string::npos) {
            const size_t e = s.find('>', p);
            const std::string line = " " + s.substr(p + 7, e - p - 7);
            p = e;
            const size_t hash = line.find('#');
            if (hash == std::string::npos) continue;
            const int g = atoi(line.c_str() + hash + 1);
            const size_t us = line.find('_', hash);
            const int idx = us == std::string::npos ? 0 : atoi(line.c_str() + us + 1);
            rects[{ g, idx }] = SDL_Rect{ attrInt(line, "x"), attrInt(line, "y"), attrInt(line, "w"), attrInt(line, "h") };
        }
    }
    // Animaciones (.fgt): addImage fija el punto de apoyo de cada imagen; addFrame/addAnim arman las animaciones.
    auto d = plat::assetRead(base + ".fgt");
    std::string s(d.begin(), d.end());
    size_t a = 0;
    std::vector<AnimFrame> pending;
    while (a < s.size()) {
        size_t b = s.find('\n', a);
        if (b == std::string::npos) b = s.size();
        std::string line = s.substr(a, b - a);
        a = b + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        int v[6] = {};
        if (line.compare(0, 9, "addImage:") == 0) {
            sscanf(line.c_str() + 9, "%d,%d,%d,%d", &v[0], &v[1], &v[2], &v[3]);
            auto r = rects.find({ v[0], v[1] });
            if (r == rects.end()) continue;
            byGroup[{ v[0], v[1] }] = (int)frames.size();
            frames.push_back({ r->second, v[2], v[3] });
        } else if (line.compare(0, 9, "addFrame:") == 0) {
            sscanf(line.c_str() + 9, "%d,%d,%d,%d,%d", &v[0], &v[1], &v[2], &v[3], &v[4]);
            auto f = byGroup.find({ v[0], v[1] });
            const bool flip = line.find(",H") != std::string::npos;
            if (f != byGroup.end()) pending.push_back({ f->second, std::max(1, v[4]), flip });
        } else if (line.compare(0, 8, "addAnim:") == 0) {
            sscanf(line.c_str() + 8, "%d,%d", &v[0], &v[1]);
            anims[v[0]] = Anim{ pending, v[1] };
            pending.clear();
        }
    }
    return img != nullptr;
}

SpriteSheet& playerSheet() { static SpriteSheet s; if (!s.img) s.load("assets/images/characters/Jugador"); return s; }
SpriteSheet& ballSheet() { static SpriteSheet s; if (!s.img) s.load("assets/images/characters/Pelota"); return s; }

plat::Image* coloredPlayer(const std::string& hair, const std::string& skin, const std::string& eyes, const std::string& tshirt,
                           const std::string& shorts, const std::string& socks, const std::string& gloves) {
    static std::map<std::string, plat::Image*> cache;
    const std::string key = hair + "|" + skin + "|" + eyes + "|" + tshirt + "|" + shorts + "|" + socks + "|" + gloves;
    auto it = cache.find(key);
    if (it != cache.end()) return it->second;
    SpriteSheet& sh = playerSheet();
    if (sh.rgba.empty()) return sh.img;
    struct Swap { const char* orig; const char* group; const std::string* name; };
    const Swap swaps[] = { { "hair", "hair", &hair }, { "skin", "skin", &skin }, { "eyes", "eyes", &eyes }, { "tShirt", "basic", &tshirt },
                           { "short", "basic", &shorts }, { "tights", "basic", &socks }, { "gloves", "basic", &gloves } };
    std::vector<std::pair<uint32_t, uint32_t>> map;
    auto pack = [](SDL_Color c) { return (uint32_t)c.r << 16 | (uint32_t)c.g << 8 | c.b; };
    for (auto& s : swaps) {
        const ColorPair* o = colorOf("original", s.orig);
        // Sin guantes (jugadores de campo): las manos van del color de la piel.
        const ColorPair* n = s.name == &gloves && gloves.empty() ? colorOf("skin", skin) : colorOf(s.group, *s.name);
        if (!o || !n) continue;
        map.push_back({ pack(o->c1), pack(n->c1) });
        map.push_back({ pack(o->c2), pack(n->c2) });
    }
    std::vector<uint8_t> px = sh.rgba;
    for (size_t i = 0; i < px.size(); i += 4) {
        if (!px[i + 3]) continue;
        const uint32_t c = (uint32_t)px[i] << 16 | (uint32_t)px[i + 1] << 8 | px[i + 2];
        for (auto& m : map)
            if (m.first == c) { px[i] = (uint8_t)(m.second >> 16); px[i + 1] = (uint8_t)(m.second >> 8); px[i + 2] = (uint8_t)m.second; break; }
    }
    plat::Image* img = plat::imageFromRGBA(sh.w, sh.h, px.data());
    cache[key] = img;
    return img;
}

void drawSprite(const SpriteSheet& sh, plat::Image* img, int frame, float x, float y, float scale, bool flip, uint8_t alpha) {
    if (!img || frame < 0 || frame >= (int)sh.frames.size()) return;
    const SpriteFrame& f = sh.frames[frame];
    const float ox = flip ? f.src.w - f.regx : f.regx;
    plat::drawImage(img, f.src, SDL_FRect{ x - ox * scale, y - f.regy * scale, f.src.w * scale, f.src.h * scale }, flip, alpha);
}

}
