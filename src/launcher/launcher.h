#pragma once

namespace vc {

// Carga los ajustes y arranca Garra Fútbol.
void runLauncher();
// Ajustes del port (pantalla, controles, mando, sonido); vuelve cuando el jugador sale de ellos.
void runOptionsMenu();

// Pantalla lógica: 384 de alto (el original de 300 escalado) y ancho según la pantalla del equipo.
constexpr int BASE_W = 512, BASE_H = 384, WIDE_W = 684;

}
