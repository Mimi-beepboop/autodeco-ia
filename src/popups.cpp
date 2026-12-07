#include "popups.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <functional>

using namespace geode::prelude;

namespace deco {

namespace {

constexpr char const* kDefaultModel = "gemini-3.1-flash-image";
constexpr char const* kEndpoint = "https://generativelanguage.googleapis.com/v1beta/models/";

CCLabelBMFont* makeLabel(std::string const& text, char const* font, float scale) {
    auto label = CCLabelBMFont::create(text.c_str(), font);
    label->setScale(scale);
    return label;
}

CCMenuItemSpriteExtra* makeButton(char const* text, float scale, std::function<void()> fn) {
    auto spr = ButtonSprite::create(text);
    spr->setScale(scale);
    return CCMenuItemExt::createSpriteExtra(spr, [fn = std::move(fn)](CCMenuItemSpriteExtra*) { fn(); });
}

// Poe um botao no menu da janela. x e y sao medidos a partir do CENTRO da janela (x para a direita, y para cima).
// Em vez de supor onde fica a origem do menu, calcula o centro de verdade a partir da camada principal da janela
// (o mesmo ponto que Anchor::Center usa), entao funciona mesmo que o Geode mude o jeito como o menu e montado.
void placeButton(CCNode* mainLayer, CCMenu* menu, CCMenuItemSpriteExtra* btn, float x, float y) {
    CCSize cs = mainLayer->getContentSize();
    CCPoint world = mainLayer->convertToWorldSpace(ccp(cs.width / 2.f, cs.height / 2.f));
    CCPoint local = menu->convertToNodeSpace(world);
    btn->setPosition(ccp(local.x + x, local.y + y));
    menu->addChild(btn);
}

// Dois botoes "<" e ">" em volta do ponto (cx, cy), medido a partir do centro da janela.
void addArrows(CCNode* mainLayer, CCMenu* menu, float cx, float cy, float halfGap, std::function<void()> onLeft, std::function<void()> onRight) {
    placeButton(mainLayer, menu, makeButton("<", 0.5f, std::move(onLeft)), cx - halfGap, cy);
    placeButton(mainLayer, menu, makeButton(">", 0.5f, std::move(onRight)), cx + halfGap, cy);
}

// Guarda as escolhas para a proxima vez que o editor for aberto.
void saveChoices() {
    auto mod = Mod::get();
    auto& S = session();
    mod->setSavedValue<std::string>("last-prompt", S.prompt);
    mod->setSavedValue<int64_t>("last-budget", int64_t(S.budgetIdx));
    mod->setSavedValue<int64_t>("last-colors", int64_t(S.colorsIdx));
    mod->setSavedValue<int64_t>("last-reach", int64_t(S.reachIdx));
    mod->setSavedValue<bool>("last-over", S.overBlocks);
}

void loadChoicesOnce() {
    static bool done = false;
    if (done) return;
    done = true;
    auto mod = Mod::get();
    auto& S = session();
    S.prompt = mod->getSavedValue<std::string>("last-prompt", std::string());
    S.budgetIdx = clampIdx(int(mod->getSavedValue<int64_t>("last-budget", int64_t(S.budgetIdx))), int(kBudgets.size()));
    S.colorsIdx = clampIdx(int(mod->getSavedValue<int64_t>("last-colors", int64_t(S.colorsIdx))), int(kColors.size()));
    S.reachIdx = clampIdx(int(mod->getSavedValue<int64_t>("last-reach", int64_t(S.reachIdx))), int(kReachBlocks.size()));
    S.overBlocks = mod->getSavedValue<bool>("last-over", S.overBlocks);
}

// Imagem da previa "como vai ficar": estrutura em cinza + retangulos coloridos na ordem certa (atras ou por cima).
adeco::Image buildPreviewImage(Session const& S) {
    float ar = float(S.layout.w) / float(std::max(1, S.layout.h));
    int PW = 480;
    int PH = int(std::lround(480.f / ar));
    if (PH > 480) {
        PH = 480;
        PW = int(std::lround(480.f * ar));
    }
    PW = std::max(32, PW);
    PH = std::max(32, PH);
    adeco::Image im = adeco::blankImage(PW, PH, adeco::Rgb{34, 34, 44});
    adeco::Rgb structureColor{120, 120, 135};
    if (S.params.overBlocks) {
        adeco::overlayMask(im, S.layout.mask, S.layout.w, S.layout.h, structureColor, 1.f);
        adeco::drawRects(im, S.result, S.params);
    } else {
        adeco::drawRects(im, S.result, S.params);
        adeco::overlayMask(im, S.layout.mask, S.layout.w, S.layout.h, structureColor, 1.f);
    }
    return im;
}

} // namespace

// ============================================================== abrir pelo editor

void openFromEditor(EditorUI* ui) {
    SelectionInfo info;
    if (!ui || !measureSelection(ui, info)) {
        FLAlertLayer::create("Deco IA", "Selecione primeiro a estrutura que voce quer decorar (blocos, rampas, espinhos e serras).", "OK")->show();
        return;
    }
    if (auto popup = DecoSetupPopup::create(ui)) popup->show();
}

// ============================================================== janela 1: configuracao

DecoSetupPopup* DecoSetupPopup::create(EditorUI* ui) {
    auto ret = new DecoSetupPopup();
    if (ret->init(ui)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool DecoSetupPopup::init(EditorUI* ui) {
    if (!Popup::init(380.f, 290.f)) return false;
    m_editor = ui;
    this->setTitle("Deco IA (Gemini)");

    loadChoicesOnce();
    auto mod = Mod::get();
    auto& S = session();

    SelectionInfo info;
    std::string infoText = "Nenhuma estrutura selecionada";
    if (measureSelection(ui, info)) {
        infoText = "Estrutura selecionada: " + std::to_string(info.objects) + " objetos, " + std::to_string(int(std::lround(info.widthUnits / 30.f))) +
                   " x " + std::to_string(int(std::lround(info.heightUnits / 30.f))) + " blocos";
    }
    m_mainLayer->addChildAtPosition(makeLabel(infoText, "chatFont.fnt", 0.6f), Anchor::Center, ccp(0, 103));

    m_mainLayer->addChildAtPosition(makeLabel("Descreva o estilo da decoracao:", "chatFont.fnt", 0.6f), Anchor::Center, ccp(0, 78));
    m_promptInput = TextInput::create(340.f, "Ex.: ruinas antigas com neon roxo, musgo e correntes", "chatFont.fnt");
    m_promptInput->setMaxCharCount(300);
    m_promptInput->setString(S.prompt, false);
    m_mainLayer->addChildAtPosition(m_promptInput, Anchor::Center, ccp(0, 55));

    m_mainLayer->addChildAtPosition(makeLabel("Chave da API da Gemini (fica salva so no seu PC):", "chatFont.fnt", 0.6f), Anchor::Center, ccp(0, 28));
    m_keyInput = TextInput::create(340.f, "Cole a chave aqui (comeca com AIza)", "chatFont.fnt");
    m_keyInput->setMaxCharCount(200);
    m_keyInput->setPasswordMode(true);
    m_keyInput->setFilter("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-");
    m_keyInput->setString(mod->getSettingValue<std::string>("gemini-api-key"), false);
    m_mainLayer->addChildAtPosition(m_keyInput, Anchor::Center, ccp(0, 5));

    m_reachLabel = makeLabel("", "bigFont.fnt", 0.4f);
    m_mainLayer->addChildAtPosition(m_reachLabel, Anchor::Center, ccp(0, -25));
    refreshReach();
    addArrows(
        m_mainLayer, m_buttonMenu, 0.f, -25.f, 140.f,
        [this]() {
            auto& s = session();
            s.reachIdx = clampIdx(s.reachIdx - 1, int(kReachBlocks.size()));
            this->refreshReach();
        },
        [this]() {
            auto& s = session();
            s.reachIdx = clampIdx(s.reachIdx + 1, int(kReachBlocks.size()));
            this->refreshReach();
        });

    m_status = CCLabelBMFont::create("", "chatFont.fnt");
    m_status->setScale(0.55f);
    m_status->setWidth(340.f / 0.55f);
    m_status->setAlignment(kCCTextAlignmentCenter);
    m_mainLayer->addChildAtPosition(m_status, Anchor::Center, ccp(0, -62));

    placeButton(m_mainLayer, m_buttonMenu, makeButton("Gerar previa", 0.8f, [this]() { this->startGenerate(); }), 0.f, -105.f);
    return true;
}

void DecoSetupPopup::refreshReach() {
    auto& S = session();
    std::string text = "Alcance da decoracao: " + std::to_string(kReachBlocks[size_t(clampIdx(S.reachIdx, int(kReachBlocks.size())))]) + " bloco(s)";
    m_reachLabel->setString(text.c_str());
}

void DecoSetupPopup::setStatus(std::string const& text, bool isError) {
    m_status->setString(text.c_str());
    m_status->setColor(isError ? ccColor3B{255, 120, 120} : ccColor3B{230, 230, 230});
}

void DecoSetupPopup::startGenerate() {
    if (m_busy) return;
    try {
        auto mod = Mod::get();
        auto& S = session();

        S.prompt = adeco::trim(m_promptInput->getString());
        std::string key = adeco::trim(m_keyInput->getString());
        if (S.prompt.empty()) {
            this->setStatus("Escreva o estilo da decoracao antes de gerar.", true);
            return;
        }
        if (key.empty()) {
            this->setStatus("Cole a chave da API da Gemini no campo acima.", true);
            return;
        }
        mod->setSettingValue<std::string>("gemini-api-key", key);
        saveChoices();

        float reach = reachUnitsOf(S);
        adeco::LayoutCapture layout;
        std::string note;
        bool sprites = mod->getSettingValue<bool>("sprite-capture");
        if (!captureSelection(m_editor, reach, sprites, layout, note)) {
            this->setStatus(note, true);
            return;
        }
        S.layout = std::move(layout);

        std::string model = adeco::sanitizeModelName(mod->getSettingValue<std::string>("gemini-model"), kDefaultModel);
        std::string prompt = adeco::buildPrompt(S.prompt, reach, S.layout.region.x1 - S.layout.region.x0);
        std::string b64 = adeco::base64Encode(S.layout.png.data(), S.layout.png.size());
        std::string body = adeco::buildGeminiBody(prompt, b64, S.layout.region.aspect.name);

        geode::utils::web::WebRequest req;
        req.header("Content-Type", "application/json");
        req.header("x-goog-api-key", key);
        req.bodyString(body);
        req.timeout(asp::Duration::fromSecs(180));

        m_busy = true;
        this->setStatus(note.empty() ? "Enviando para a Gemini... pode levar de 10 a 60 segundos." : note + " Enviando para a Gemini... (10 a 60 s)", false);

        std::string url = std::string(kEndpoint) + model + ":generateContent";
        m_task.spawn(req.post(url), [this, model](geode::utils::web::WebResponse res) { this->onResponse(std::move(res), model); });
    } catch (std::exception const& e) {
        m_busy = false;
        log::error("Deco IA: erro ao preparar o pedido: {}", e.what());
        this->setStatus(std::string("Erro ao preparar o pedido: ") + e.what(), true);
    }
}

void DecoSetupPopup::onResponse(geode::utils::web::WebResponse res, std::string model) {
    m_busy = false;
    try {
        int code = res.code();
        std::string body = res.string().unwrapOr(std::string());
        log::info("Deco IA: resposta da Gemini HTTP {} ({} bytes)", code, body.size());

        auto parsed = adeco::parseGeminiJson(body);
        if (parsed.imageB64.empty()) {
            this->setStatus(adeco::describeGeminiProblem(code, parsed, model), true);
            return;
        }

        std::vector<uint8_t> bytes;
        if (!adeco::base64Decode(parsed.imageB64, bytes)) {
            this->setStatus("A imagem da Gemini veio corrompida. Tente de novo.", true);
            return;
        }

        adeco::Image img;
        std::string err;
        if (!decodeImageBytes(bytes, img, err)) {
            this->setStatus(err, true);
            return;
        }

        auto& S = session();
        S.generated = std::move(img);
        S.aiText = parsed.text;
        recompute(S);
        if (!S.result.ok()) {
            this->setStatus("Nao deu para converter a imagem: " + S.result.error, true);
            return;
        }

        this->setStatus("Pronto! Abrindo a previa...", false);
        this->scheduleOnce(schedule_selector(DecoSetupPopup::goPreview), 0.f);
    } catch (std::exception const& e) {
        log::error("Deco IA: erro ao processar a resposta: {}", e.what());
        this->setStatus(std::string("Erro ao processar a resposta: ") + e.what(), true);
    }
}

void DecoSetupPopup::goPreview(float) {
    if (auto popup = DecoPreviewPopup::create(m_editor)) popup->show();
    this->onClose(nullptr);
}

// ============================================================== janela 2: previa e aplicar

DecoPreviewPopup* DecoPreviewPopup::create(EditorUI* ui) {
    auto ret = new DecoPreviewPopup();
    if (ret->init(ui)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool DecoPreviewPopup::init(EditorUI* ui) {
    if (!Popup::init(480.f, 330.f)) return false;
    m_editor = ui;
    this->setTitle("Previa da decoracao");
    auto& S = session();

    m_mainLayer->addChildAtPosition(makeLabel("Imagem da Gemini", "bigFont.fnt", 0.35f), Anchor::Center, ccp(-115, 122));
    m_mainLayer->addChildAtPosition(makeLabel("Como vai ficar (objetos)", "bigFont.fnt", 0.35f), Anchor::Center, ccp(115, 122));

    // Imagem que a IA devolveu (nao muda enquanto esta janela estiver aberta).
    adeco::Image aiImage = adeco::downscaleIfLarge(S.generated, 480);
    if (auto spr = spriteFromImage(aiImage)) {
        spr->setScale(std::min(210.f / float(aiImage.w), 150.f / float(aiImage.h)));
        m_mainLayer->addChildAtPosition(spr, Anchor::Center, ccp(-115, 45));
    }

    // Quantidade de objetos
    m_budgetLabel = makeLabel("", "bigFont.fnt", 0.4f);
    m_mainLayer->addChildAtPosition(m_budgetLabel, Anchor::Center, ccp(-115, -48));
    addArrows(
        m_mainLayer, m_buttonMenu, -115.f, -48.f, 85.f,
        [this]() {
            auto& s = session();
            s.budgetIdx = clampIdx(s.budgetIdx - 1, int(kBudgets.size()));
            this->refresh(true);
        },
        [this]() {
            auto& s = session();
            s.budgetIdx = clampIdx(s.budgetIdx + 1, int(kBudgets.size()));
            this->refresh(true);
        });

    // Quantidade de cores
    m_colorsLabel = makeLabel("", "bigFont.fnt", 0.4f);
    m_mainLayer->addChildAtPosition(m_colorsLabel, Anchor::Center, ccp(115, -48));
    addArrows(
        m_mainLayer, m_buttonMenu, 115.f, -48.f, 85.f,
        [this]() {
            auto& s = session();
            s.colorsIdx = clampIdx(s.colorsIdx - 1, int(kColors.size()));
            this->refresh(true);
        },
        [this]() {
            auto& s = session();
            s.colorsIdx = clampIdx(s.colorsIdx + 1, int(kColors.size()));
            this->refresh(true);
        });

    // Atras ou por cima dos blocos
    m_modeLabel = makeLabel("", "chatFont.fnt", 0.6f);
    m_mainLayer->addChildAtPosition(m_modeLabel, Anchor::Center, ccp(-40, -78));
    placeButton(m_mainLayer, m_buttonMenu,
                makeButton("Trocar", 0.55f,
                           [this]() {
                               auto& s = session();
                               s.overBlocks = !s.overBlocks;
                               this->refresh(true);
                           }),
                150.f, -78.f);

    m_infoLabel = makeLabel("", "chatFont.fnt", 0.6f);
    m_mainLayer->addChildAtPosition(m_infoLabel, Anchor::Center, ccp(0, -103));

    placeButton(m_mainLayer, m_buttonMenu, makeButton("Aplicar", 0.8f, [this]() { this->onApply(); }), -90.f, -140.f);
    placeButton(m_mainLayer, m_buttonMenu, makeButton("Gerar de novo", 0.8f, [this]() { this->onRegenerate(); }), 90.f, -140.f);

    this->refresh(false);
    return true;
}

void DecoPreviewPopup::refresh(bool recomputeFirst) {
    auto& S = session();
    if (recomputeFirst) {
        try {
            recompute(S);
        } catch (std::exception const& e) {
            S.result = adeco::ConvertResult{};
            S.result.error = std::string("Erro na conversao: ") + e.what();
        }
        saveChoices();
    }

    m_budgetLabel->setString(("Objetos: " + std::to_string(kBudgets[size_t(clampIdx(S.budgetIdx, int(kBudgets.size())))])).c_str());
    m_colorsLabel->setString(("Cores: " + std::to_string(kColors[size_t(clampIdx(S.colorsIdx, int(kColors.size())))])).c_str());
    m_modeLabel->setString(S.overBlocks ? "Decoracao POR CIMA dos blocos" : "Decoracao ATRAS dos blocos");

    if (m_rightSpr) {
        m_rightSpr->removeFromParent();
        m_rightSpr = nullptr;
    }

    if (S.result.ok()) {
        adeco::Image pv = buildPreviewImage(S);
        if (auto spr = spriteFromImage(pv)) {
            spr->setScale(std::min(210.f / float(pv.w), 150.f / float(pv.h)));
            m_mainLayer->addChildAtPosition(spr, Anchor::Center, ccp(115, 45));
            m_rightSpr = spr;
        }
        std::string info = std::to_string(S.result.rects.size()) + " objetos + " + std::to_string(S.result.palette.size()) + " triggers de cor";
        m_infoLabel->setString(info.c_str());
        m_infoLabel->setColor(ccColor3B{230, 230, 230});
    } else {
        m_infoLabel->setString(S.result.error.c_str());
        m_infoLabel->setColor(ccColor3B{255, 120, 120});
    }
}

void DecoPreviewPopup::onRegenerate() {
    if (auto popup = DecoSetupPopup::create(m_editor)) popup->show();
    this->onClose(nullptr);
}

void DecoPreviewPopup::onApply() {
    auto& S = session();
    if (!S.result.ok() || S.result.rects.empty()) {
        FLAlertLayer::create("Deco IA", "Nao ha nada para aplicar. Gere a previa de novo ou mude as opcoes.", "OK")->show();
        return;
    }
    if (!m_editor || !m_editor->m_editorLayer) {
        FLAlertLayer::create("Deco IA", "Nao encontrei o editor. Feche esta janela e tente de novo.", "OK")->show();
        return;
    }

    try {
        auto mod = Mod::get();

        adeco::ObjParams op;
        op.objectId = int(mod->getSettingValue<int64_t>("object-id"));
        op.baseSize = float(mod->getSettingValue<double>("object-size"));
        op.editorLayer = std::max(50, int(mod->getSettingValue<int64_t>("editor-layer")));
        op.zLayer = adeco::zLayerFor(S.params.overBlocks);

        int firstSetting = std::clamp(int(mod->getSettingValue<int64_t>("first-channel")), 1, 960);
        int need = int(S.result.palette.size());
        int next = int(mod->getSavedValue<int64_t>("next-channel", int64_t(firstSetting)));
        if (next < firstSetting || next + need - 1 > 999) next = firstSetting; // volta ao comeco quando acabam os canais
        op.firstChannel = next;

        std::string str = adeco::buildObjectString(S.result, op, S.layout.region.x0, S.layout.region.y0);
        auto created = m_editor->m_editorLayer->createObjectsFromString(str, false, false);
        if (!created || created->count() == 0) {
            FLAlertLayer::create("Deco IA", "O editor nao criou nenhum objeto. Confira o ID do objeto nas configuracoes do mod.", "OK")->show();
            return;
        }
        m_editor->m_editorLayer->dirtifyTriggers();
        mod->setSavedValue<int64_t>("next-channel", int64_t(next + need));
        saveChoices();

        std::string msg = "Decoracao aplicada: " + std::to_string(created->count()) + " objetos (camada " + std::to_string(op.editorLayer) + ", canais " +
                          std::to_string(next) + " a " + std::to_string(next + need - 1) + ")";
        Notification::create(msg, NotificationIcon::Success)->show();
        this->onClose(nullptr);
    } catch (std::exception const& e) {
        log::error("Deco IA: erro ao aplicar: {}", e.what());
        FLAlertLayer::create("Deco IA", "Erro ao aplicar a decoracao. Veja o arquivo de log do Geode para detalhes.", "OK")->show();
    }
}

} // namespace deco
