#pragma once
#include <cstdint>

namespace vc {

// Ajustes: los mismos que el XA y la colección del Vascolet, más las opciones del partido del original.
struct Settings {
    // Sonido (0-100)
    int music = 80, sfx = 80;
    // Gráficos
    int fullscreen = 0, smooth = 1, sharpness = 0, tvEffect = 0;
    int stretch = 0;          // estirar la pantalla 4:3 del juego a toda la pantalla (si no, se ve más cancha)
    // Partido (opciones del juego original): duración total en minutos y velocidad (0 lento - 3 recontra rápido)
    int matchMinutes = 6, gameSpeed = 1;
    int hardHeader = 0;       // cabezazo: 0 fácil (botón de pase), 1 difícil (botón de patear)
    // Copa Calcar: equipo elegido (-1 = sin copa en curso), ronda y equipos que ya ganaron la copa (bits)
    int cupTeam = -1, cupRound = 0, cupWinners = 0;
    // Controles táctiles (por defecto: estilo Garra, color verde)
    int stickType = 0, touchStyle = 3, stickSize = 1, stickTheme = 1, touchAlpha = 100;
    uint16_t touchPos[10] = { 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF };

    void load();
    void save() const;
    void apply() const;
};

Settings& settings();

extern const int STICK_SIZES[4];
extern const char* const STICK_THEMES[5];
extern const char* const TOUCH_STYLES[4];

}
