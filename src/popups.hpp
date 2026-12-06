#pragma once
// popups.hpp - as duas janelas do mod: configuracao/pedido e previa/aplicar.

#include <Geode/Geode.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>

#include "capture.hpp"
#include "session.hpp"

#include <string>

namespace deco {

// Chamado pelo botao "Deco IA" do editor.
void openFromEditor(EditorUI* ui);

// Janela 1: descrever o estilo, colar a chave e pedir a imagem para a Gemini.
class DecoSetupPopup : public geode::Popup {
public:
    static DecoSetupPopup* create(EditorUI* ui);

    // Chamado um instante depois da resposta da IA (nao feche a janela de dentro do callback da internet).
    void goPreview(float dt);

protected:
    bool init(EditorUI* ui);
    void startGenerate();
    void onResponse(geode::utils::web::WebResponse res, std::string model);
    void setStatus(std::string const& text, bool isError);
    void refreshReach();

    EditorUI* m_editor = nullptr;
    geode::TextInput* m_promptInput = nullptr;
    geode::TextInput* m_keyInput = nullptr;
    cocos2d::CCLabelBMFont* m_reachLabel = nullptr;
    cocos2d::CCLabelBMFont* m_status = nullptr;
    bool m_busy = false;
    geode::async::TaskHolder<geode::utils::web::WebResponse> m_task;
};

// Janela 2: comparar a imagem da IA com o resultado em objetos, ajustar e aplicar.
class DecoPreviewPopup : public geode::Popup {
public:
    static DecoPreviewPopup* create(EditorUI* ui);

protected:
    bool init(EditorUI* ui);
    void refresh(bool recomputeFirst);
    void onApply();
    void onRegenerate();

    EditorUI* m_editor = nullptr;
    cocos2d::CCSprite* m_rightSpr = nullptr;
    cocos2d::CCLabelBMFont* m_budgetLabel = nullptr;
    cocos2d::CCLabelBMFont* m_colorsLabel = nullptr;
    cocos2d::CCLabelBMFont* m_modeLabel = nullptr;
    cocos2d::CCLabelBMFont* m_infoLabel = nullptr;
};

} // namespace deco
