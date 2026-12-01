#pragma once
// Pantalla del juego: todo se dibuja en unidades del original (400x300) escaladas a la altura de la
// pantalla. Con "Estirar pantalla" se usa la caja 4:3 estirada a todo el marco; si no, la pantalla
// ancha muestra más cancha / más fondo a los costados, sin deformar nada.
#include "res.h"
#include <algorithm>
#include <string>
#include <vector>

namespace garra {

struct View {
    float k = 1.28f;      // píxeles lógicos por unidad del original
    float w = 400;        // ancho visible en unidades del original
    float ox = 0;         // corrimiento para centrar una composición de 400 de ancho
};
extern View g_view;

void beginView();     // al comenzar cada cuadro
SDL_FRect R(float x, float y, float w, float h);     // rectángulo en unidades del original -> lógico
void blit(plat::Image* img, SDL_Rect src, float x, float y, bool flip = false, uint8_t alpha = 255, float scale = 1);
void blitScaled(plat::Image* img, SDL_Rect src, float x, float y, float w, float h, uint8_t alpha = 255);
void fillRect(float x, float y, float w, float h, SDL_Color c);
void text(BitmapFont& f, const std::string& s, float x, float y, float scale = 1, SDL_Color c = { 255, 255, 255, 255 });
void textC(BitmapFont& f, const std::string& s, float cx, float y, float scale = 1, SDL_Color c = { 255, 255, 255, 255 });
float textW(BitmapFont& f, const std::string& s, float scale = 1);

// Fondo azul del menú del original (backPattern) que se desplaza despacio.
void drawBackPattern(float t, bool red = false);   // red: fondo rojo del original (elegir rival)
void drawTitleLogo(float cx, float y, float w);

// Toques/clic: se detectan en coordenadas del original.
struct Touch {
    bool down = false, wasDown = false, tapped = false;
    bool acceptTap = false, backTap = false;   // botones táctiles "Aceptar" y "Atrás" de los menús
    float x = 0, y = 0, sx = 0, sy = 0, tx = 0, ty = 0, maxMove = 0;
    void poll();
    bool tapIn(float rx, float ry, float rw, float rh) const { return tapped && tx >= rx && tx < rx + rw && ty >= ry && ty < ry + rh; }
    bool hoverIn(float rx, float ry, float rw, float rh) const;
    bool pressIn(float rx, float ry, float rw, float rh) const { return down && sx >= rx && sx < rx + rw && sy >= ry && sy < ry + rh; }
};
extern Touch g_touch;

// Botones táctiles de los menús (abajo a los costados, con la estética de las teclas del juego).
extern bool g_menuButtons;
void drawMenuButtons();
// Aceptar / volver: teclado, mando o los botones táctiles.
bool accept();
bool goBack();

// Lista de opciones con la barra de selección del original y el panel de información abajo.
struct MenuItem {
    std::string label, info;
    bool enabled = true;
    std::string value;    // texto a la derecha (opcional)
};
// Dibuja y maneja una lista; devuelve el índice aceptado o -1; *cancel = true si se volvió.
int menuList(const std::vector<MenuItem>& items, int& sel, float y0, bool* cancel, bool draw);
void drawInfoPanel(const std::string& info);

// Bucle simple a 60 Hz: update() devuelve false para terminar.
template <class U, class D> void loop(U update, D draw) {
    const float STEP = 1.0f / 60.0f;
    float acc = 0;
    uint32_t last = plat::ticksMs();
    bool run = true;
    while (run && !plat::quitRequested()) {
        const uint32_t now = plat::ticksMs();
        acc = std::min(0.25f, acc + (now - last) / 1000.0f); last = now;
        while (acc >= STEP && run) { acc -= STEP; plat::inputPoll(); g_touch.poll(); run = update(STEP); }
        if (!run) break;
        plat::beginFrame();
        beginView();
        draw();
        drawMenuButtons();
        plat::endFrame();
    }
}

void click();      // menuSelect
void moveSound();  // menuMove

}
