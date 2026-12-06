#pragma once
// session.hpp - estado compartilhado entre as janelas (configuracao -> previa -> aplicar).
// Nao depende do Geode.

#include "core.hpp"

#include <array>
#include <string>

namespace deco {

// Opcoes que o usuario escolhe no editor.
inline constexpr std::array<int, 9> kBudgets{100, 250, 500, 1000, 1500, 2000, 3000, 4000, 5000}; // limite de objetos
inline constexpr std::array<int, 7> kColors{4, 6, 8, 12, 16, 24, 32};                             // limite de cores (triggers)
inline constexpr std::array<int, 6> kReachBlocks{1, 2, 3, 4, 6, 8};                               // alcance da decoracao, em blocos

struct Session {
    std::string prompt;
    int budgetIdx = 5; // 2000 objetos
    int colorsIdx = 4; // 16 cores
    int reachIdx = 2;  // 3 blocos
    bool overBlocks = false;

    adeco::LayoutCapture layout;  // o que foi enviado para a IA (mascara da estrutura, regiao...)
    adeco::Image generated;       // imagem que a IA devolveu
    adeco::ConvertResult result;  // retangulos prontos para virar objetos
    adeco::ConvertParams params;  // parametros usados na conversao atual
    std::string aiText;           // texto que a IA mandou junto (se mandou)
};

inline Session& session() {
    static Session s;
    return s;
}

inline int clampIdx(int v, int n) {
    return v < 0 ? 0 : (v >= n ? n - 1 : v);
}

inline float reachUnitsOf(Session const& S) {
    return float(kReachBlocks[size_t(clampIdx(S.reachIdx, int(kReachBlocks.size())))]) * 30.f;
}

// Refaz a conversao imagem -> retangulos com as escolhas atuais (objetos, cores, modo).
inline void recompute(Session& S) {
    S.budgetIdx = clampIdx(S.budgetIdx, int(kBudgets.size()));
    S.colorsIdx = clampIdx(S.colorsIdx, int(kColors.size()));
    S.reachIdx = clampIdx(S.reachIdx, int(kReachBlocks.size()));

    auto const& R = S.layout.region;
    adeco::ConvertParams P;
    P.x0 = R.x0;
    P.y0 = R.y0;
    P.x1 = R.x1;
    P.y1 = R.y1;
    P.maxObjects = kBudgets[size_t(S.budgetIdx)];
    P.maxColors = kColors[size_t(S.colorsIdx)];
    P.reachUnits = reachUnitsOf(S);
    P.overBlocks = S.overBlocks;
    S.params = P;
    S.result = adeco::convert(S.generated, S.layout.mask, S.layout.w, S.layout.h, P);
}

} // namespace deco
