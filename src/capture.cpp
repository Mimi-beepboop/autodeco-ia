#include "capture.hpp"

#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace deco {

namespace {

// O CCImage::initWithImageData do GD tem mais parametros que o do cocos2d-x original.
// Este ajudante aceita as duas formas (assim a compilacao nao quebra por causa disso).
template <class Img>
bool initImageData(Img* img, void* data, int len) {
    if constexpr (requires { img->initWithImageData(data, len); }) {
        return img->initWithImageData(data, len);
    } else if constexpr (requires { img->initWithImageData(data, len, Img::kFmtUnKnown, 0, 0, 8, 0); }) {
        return img->initWithImageData(data, len, Img::kFmtUnKnown, 0, 0, 8, 0);
    } else {
        return img->initWithImageData(data, len, Img::kFmtUnKnown, 0, 0, 8);
    }
}

struct Item {
    GameObject* obj = nullptr;
    adeco::Box box{};
};

// Tipos de objeto que contam como "estrutura": bloco (0), espinho/serra (2) e rampa (25).
bool isStructureType(GameObject* o) {
    int t = static_cast<int>(o->m_objectType);
    return t == 0 || t == 2 || t == 25;
}

// Objetos selecionados que fazem parte da estrutura. Se nenhum for de estrutura, usa todos os selecionados.
std::vector<Item> collectItems(EditorUI* ui) {
    std::vector<Item> all;
    std::vector<Item> structure;
    auto sel = ui ? ui->getSelectedObjects() : nullptr;
    if (!sel) return all;
    for (unsigned int i = 0; i < sel->count(); ++i) {
        auto obj = static_cast<GameObject*>(sel->objectAtIndex(i));
        if (!obj) continue;
        CCRect r = obj->boundingBox();
        if (r.size.width <= 0.f || r.size.height <= 0.f) continue;
        Item it;
        it.obj = obj;
        it.box = {r.origin.x, r.origin.y, r.origin.x + r.size.width, r.origin.y + r.size.height};
        all.push_back(it);
        if (isStructureType(obj)) structure.push_back(it);
    }
    return structure.empty() ? all : structure;
}

// Desenha a silhueta real de cada objeto (cinza) sobre fundo magenta. Devolve pixels RGBA (de cima para baixo,
// se o GD entregar a imagem na orientacao normal - quem chama confere isso).
bool renderSilhouettes(std::vector<Item> const& items, adeco::Region const& reg, int W, int H, std::vector<uint8_t>& rgba, int& outW, int& outH) {
    float csf = CCDirector::sharedDirector()->getContentScaleFactor();
    if (!(csf >= 1.f)) csf = 1.f;
    int rtW = std::max(16, int(std::lround(float(W) / csf)));
    int rtH = std::max(16, int(std::lround(float(H) / csf)));
    auto rt = CCRenderTexture::create(rtW, rtH);
    if (!rt) return false;

    float s = float(rtW) / (reg.x1 - reg.x0); // pontos por unidade do GD

    rt->beginWithClear(1.f, 0.f, 1.f, 1.f);
    int drawn = 0;
    for (auto const& it : items) {
        auto frame = it.obj->displayFrame();
        if (!frame) continue;
        auto spr = CCSprite::createWithSpriteFrame(frame);
        if (!spr) continue;
        spr->setColor(ccColor3B{110, 110, 110});
        spr->setPosition(ccp((it.obj->getPositionX() - reg.x0) * s, (it.obj->getPositionY() - reg.y0) * s));
        spr->setRotation(it.obj->getRotation());
        spr->setScaleX(it.obj->getScaleX() * s);
        spr->setScaleY(it.obj->getScaleY() * s);
        spr->setSkewX(it.obj->getSkewX());
        spr->setSkewY(it.obj->getSkewY());
        spr->setFlipX(it.obj->isFlipX());
        spr->setFlipY(it.obj->isFlipY());
        spr->visit();
        ++drawn;
    }
    rt->end();
    if (drawn == 0) return false;

    CCImage* img = rt->newCCImage(true);
    if (!img) return false;
    int w = static_cast<int>(img->getWidth());
    int h = static_cast<int>(img->getHeight());
    unsigned char* data = img->getData();
    bool ok = data && w > 0 && h > 0;
    if (ok) {
        int bpp = img->hasAlpha() ? 4 : 3;
        rgba.assign(size_t(w) * h * 4, 255);
        for (size_t i = 0; i < size_t(w) * h; ++i) {
            rgba[i * 4 + 0] = data[i * bpp + 0];
            rgba[i * 4 + 1] = data[i * bpp + 1];
            rgba[i * 4 + 2] = data[i * bpp + 2];
        }
        outW = w;
        outH = h;
    }
    img->release();
    return ok;
}

struct Fit {
    float precision = 0.f; // quanto do desenho cai dentro das caixas (confere posicao e orientacao)
    float coverage = 0.f;  // quanto das caixas foi preenchido pelo desenho
};

Fit measureFit(std::vector<uint8_t> const& spr, std::vector<uint8_t> const& box, std::vector<uint8_t> const& boxWide, int w, int h, bool flip) {
    size_t sprCount = 0, sprInside = 0, boxCount = 0, boxCovered = 0;
    for (int y = 0; y < h; ++y) {
        int sy = flip ? (h - 1 - y) : y;
        for (int x = 0; x < w; ++x) {
            size_t bi = size_t(y) * w + x;
            bool s = spr[size_t(sy) * w + x] != 0;
            if (s) {
                ++sprCount;
                if (boxWide[bi]) ++sprInside;
            }
            if (box[bi]) {
                ++boxCount;
                if (s) ++boxCovered;
            }
        }
    }
    Fit f;
    f.precision = sprCount ? float(sprInside) / float(sprCount) : 0.f;
    f.coverage = boxCount ? float(boxCovered) / float(boxCount) : 0.f;
    return f;
}

} // namespace

bool measureSelection(EditorUI* ui, SelectionInfo& info) {
    auto items = collectItems(ui);
    if (items.empty()) return false;
    float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
    for (auto const& it : items) {
        minX = std::min(minX, it.box.x0);
        minY = std::min(minY, it.box.y0);
        maxX = std::max(maxX, it.box.x1);
        maxY = std::max(maxY, it.box.y1);
    }
    info.objects = int(items.size());
    info.widthUnits = maxX - minX;
    info.heightUnits = maxY - minY;
    return true;
}

bool captureSelection(EditorUI* ui, float reachUnits, bool useSprites, adeco::LayoutCapture& out, std::string& note) {
    auto items = collectItems(ui);
    if (items.empty()) {
        note = "Nada selecionado. Selecione a estrutura no editor primeiro.";
        return false;
    }

    float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
    std::vector<adeco::Box> boxes;
    boxes.reserve(items.size());
    for (auto const& it : items) {
        minX = std::min(minX, it.box.x0);
        minY = std::min(minY, it.box.y0);
        maxX = std::max(maxX, it.box.x1);
        maxY = std::max(maxY, it.box.y1);
        boxes.push_back(it.box);
    }

    adeco::Region reg = adeco::computeRegion(minX, minY, maxX, maxY, reachUnits);
    float rw = reg.x1 - reg.x0, rh = reg.y1 - reg.y0;
    if (std::max(rw, rh) > 4800.f) {
        note = "Estrutura grande demais (mais de 160 blocos de largura ou altura). Selecione um pedaco menor.";
        return false;
    }

    // Resolucao da foto: lado maior = 768 pixels (multiplo de 4, para casar com a escala de textura do jogo).
    int W, H;
    float ar = rw / rh;
    if (ar >= 1.f) {
        W = 768;
        H = int(std::lround(768.f / ar));
    } else {
        H = 768;
        W = int(std::lround(768.f * ar));
    }
    W = std::max(64, (W / 4) * 4);
    H = std::max(64, (H / 4) * 4);

    // 1) Tenta desenhar o formato real dos objetos.
    if (useSprites) {
        std::vector<uint8_t> rgba;
        int w = 0, h = 0;
        if (renderSilhouettes(items, reg, W, H, rgba, w, h)) {
            auto boxRgba = adeco::rasterBoxes(boxes, reg.x0, reg.y0, reg.x1, reg.y1, w, h);
            auto boxMask = adeco::maskFromKey(boxRgba.data(), w, h, adeco::Rgb{255, 0, 255}, 90);
            auto boxWide = adeco::dilateMask(boxMask, w, h, 3);
            auto sprMask = adeco::maskFromKey(rgba.data(), w, h, adeco::Rgb{255, 0, 255}, 90);

            // Confere se a imagem saiu de cabeca para cima ou normal comparando com as caixas.
            Fit normal = measureFit(sprMask, boxMask, boxWide, w, h, false);
            Fit flipped = measureFit(sprMask, boxMask, boxWide, w, h, true);
            bool useFlip = flipped.precision > normal.precision + 0.02f;
            Fit best = useFlip ? flipped : normal;
            if (best.precision >= 0.85f && best.coverage >= 0.2f) {
                out = adeco::finishLayout(rgba, w, h, reg, useFlip);
                note.clear();
                return true;
            }
            log::warn("Deco IA: captura do formato real nao bateu com as caixas (precisao {:.2f}, cobertura {:.2f}); usando caixas.", best.precision, best.coverage);
        } else {
            log::warn("Deco IA: nao consegui desenhar o formato real dos objetos; usando caixas.");
        }
    }

    // 2) Reserva: caixas retangulares (sempre funciona).
    auto rgba = adeco::rasterBoxes(boxes, reg.x0, reg.y0, reg.x1, reg.y1, W, H);
    out = adeco::finishLayout(rgba, W, H, reg, false);
    note = useSprites ? "Aviso: usei caixas retangulares no lugar do formato real dos objetos." : "";
    return true;
}

bool decodeImageBytes(std::vector<uint8_t> const& bytes, adeco::Image& out, std::string& error) {
    if (bytes.size() < 32) {
        error = "A imagem que a Gemini mandou esta vazia ou incompleta.";
        return false;
    }
    auto img = new CCImage();
    bool ok = initImageData(img, const_cast<uint8_t*>(bytes.data()), static_cast<int>(bytes.size()));
    if (!ok || !img->getData() || img->getWidth() <= 0 || img->getHeight() <= 0) {
        img->release();
        error = "Nao consegui abrir a imagem devolvida pela Gemini (formato inesperado).";
        return false;
    }
    int w = static_cast<int>(img->getWidth());
    int h = static_cast<int>(img->getHeight());
    int bpp = img->hasAlpha() ? 4 : 3;
    unsigned char* data = img->getData();
    out.w = w;
    out.h = h;
    out.rgba.assign(size_t(w) * h * 4, 255);
    for (size_t i = 0; i < size_t(w) * h; ++i) {
        out.rgba[i * 4 + 0] = data[i * bpp + 0];
        out.rgba[i * 4 + 1] = data[i * bpp + 1];
        out.rgba[i * 4 + 2] = data[i * bpp + 2];
    }
    img->release();
    return true;
}

CCSprite* spriteFromImage(adeco::Image const& im) {
    if (im.w <= 0 || im.h <= 0 || im.rgba.size() < size_t(im.w) * im.h * 4) return nullptr;
    auto tex = new CCTexture2D();
    bool ok = tex->initWithData(im.rgba.data(), kCCTexture2DPixelFormat_RGBA8888, static_cast<unsigned int>(im.w), static_cast<unsigned int>(im.h),
                                CCSize(float(im.w), float(im.h)));
    if (!ok) {
        tex->release();
        return nullptr;
    }
    auto spr = CCSprite::createWithTexture(tex);
    tex->release();
    return spr;
}

} // namespace deco
