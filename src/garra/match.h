#pragma once
#include <string>

namespace garra {

enum MatchMode { MODE_1PvsCPU, MODE_1Pvs2P, MODE_CPUvsCPU };

struct MatchSetup {
    int team[2] = { 0, 1 };      // índices en teams()
    MatchMode mode = MODE_1PvsCPU;
    int minutes = 6;             // duración total
    int speed = 1;               // 0 lento .. 3 recontra rápido
    bool hardHeader = false;
    bool cup = false;            // partido de la Copa Calcar
    std::string title;           // "Amistoso", "Octavos de final", ...
};

struct MatchResult {
    int goals[2] = { 0, 0 };
    bool quit = false;           // salió desde la pausa
};

MatchResult playMatch(const MatchSetup& s);

}
