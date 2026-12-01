#pragma once
// Recursos del Garra Fútbol original: textos (con los códigos de acento del juego), fuentes de mapa de bits,
// menú (menu.xml), equipos (teams.xml), colores (colors.xml) y la hoja de sprites del jugador/pelota
// (Jugador.xml + Jugador.fgt), con los colores de cada equipo pintados de verdad sobre la imagen.
#include "../platform.h"
#include <map>
#include <string>
#include <vector>

namespace garra {

// Pantalla lógica del original (las imágenes del menú y del HUD están hechas para 400x300).
constexpr float VIEW_H = 300.0f;

// ---- Textos ----
// El original escribe "\a" = á, "\e" = é, "\i" = í, "\o" = ó, "\u" = ú, "\m" = ñ, "\!" = ¡, "\?" = ¿,
// "\n" = salto de línea y "\C" = ícono de pelota. Se pasan a un texto interno donde cada carácter especial
// es un byte de 0x80 en adelante (índice en la 4ª fila de la fuente).
std::string decodeText(const std::string& s);
const std::string& text(const std::string& key);   // texts.xml

// ---- Fuentes de mapa de bits (32 columnas: '!'..'@', 'A'..'`', 'a'.., y ñáéíóú¡¿º pelota) ----
struct BitmapFont {
    plat::Image* img = nullptr;
    int cw = 8, ch = 8;          // tamaño de cada celda
    int widths[128] = {};        // ancho real de cada carácter (para espaciar)
    int space = 4;
    bool load(const std::string& file, int cellW, int cellH);
    float width(const std::string& s, float scale = 1) const;
    void draw(const std::string& s, float x, float y, float scale = 1, SDL_Color tint = { 255, 255, 255, 255 }) const;
    void drawCentered(const std::string& s, float cx, float y, float scale = 1, SDL_Color tint = { 255, 255, 255, 255 }) const;
};
BitmapFont& fontSmall();
BitmapFont& fontSmallOn();
BitmapFont& fontSmallOff();
BitmapFont& fontMedium();
BitmapFont& fontBig();

// ---- Imágenes del juego (con caché) ----
plat::Image* image(const std::string& name);

// ---- Sonidos ----
Mix_Chunk* sound(const std::string& name);
void playSfx(const std::string& name);

// ---- Menú (menu.xml) ----
struct MenuOption {
    std::string text, info, link, action, condFlag, sublink;
};
struct MenuPage {
    std::string name, cancel;
    std::vector<MenuOption> options;
};
const MenuPage* menuPage(const std::string& name);

// ---- Colores (colors.xml): pares c1 (sombra) / c2 (luz) ----
struct ColorPair { SDL_Color c1, c2; };
const ColorPair* colorOf(const std::string& group, const std::string& name);   // group: hair, skin, eyes, basic

// ---- Equipos (teams.xml) ----
struct PlayerDef {
    std::string name, hair, skin, eyes;
    float skill = 1, speed = 1, marking = 1, drivingFail = 1, block = 1, power = 1, inaccuracy = 2;
};
struct TeamDef {
    std::string id, name, shortName, formation, info, advantages, disadvantages;
    std::string tshirt, shorts, socks, gkTshirt, gkShort, gkSocks, gkGloves;
    int category = 1, captain = 10, offense = 1, middle = 1, defense = 1, goalKeeper = 1;
    PlayerDef players[11];
};
const std::vector<TeamDef>& teams();
int teamIndex(const std::string& id);

// Posiciones de las formaciones del original (FormationsManager): 10 jugadores de campo, x = de la línea
// propia (0) hacia el arco rival (1), y = de la banda de arriba (0) a la de abajo (1).
const std::vector<SDL_FPoint>& formation(const std::string& name);

// ---- Hoja de sprites + animaciones (.xml + .fgt) ----
struct SpriteFrame { SDL_Rect src; int regx, regy; };
struct AnimFrame { int frame; int ticks; bool flip; };
struct Anim { std::vector<AnimFrame> frames; int loop = 1; };
struct SpriteSheet {
    std::vector<SpriteFrame> frames;
    std::map<std::pair<int, int>, int> byGroup;   // (grupo, índice) del .fgt -> frame
    std::map<int, Anim> anims;                    // id de animación del .fgt
    std::vector<uint8_t> rgba; int w = 0, h = 0;  // píxeles originales (para pintar equipos)
    plat::Image* img = nullptr;
    bool load(const std::string& base);           // "assets/images/characters/Jugador"
};
SpriteSheet& playerSheet();
SpriteSheet& ballSheet();
// Imagen del jugador con los colores pedidos (pelo, piel, ojos, camiseta, short, medias, guantes).
plat::Image* coloredPlayer(const std::string& hair, const std::string& skin, const std::string& eyes,
                           const std::string& tshirt, const std::string& shorts, const std::string& socks,
                           const std::string& gloves);
void drawSprite(const SpriteSheet& sh, plat::Image* img, int frame, float x, float y, float scale, bool flip, uint8_t alpha = 255);

}
