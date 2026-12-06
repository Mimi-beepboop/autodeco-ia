#pragma once
// capture.hpp - le a selecao do editor, desenha a "foto" da estrutura para a IA,
// e converte imagens (PNG/JPEG -> pixels, pixels -> sprite). Parte que fala com o Geode/GD.

#include <Geode/Geode.hpp>

#include "core.hpp"

#include <string>
#include <vector>

namespace deco {

struct SelectionInfo {
    int objects = 0;
    float widthUnits = 0.f;
    float heightUnits = 0.f;
};

// Conta e mede a estrutura selecionada (blocos, rampas, espinhos e serras). false = nada selecionado.
bool measureSelection(EditorUI* ui, SelectionInfo& info);

// Gera a imagem de layout (cinza sobre magenta) e a mascara da estrutura.
// Em caso de erro devolve false e escreve o motivo em `note`; em caso de sucesso `note` pode ter um aviso.
bool captureSelection(EditorUI* ui, float reachUnits, bool useSprites, adeco::LayoutCapture& out, std::string& note);

// PNG/JPEG (bytes) -> pixels RGBA.
bool decodeImageBytes(std::vector<uint8_t> const& bytes, adeco::Image& out, std::string& error);

// Pixels RGBA -> sprite (tamanho em pixels da imagem; quem chama ajusta a escala).
cocos2d::CCSprite* spriteFromImage(adeco::Image const& im);

} // namespace deco
