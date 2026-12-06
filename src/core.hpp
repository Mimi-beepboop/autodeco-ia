#pragma once
// core.hpp - logica pura (sem Geode): base64, PNG, quantizacao de cores,
// conversao imagem -> retangulos e geracao da string de objetos do GD.
// Nada aqui depende do jogo, entao da para testar fora dele.

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

// O windows.h (incluido pelo Geode) pode definir macros min/max que quebram std::min/std::max.
#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

namespace adeco {

struct Rgb {
    uint8_t r = 0, g = 0, b = 0;
};

struct Image {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba; // w * h * 4
};

// ---------------------------------------------------------------- base64

inline std::string base64Encode(uint8_t const* data, size_t len) {
    static char const* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((len + 2) / 3 * 4);
    size_t i = 0;
    while (i + 2 < len) {
        uint32_t v = (uint32_t(data[i]) << 16) | (uint32_t(data[i + 1]) << 8) | uint32_t(data[i + 2]);
        out.push_back(T[(v >> 18) & 63]);
        out.push_back(T[(v >> 12) & 63]);
        out.push_back(T[(v >> 6) & 63]);
        out.push_back(T[v & 63]);
        i += 3;
    }
    if (i + 1 == len) {
        uint32_t v = uint32_t(data[i]) << 16;
        out.push_back(T[(v >> 18) & 63]);
        out.push_back(T[(v >> 12) & 63]);
        out += "==";
    }
    else if (i + 2 == len) {
        uint32_t v = (uint32_t(data[i]) << 16) | (uint32_t(data[i + 1]) << 8);
        out.push_back(T[(v >> 18) & 63]);
        out.push_back(T[(v >> 12) & 63]);
        out.push_back(T[(v >> 6) & 63]);
        out.push_back('=');
    }
    return out;
}

inline bool base64Decode(std::string const& in, std::vector<uint8_t>& out) {
    static std::array<int16_t, 256> const table = [] {
        std::array<int16_t, 256> t{};
        t.fill(-1);
        char const* chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        for (int i = 0; i < 64; ++i) t[(unsigned char)chars[i]] = (int16_t)i;
        t[(unsigned char)'-'] = 62; // variante URL-safe
        t[(unsigned char)'_'] = 63;
        return t;
    }();
    out.clear();
    out.reserve(in.size() / 4 * 3);
    uint32_t acc = 0;
    int bits = 0;
    for (unsigned char c : in) {
        if (c == '=' || c == '\n' || c == '\r' || c == ' ' || c == '\t') continue;
        int v = table[c];
        if (v < 0) return false;
        acc = (acc << 6) | uint32_t(v);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(uint8_t((acc >> bits) & 0xFF));
        }
    }
    return !out.empty();
}

// ---------------------------------------------------------------- PNG (sem compressao)

inline uint32_t crc32Update(uint32_t crc, uint8_t const* d, size_t n) {
    static std::array<uint32_t, 256> const table = [] {
        std::array<uint32_t, 256> t{};
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            t[i] = c;
        }
        return t;
    }();
    for (size_t i = 0; i < n; ++i) crc = table[(crc ^ d[i]) & 0xFF] ^ (crc >> 8);
    return crc;
}

inline void put32(std::vector<uint8_t>& v, uint32_t x) {
    v.push_back(uint8_t(x >> 24));
    v.push_back(uint8_t(x >> 16));
    v.push_back(uint8_t(x >> 8));
    v.push_back(uint8_t(x));
}

inline void pngChunk(std::vector<uint8_t>& out, char const* type, std::vector<uint8_t> const& data) {
    put32(out, uint32_t(data.size()));
    size_t start = out.size();
    for (int i = 0; i < 4; ++i) out.push_back(uint8_t(type[i]));
    out.insert(out.end(), data.begin(), data.end());
    uint32_t crc = crc32Update(0xFFFFFFFFu, out.data() + start, out.size() - start) ^ 0xFFFFFFFFu;
    put32(out, crc);
}

// Codifica RGBA (descarta o alfa) como PNG RGB 8 bits usando blocos "stored" do deflate.
inline std::vector<uint8_t> encodePngFromRGBA(uint8_t const* rgba, int w, int h) {
    std::vector<uint8_t> raw;
    raw.reserve(size_t(h) * (1 + 3 * size_t(w)));
    for (int y = 0; y < h; ++y) {
        raw.push_back(0); // filtro "none"
        uint8_t const* row = rgba + size_t(y) * w * 4;
        for (int x = 0; x < w; ++x) {
            raw.push_back(row[x * 4 + 0]);
            raw.push_back(row[x * 4 + 1]);
            raw.push_back(row[x * 4 + 2]);
        }
    }
    std::vector<uint8_t> z;
    z.reserve(raw.size() + raw.size() / 65535 * 5 + 16);
    z.push_back(0x78);
    z.push_back(0x01);
    size_t pos = 0;
    do {
        size_t n = std::min<size_t>(65535, raw.size() - pos);
        bool last = (pos + n == raw.size());
        z.push_back(last ? 1 : 0);
        z.push_back(uint8_t(n & 0xFF));
        z.push_back(uint8_t((n >> 8) & 0xFF));
        z.push_back(uint8_t(~n & 0xFF));
        z.push_back(uint8_t((~n >> 8) & 0xFF));
        z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n);
        pos += n;
    } while (pos < raw.size());
    uint32_t a = 1, b = 0;
    for (uint8_t c : raw) {
        a = (a + c) % 65521u;
        b = (b + a) % 65521u;
    }
    put32(z, (b << 16) | a);

    std::vector<uint8_t> out = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    std::vector<uint8_t> ihdr;
    put32(ihdr, uint32_t(w));
    put32(ihdr, uint32_t(h));
    ihdr.push_back(8); // profundidade
    ihdr.push_back(2); // RGB (truecolor)
    ihdr.push_back(0);
    ihdr.push_back(0);
    ihdr.push_back(0);
    pngChunk(out, "IHDR", ihdr);
    pngChunk(out, "IDAT", z);
    pngChunk(out, "IEND", {});
    return out;
}

// ---------------------------------------------------------------- JSON simples (so o que precisamos)

inline std::string jsonEscape(std::string const& s) {
    std::string o;
    o.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
            case '"': o += "\\\""; break;
            case '\\': o += "\\\\"; break;
            case '\n': o += "\\n"; break;
            case '\r': o += "\\r"; break;
            case '\t': o += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof buf, "\\u%04x", c);
                    o += buf;
                }
                else o.push_back(char(c));
        }
    }
    return o;
}

// Procura "key": "valor" a partir de `from` e devolve o valor ja decodificado.
inline std::optional<std::string> jsonString(std::string const& j, std::string const& key, size_t from = 0) {
    std::string needle = "\"" + key + "\"";
    size_t pos = from;
    while ((pos = j.find(needle, pos)) != std::string::npos) {
        size_t p = pos + needle.size();
        while (p < j.size() && std::isspace((unsigned char)j[p])) ++p;
        if (p < j.size() && j[p] == ':') {
            ++p;
            while (p < j.size() && std::isspace((unsigned char)j[p])) ++p;
            if (p < j.size() && j[p] == '"') {
                ++p;
                std::string out;
                while (p < j.size() && j[p] != '"') {
                    if (j[p] == '\\' && p + 1 < j.size()) {
                        char c = j[p + 1];
                        p += 2;
                        switch (c) {
                            case 'n': out.push_back('\n'); break;
                            case 't': out.push_back('\t'); break;
                            case 'r': break;
                            case 'u': {
                                if (p + 4 <= j.size()) {
                                    unsigned cp = 0;
                                    for (int k = 0; k < 4; ++k) {
                                        char h = j[p + k];
                                        cp = cp * 16 + (std::isdigit((unsigned char)h) ? h - '0' : (std::tolower(h) - 'a' + 10));
                                    }
                                    p += 4;
                                    if (cp < 0x80) out.push_back(char(cp));
                                    else if (cp < 0x800) {
                                        out.push_back(char(0xC0 | (cp >> 6)));
                                        out.push_back(char(0x80 | (cp & 0x3F)));
                                    }
                                    else {
                                        out.push_back(char(0xE0 | (cp >> 12)));
                                        out.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
                                        out.push_back(char(0x80 | (cp & 0x3F)));
                                    }
                                }
                                break;
                            }
                            default: out.push_back(c); // \" \\ \/
                        }
                    }
                    else out.push_back(j[p++]);
                }
                return out;
            }
        }
        pos += needle.size();
    }
    return std::nullopt;
}

// Todas as ocorrencias de "key": "valor" (a Gemini 3 pode devolver imagens intermediarias antes da final).
inline std::vector<std::string> jsonStringAll(std::string const& j, std::string const& key) {
    std::vector<std::string> out;
    size_t from = 0;
    while (true) {
        auto v = jsonString(j, key, from);
        if (!v) break;
        out.push_back(*v);
        // avanca ate depois dessa ocorrencia
        size_t pos = j.find("\"" + key + "\"", from);
        if (pos == std::string::npos) break;
        from = pos + key.size() + 2;
    }
    return out;
}

// ---------------------------------------------------------------- mascaras

// Captura de reserva: desenha cada caixa (x0,y0,x1,y1 em unidades do GD, y para cima) como cinza sobre magenta.
struct Box {
    float x0, y0, x1, y1;
};

inline std::vector<uint8_t> rasterBoxes(std::vector<Box> const& boxes, float rx0, float ry0, float rx1, float ry1, int w, int h) {
    std::vector<uint8_t> img(size_t(w) * h * 4);
    for (size_t i = 0; i < size_t(w) * h; ++i) {
        img[i * 4] = 255;
        img[i * 4 + 1] = 0;
        img[i * 4 + 2] = 255;
        img[i * 4 + 3] = 255;
    }
    float sx = float(w) / (rx1 - rx0), sy = float(h) / (ry1 - ry0);
    for (auto const& b : boxes) {
        int px0 = std::clamp(int(std::floor((b.x0 - rx0) * sx + 0.5f)), 0, w);
        int px1 = std::clamp(int(std::floor((b.x1 - rx0) * sx + 0.5f)), 0, w);
        int py0 = std::clamp(int(std::floor((ry1 - b.y1) * sy + 0.5f)), 0, h);
        int py1 = std::clamp(int(std::floor((ry1 - b.y0) * sy + 0.5f)), 0, h);
        if (px1 <= px0) px1 = std::min(w, px0 + 1);
        if (py1 <= py0) py1 = std::min(h, py0 + 1);
        for (int y = py0; y < py1; ++y)
            for (int x = px0; x < px1; ++x) {
                uint8_t* p = &img[(size_t(y) * w + x) * 4];
                p[0] = p[1] = p[2] = 110;
            }
    }
    return img;
}

// 1 = pixel diferente da cor-chave (ou seja, faz parte da estrutura).
inline std::vector<uint8_t> maskFromKey(uint8_t const* rgba, int w, int h, Rgb key, int threshold) {
    std::vector<uint8_t> m(size_t(w) * h, 0);
    int t2 = threshold * threshold;
    for (size_t i = 0; i < m.size(); ++i) {
        int dr = int(rgba[i * 4]) - key.r, dg = int(rgba[i * 4 + 1]) - key.g, db = int(rgba[i * 4 + 2]) - key.b;
        m[i] = (dr * dr + dg * dg + db * db >= t2) ? 1 : 0;
    }
    return m;
}

inline std::vector<uint8_t> resizeMaskNearest(std::vector<uint8_t> const& m, int sw, int sh, int dw, int dh) {
    if (sw == dw && sh == dh) return m;
    std::vector<uint8_t> o(size_t(dw) * dh);
    for (int y = 0; y < dh; ++y) {
        int sy = std::min(sh - 1, int((int64_t(y) * sh) / dh));
        for (int x = 0; x < dw; ++x) {
            int sx = std::min(sw - 1, int((int64_t(x) * sw) / dw));
            o[size_t(y) * dw + x] = m[size_t(sy) * sw + sx];
        }
    }
    return o;
}

// Dilatacao quadrada de raio r (em pixels) usando imagem integral.
inline std::vector<uint8_t> dilateMask(std::vector<uint8_t> const& m, int w, int h, int r) {
    if (r <= 0) return m;
    std::vector<uint32_t> I(size_t(w + 1) * (h + 1), 0);
    for (int y = 0; y < h; ++y) {
        uint32_t run = 0;
        for (int x = 0; x < w; ++x) {
            run += m[size_t(y) * w + x];
            I[size_t(y + 1) * (w + 1) + (x + 1)] = I[size_t(y) * (w + 1) + (x + 1)] + run;
        }
    }
    std::vector<uint8_t> o(size_t(w) * h);
    for (int y = 0; y < h; ++y) {
        int y0 = std::max(0, y - r), y1 = std::min(h, y + r + 1);
        for (int x = 0; x < w; ++x) {
            int x0 = std::max(0, x - r), x1 = std::min(w, x + r + 1);
            uint32_t s = I[size_t(y1) * (w + 1) + x1] - I[size_t(y0) * (w + 1) + x1] - I[size_t(y1) * (w + 1) + x0] + I[size_t(y0) * (w + 1) + x0];
            o[size_t(y) * w + x] = s > 0 ? 1 : 0;
        }
    }
    return o;
}

// Erosao quadrada de raio r: um pixel so continua 1 se toda a janela (cortada nas bordas da imagem) for 1.
inline std::vector<uint8_t> erodeMask(std::vector<uint8_t> const& m, int w, int h, int r) {
    if (r <= 0) return m;
    std::vector<uint32_t> I(size_t(w + 1) * (h + 1), 0);
    for (int y = 0; y < h; ++y) {
        uint32_t run = 0;
        for (int x = 0; x < w; ++x) {
            run += m[size_t(y) * w + x];
            I[size_t(y + 1) * (w + 1) + (x + 1)] = I[size_t(y) * (w + 1) + (x + 1)] + run;
        }
    }
    std::vector<uint8_t> o(size_t(w) * h);
    for (int y = 0; y < h; ++y) {
        int y0 = std::max(0, y - r), y1 = std::min(h, y + r + 1);
        for (int x = 0; x < w; ++x) {
            int x0 = std::max(0, x - r), x1 = std::min(w, x + r + 1);
            uint32_t s = I[size_t(y1) * (w + 1) + x1] - I[size_t(y0) * (w + 1) + x1] - I[size_t(y1) * (w + 1) + x0] + I[size_t(y0) * (w + 1) + x0];
            o[size_t(y) * w + x] = (s == uint32_t(x1 - x0) * uint32_t(y1 - y0)) ? 1 : 0;
        }
    }
    return o;
}

// ---------------------------------------------------------------- regiao e proporcao

struct Aspect {
    char const* name;
    int w, h;
};

inline Aspect pickAspect(float ar) {
    static Aspect const A[] = {
        {"1:1", 1024, 1024}, {"2:3", 832, 1248},  {"3:2", 1248, 832}, {"3:4", 864, 1184}, {"4:3", 1184, 864},
        {"4:5", 896, 1152},  {"5:4", 1152, 896},  {"9:16", 768, 1344}, {"16:9", 1344, 768}, {"21:9", 1536, 672},
    };
    Aspect best = A[0];
    float bestD = 1e9f;
    for (auto const& a : A) {
        float d = std::fabs(std::log(ar / (float(a.w) / a.h)));
        if (d < bestD) {
            bestD = d;
            best = a;
        }
    }
    return best;
}

struct Region {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0; // unidades do GD (y para cima)
    Aspect aspect{"1:1", 1024, 1024};
};

// Caixa da estrutura + alcance, esticada ate casar exatamente com uma proporcao aceita pela Gemini.
inline Region computeRegion(float minX, float minY, float maxX, float maxY, float reachUnits) {
    float pad = std::max(15.f, reachUnits) + 15.f;
    float x0 = minX - pad, x1 = maxX + pad, y0 = minY - pad, y1 = maxY + pad;
    float w = std::max(60.f, x1 - x0), h = std::max(60.f, y1 - y0);
    float cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
    Aspect a = pickAspect(w / h);
    float target = float(a.w) / a.h;
    if (w / h < target) w = h * target;
    else h = w / target;
    Region r;
    r.x0 = cx - w / 2;
    r.x1 = cx + w / 2;
    r.y0 = cy - h / 2;
    r.y1 = cy + h / 2;
    r.aspect = a;
    return r;
}

// ---------------------------------------------------------------- imagem

inline Image downscaleIfLarge(Image const& in, int maxSide) {
    int m = std::max(in.w, in.h);
    if (m <= maxSide) return in;
    int f = (m + maxSide - 1) / maxSide;
    Image o;
    o.w = in.w / f;
    o.h = in.h / f;
    o.rgba.assign(size_t(o.w) * o.h * 4, 255);
    for (int y = 0; y < o.h; ++y)
        for (int x = 0; x < o.w; ++x) {
            uint32_t s[4] = {0, 0, 0, 0};
            for (int dy = 0; dy < f; ++dy)
                for (int dx = 0; dx < f; ++dx) {
                    uint8_t const* p = &in.rgba[(size_t(y * f + dy) * in.w + (x * f + dx)) * 4];
                    for (int c = 0; c < 4; ++c) s[c] += p[c];
                }
            for (int c = 0; c < 4; ++c) o.rgba[(size_t(y) * o.w + x) * 4 + c] = uint8_t(s[c] / (f * f));
        }
    return o;
}

inline Image resizeImageNearest(Image const& in, int nw, int nh) {
    Image o;
    o.w = nw;
    o.h = nh;
    o.rgba.resize(size_t(nw) * nh * 4);
    for (int y = 0; y < nh; ++y) {
        int sy = std::min(in.h - 1, int((int64_t(y) * in.h) / nh));
        for (int x = 0; x < nw; ++x) {
            int sx = std::min(in.w - 1, int((int64_t(x) * in.w) / nw));
            std::memcpy(&o.rgba[(size_t(y) * nw + x) * 4], &in.rgba[(size_t(sy) * in.w + sx) * 4], 4);
        }
    }
    return o;
}

// ---------------------------------------------------------------- paleta (median cut)

inline std::vector<Rgb> medianCut(std::vector<Rgb>& px, int k) {
    struct Bucket {
        size_t b, e;
    };
    std::vector<Bucket> boxes;
    boxes.push_back({0, px.size()});
    auto chan = [](Rgb const& c, int ch) { return ch == 0 ? c.r : (ch == 1 ? c.g : c.b); };
    while (int(boxes.size()) < k) {
        int bestI = -1, bestCh = 0;
        double bestScore = 0;
        for (size_t i = 0; i < boxes.size(); ++i) {
            if (boxes[i].e - boxes[i].b < 2) continue;
            int mn[3] = {255, 255, 255}, mx[3] = {0, 0, 0};
            for (size_t j = boxes[i].b; j < boxes[i].e; ++j)
                for (int c = 0; c < 3; ++c) {
                    int v = chan(px[j], c);
                    mn[c] = std::min(mn[c], v);
                    mx[c] = std::max(mx[c], v);
                }
            int ch = 0, rg = 0;
            for (int c = 0; c < 3; ++c) {
                int r = mx[c] - mn[c];
                if (c == 1) r = r * 6 / 5; // verde pesa um pouco mais
                if (r > rg) {
                    rg = r;
                    ch = c;
                }
            }
            double score = double(rg) * std::sqrt(double(boxes[i].e - boxes[i].b));
            if (rg > 0 && score > bestScore) {
                bestScore = score;
                bestI = int(i);
                bestCh = ch;
            }
        }
        if (bestI < 0) break;
        Bucket bx = boxes[bestI];
        std::sort(px.begin() + bx.b, px.begin() + bx.e, [&](Rgb const& a, Rgb const& b) { return chan(a, bestCh) < chan(b, bestCh); });
        size_t mid = (bx.b + bx.e) / 2;
        boxes[bestI] = {bx.b, mid};
        boxes.push_back({mid, bx.e});
    }
    std::vector<Rgb> pal;
    for (auto const& bx : boxes) {
        uint64_t r = 0, g = 0, b = 0;
        size_t n = bx.e - bx.b;
        if (!n) continue;
        for (size_t j = bx.b; j < bx.e; ++j) {
            r += px[j].r;
            g += px[j].g;
            b += px[j].b;
        }
        pal.push_back({uint8_t(r / n), uint8_t(g / n), uint8_t(b / n)});
    }
    return pal;
}

// ---------------------------------------------------------------- conversao imagem -> retangulos

struct ConvertParams {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0; // regiao em unidades do GD
    int maxObjects = 2000;                // limite de objetos de decoracao
    int maxColors = 24;                   // limite de cores (triggers de cor)
    float reachUnits = 90.f;              // ate onde a decoracao pode ir alem da estrutura
    bool overBlocks = false;              // false = decoracao ATRAS dos blocos (pula o miolo da estrutura)
                                          // true  = decoracao POR CIMA dos blocos (cobre tudo)
    int erodePx = 4;                      // no modo "atras": quanto do miolo da estrutura e pulado
    Rgb key{255, 0, 255};                 // cor do fundo chapado enviado para a IA
    int keyThreshold = 70;
};

struct DecoRect {
    float cx = 0, cy = 0, w = 0, h = 0; // centro e tamanho em unidades do GD
    int color = 0;                      // indice na paleta
};

struct ConvertResult {
    std::vector<DecoRect> rects;
    std::vector<Rgb> palette;
    float cell = 0;
    std::string error;
    bool ok() const { return error.empty(); }
};

inline ConvertResult convert(Image gen, std::vector<uint8_t> const& layoutMask, int lw, int lh, ConvertParams const& P) {
    ConvertResult R;
    gen = downscaleIfLarge(gen, 1536);
    int W = gen.w, H = gen.h;
    if (W < 8 || H < 8 || gen.rgba.size() < size_t(W) * H * 4) {
        R.error = "A imagem recebida e invalida.";
        return R;
    }
    float Wu = P.x1 - P.x0, Hu = P.y1 - P.y0;

    // 1) onde a decoracao pode existir: perto da estrutura (alcance) e, no modo "atras dos blocos",
    //    fora do miolo da estrutura (la o bloco ja esconde qualquer coisa, entao nem gastamos objetos).
    auto structure = resizeMaskNearest(layoutMask, lw, lh, W, H);
    int reachPx = int(std::lround(P.reachUnits / Wu * W));
    auto allowed = dilateMask(structure, W, H, reachPx);
    std::vector<uint8_t> skip;
    if (!P.overBlocks) skip = erodeMask(structure, W, H, P.erodePx);

    std::vector<uint8_t> valid(size_t(W) * H, 0);
    size_t nValid = 0;
    int thr2 = P.keyThreshold * P.keyThreshold;
    for (size_t i = 0; i < valid.size(); ++i) {
        if (!allowed[i] || (!skip.empty() && skip[i])) continue;
        uint8_t const* p = &gen.rgba[i * 4];
        if (p[3] < 128) continue;
        int dr = int(p[0]) - P.key.r, dg = int(p[1]) - P.key.g, db = int(p[2]) - P.key.b;
        if (dr * dr + dg * dg + db * db < thr2) continue;
        valid[i] = 1;
        ++nValid;
    }
    if (nValid < 16) {
        R.error = "A IA nao desenhou decoracao perto da estrutura. Tente outro texto ou aumente o alcance.";
        return R;
    }

    // 2) paleta
    std::vector<Rgb> samples;
    size_t step = std::max<size_t>(1, nValid / 60000);
    size_t counter = 0;
    for (size_t i = 0; i < valid.size(); ++i) {
        if (!valid[i]) continue;
        if (counter++ % step) continue;
        samples.push_back({gen.rgba[i * 4], gen.rgba[i * 4 + 1], gen.rgba[i * 4 + 2]});
    }
    int K = std::clamp(P.maxColors, 1, 64);
    std::vector<Rgb> pal = medianCut(samples, K);
    if (pal.empty()) {
        R.error = "Nao consegui montar a paleta de cores.";
        return R;
    }

    // 3) somas acumuladas para medir a media de cada celula rapidamente
    size_t stride = size_t(W) + 1;
    std::vector<uint32_t> sr((size_t(H) + 1) * stride, 0), sg(sr.size(), 0), sb(sr.size(), 0), sc(sr.size(), 0);
    for (int y = 0; y < H; ++y) {
        uint32_t rr = 0, gg = 0, bb = 0, cc = 0;
        for (int x = 0; x < W; ++x) {
            size_t i = size_t(y) * W + x;
            if (valid[i]) {
                rr += gen.rgba[i * 4];
                gg += gen.rgba[i * 4 + 1];
                bb += gen.rgba[i * 4 + 2];
                ++cc;
            }
            size_t o = size_t(y + 1) * stride + (x + 1), up = size_t(y) * stride + (x + 1);
            sr[o] = sr[up] + rr;
            sg[o] = sg[up] + gg;
            sb[o] = sb[up] + bb;
            sc[o] = sc[up] + cc;
        }
    }
    auto query = [&](std::vector<uint32_t> const& s, int x0, int y0, int x1, int y1) -> uint32_t {
        return s[size_t(y1) * stride + x1] - s[size_t(y0) * stride + x1] - s[size_t(y1) * stride + x0] + s[size_t(y0) * stride + x0];
    };

    // 4) monta a grade com um tamanho de celula e junta celulas iguais em retangulos
    auto build = [&](float cs, std::vector<DecoRect>& out) -> size_t {
        out.clear();
        int gw = std::max(1, int(std::ceil(Wu / cs - 1e-4f))), gh = std::max(1, int(std::ceil(Hu / cs - 1e-4f)));
        std::vector<int16_t> idx(size_t(gw) * gh, -1);
        for (int j = 0; j < gh; ++j) {
            int py0 = int(std::floor(double(j) * cs / Hu * H)), py1 = int(std::floor(double(j + 1) * cs / Hu * H));
            py1 = std::min(py1, H);
            if (py0 >= H) continue;
            if (py1 <= py0) py1 = std::min(H, py0 + 1);
            for (int i = 0; i < gw; ++i) {
                int px0 = int(std::floor(double(i) * cs / Wu * W)), px1 = int(std::floor(double(i + 1) * cs / Wu * W));
                px1 = std::min(px1, W);
                if (px0 >= W) continue;
                if (px1 <= px0) px1 = std::min(W, px0 + 1);
                uint32_t area = uint32_t(px1 - px0) * uint32_t(py1 - py0);
                uint32_t cnt = query(sc, px0, py0, px1, py1);
                if (cnt == 0 || cnt * 2 < area) continue;
                int r = int(query(sr, px0, py0, px1, py1) / cnt);
                int g = int(query(sg, px0, py0, px1, py1) / cnt);
                int b = int(query(sb, px0, py0, px1, py1) / cnt);
                int best = 0;
                int bestD = 1 << 30;
                for (size_t k = 0; k < pal.size(); ++k) {
                    int dr = r - pal[k].r, dg = g - pal[k].g, db = b - pal[k].b;
                    int d = 2 * dr * dr + 4 * dg * dg + 3 * db * db;
                    if (d < bestD) {
                        bestD = d;
                        best = int(k);
                    }
                }
                idx[size_t(j) * gw + i] = int16_t(best);
            }
        }
        std::vector<uint8_t> done(idx.size(), 0);
        for (int j = 0; j < gh; ++j)
            for (int i = 0; i < gw; ++i) {
                size_t at = size_t(j) * gw + i;
                if (idx[at] < 0 || done[at]) continue;
                int c = idx[at];
                int w = 1;
                while (i + w < gw && idx[at + w] == c && !done[at + w]) ++w;
                int h = 1;
                bool grow = true;
                while (grow && j + h < gh) {
                    for (int x = 0; x < w; ++x) {
                        size_t q = size_t(j + h) * gw + (i + x);
                        if (idx[q] != c || done[q]) {
                            grow = false;
                            break;
                        }
                    }
                    if (grow) ++h;
                }
                for (int y = 0; y < h; ++y)
                    for (int x = 0; x < w; ++x) done[size_t(j + y) * gw + (i + x)] = 1;
                float left = P.x0 + i * cs, right = std::min(P.x1, P.x0 + (i + w) * cs);
                float top = P.y1 - j * cs, bottom = std::max(P.y0, P.y1 - (j + h) * cs);
                DecoRect d;
                d.cx = (left + right) / 2;
                d.cy = (top + bottom) / 2;
                d.w = right - left;
                d.h = top - bottom;
                d.color = c;
                out.push_back(d);
            }
        return out.size();
    };

    // Procura o MENOR tamanho de celula (= mais detalhe) que cabe no limite de objetos.
    // Cada celula nao vazia tem pelo menos metade de pixels validos, entao o numero de celulas
    // e no maximo 2 * area_valida / celula^2. Com celula >= sqrt(2 * area / limite) o limite
    // sempre cabe. Isso da um teto seguro para a busca e evita testar celulas minusculas (lentas).
    size_t budget = size_t(std::max(1, P.maxObjects));
    float csMin = std::max(1.5f, std::min(Wu / W, Hu / H));
    float areaUnits = float(nValid) * (Wu / W) * (Hu / H);
    float csFit = std::sqrt(2.f * areaUnits / float(budget));
    float lo = std::max(csMin, csFit / 8.f);
    float hi = std::max(lo * 1.001f, csFit);
    std::vector<DecoRect> best, tmp;
    float chosen = lo;
    if (build(lo, best) <= budget) {
        chosen = lo;
    }
    else {
        // garante um ponto que cabe: dobra a celula ate caber (raramente passa da primeira)
        int guard = 0;
        while (build(hi, best) > budget && guard++ < 12) hi *= 1.5f;
        chosen = hi;
        if (best.size() <= budget) {
            for (int it = 0; it < 12; ++it) {
                float mid = std::sqrt(lo * hi);
                if (build(mid, tmp) <= budget) {
                    hi = mid;
                    best = tmp;
                    chosen = mid;
                }
                else lo = mid;
            }
        }
        else {
            // ultimo recurso: fica com os maiores retangulos
            std::sort(best.begin(), best.end(), [](DecoRect const& a, DecoRect const& b) { return a.w * a.h > b.w * b.h; });
            best.resize(budget);
        }
    }

    // 5) so guarda as cores usadas
    std::vector<int> remap(pal.size(), -1);
    for (auto& d : best) {
        if (remap[d.color] < 0) {
            remap[d.color] = int(R.palette.size());
            R.palette.push_back(pal[d.color]);
        }
        d.color = remap[d.color];
    }
    R.rects = std::move(best);
    R.cell = chosen;
    if (R.rects.empty()) R.error = "Nao sobrou nada para decorar.";
    return R;
}

// ---------------------------------------------------------------- previa

inline Image blankImage(int outW, int outH, Rgb bg) {
    Image im;
    im.w = outW;
    im.h = outH;
    im.rgba.resize(size_t(outW) * outH * 4);
    for (size_t i = 0; i < size_t(outW) * outH; ++i) {
        im.rgba[i * 4] = bg.r;
        im.rgba[i * 4 + 1] = bg.g;
        im.rgba[i * 4 + 2] = bg.b;
        im.rgba[i * 4 + 3] = 255;
    }
    return im;
}

inline void drawRects(Image& im, ConvertResult const& R, ConvertParams const& P) {
    int outW = im.w, outH = im.h;
    float Wu = P.x1 - P.x0, Hu = P.y1 - P.y0;
    for (auto const& d : R.rects) {
        float left = d.cx - d.w / 2, right = d.cx + d.w / 2, top = d.cy + d.h / 2, bottom = d.cy - d.h / 2;
        int x0 = std::clamp(int(std::floor((left - P.x0) / Wu * outW + 0.5f)), 0, outW - 1);
        int x1 = std::clamp(int(std::floor((right - P.x0) / Wu * outW + 0.5f)), x0 + 1, outW);
        int y0 = std::clamp(int(std::floor((P.y1 - top) / Hu * outH + 0.5f)), 0, outH - 1);
        int y1 = std::clamp(int(std::floor((P.y1 - bottom) / Hu * outH + 0.5f)), y0 + 1, outH);
        Rgb c = R.palette[d.color];
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x) {
                uint8_t* p = &im.rgba[(size_t(y) * outW + x) * 4];
                p[0] = c.r;
                p[1] = c.g;
                p[2] = c.b;
            }
    }
}

inline Image renderPreview(ConvertResult const& R, ConvertParams const& P, int outW, int outH, Rgb bg) {
    Image im = blankImage(outW, outH, bg);
    drawRects(im, R, P);
    return im;
}

inline void overlayMask(Image& im, std::vector<uint8_t> const& mask, int mw, int mh, Rgb c, float alpha) {
    for (int y = 0; y < im.h; ++y) {
        int sy = std::min(mh - 1, int((int64_t(y) * mh) / im.h));
        for (int x = 0; x < im.w; ++x) {
            int sx = std::min(mw - 1, int((int64_t(x) * mw) / im.w));
            if (!mask[size_t(sy) * mw + sx]) continue;
            uint8_t* p = &im.rgba[(size_t(y) * im.w + x) * 4];
            p[0] = uint8_t(p[0] * (1 - alpha) + c.r * alpha);
            p[1] = uint8_t(p[1] * (1 - alpha) + c.g * alpha);
            p[2] = uint8_t(p[2] * (1 - alpha) + c.b * alpha);
        }
    }
}

// ---------------------------------------------------------------- string de objetos do GD

// Numero com casas decimais, sem depender da localidade do Windows (virgula x ponto).
inline std::string fmtNum(double v, int decimals = 3) {
    bool neg = v < 0;
    if (neg) v = -v;
    double mul = std::pow(10.0, decimals);
    long long scaled = std::llround(v * mul);
    long long ip = scaled / (long long)mul, fp = scaled % (long long)mul;
    std::string s;
    if (neg && scaled != 0) s = "-";
    s += std::to_string(ip);
    if (fp) {
        std::string f = std::to_string(fp);
        f.insert(0, size_t(decimals) - f.size(), '0');
        while (!f.empty() && f.back() == '0') f.pop_back();
        s += "." + f;
    }
    return s;
}

struct ObjParams {
    int objectId = 1;       // objeto quadrado usado como "pixel" (1 = bloco padrao, 30x30 unidades)
    int firstChannel = 900; // primeiro canal de cor reservado para a decoracao
    int editorLayer = 50;   // camada do editor (regra: 50 ou mais)
    int zLayer = -5;        // -5 = B5 (o mais atras). Veja zLayerFor()
    float baseSize = 30.f;  // tamanho do objeto quadrado em unidades, com escala 1
};

// B5 (atras de tudo) quando a decoracao fica atras dos blocos; T2 quando fica por cima.
inline int zLayerFor(bool overBlocks) { return overBlocks ? 7 : -5; }

inline std::string buildObjectString(ConvertResult const& R, ObjParams const& P, float regionX0, float regionY0) {
    std::string s;
    s.reserve(R.rects.size() * 90 + R.palette.size() * 100);
    auto num = [](int v) { return std::to_string(v); };

    // Um trigger de cor (duracao 0) por cor da paleta. Ficam bem antes da regiao (mais de uma tela),
    // para as cores ja estarem certas quando a decoracao aparece, mas nunca antes de x = 15.
    float tx = std::max(15.f, regionX0 - 800.f);
    for (size_t i = 0; i < R.palette.size(); ++i) {
        Rgb c = R.palette[i];
        s += "1,899,2," + fmtNum(tx) + ",3," + fmtNum(std::max(15.f, regionY0) + 30.f * float(i)) + ",36,1,7," + num(c.r) + ",8," + num(c.g) + ",9," + num(c.b) +
             ",10,0,35,1,23," + num(P.firstChannel + int(i)) + ",20," + num(P.editorLayer) + ";";
    }
    // retangulos de decoracao
    for (auto const& d : R.rects) {
        int ch = P.firstChannel + d.color;
        s += "1," + num(P.objectId) + ",2," + fmtNum(d.cx) + ",3," + fmtNum(d.cy) + ",20," + num(P.editorLayer) + ",21," + num(ch) + ",22," + num(ch) + ",24," +
             num(P.zLayer) + ",121,1,128," + fmtNum(d.w / P.baseSize, 4) + ",129," + fmtNum(d.h / P.baseSize, 4) + ";";
    }
    return s;
}

// ---------------------------------------------------------------- captura da estrutura

struct LayoutCapture {
    int w = 0, h = 0;
    std::vector<uint8_t> mask; // 1 = estrutura
    std::vector<uint8_t> png;  // imagem enviada para a IA
    Region region;
};

// rgba: imagem ja renderizada (estrutura cinza sobre fundo magenta), de cima para baixo.
inline LayoutCapture finishLayout(std::vector<uint8_t> const& rgba, int w, int h, Region const& region, bool flipVertical) {
    LayoutCapture L;
    L.w = w;
    L.h = h;
    L.region = region;
    std::vector<uint8_t> img = rgba;
    if (flipVertical) {
        for (int y = 0; y < h / 2; ++y)
            for (int x = 0; x < w * 4; ++x) std::swap(img[size_t(y) * w * 4 + x], img[size_t(h - 1 - y) * w * 4 + x]);
    }
    L.mask = maskFromKey(img.data(), w, h, Rgb{255, 0, 255}, 90);
    L.png = encodePngFromRGBA(img.data(), w, h);
    return L;
}

// ---------------------------------------------------------------- pedido e resposta da Gemini

inline std::string trim(std::string s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace((unsigned char)s[a])) ++a;
    while (b > a && std::isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}

// O nome do modelo vai dentro da URL: so deixa letras, numeros, ponto, hifen e underscore.
inline std::string sanitizeModelName(std::string const& in, std::string const& fallback) {
    std::string o;
    for (unsigned char c : trim(in))
        if (std::isalnum(c) || c == '.' || c == '-' || c == '_') o.push_back(char(c));
    return o.empty() ? fallback : o;
}

inline std::string buildGeminiBody(std::string const& prompt, std::string const& pngBase64, std::string const& aspect) {
    std::string b;
    b.reserve(pngBase64.size() + prompt.size() * 2 + 400);
    b += "{\"contents\":[{\"parts\":[{\"text\":\"";
    b += jsonEscape(prompt);
    b += "\"},{\"inline_data\":{\"mime_type\":\"image/png\",\"data\":\"";
    b += pngBase64;
    b += "\"}}]}],\"generationConfig\":{\"imageConfig\":{\"aspectRatio\":\"";
    b += aspect;
    b += "\"}}}";
    return b;
}

struct GeminiParsed {
    std::string imageB64;     // imagem final (vazio se nao veio imagem)
    std::string text;         // textos que a IA mandou junto
    std::string finishReason;
    std::string blockReason;
    std::string errMessage;
    std::string errStatus;
};

inline GeminiParsed parseGeminiJson(std::string const& body) {
    GeminiParsed g;
    // A Gemini 3 pode mandar imagens "de rascunho" antes da final: vale a ultima.
    for (auto const& d : jsonStringAll(body, "data"))
        if (d.size() > 200) g.imageB64 = d;
    for (auto const& t : jsonStringAll(body, "text")) {
        if (!g.text.empty()) g.text += " ";
        g.text += t;
    }
    if (auto v = jsonString(body, "finishReason")) g.finishReason = *v;
    if (auto v = jsonString(body, "blockReason")) g.blockReason = *v;
    if (body.find("\"error\"") != std::string::npos) {
        if (auto v = jsonString(body, "message")) g.errMessage = *v;
        if (auto v = jsonString(body, "status")) g.errStatus = *v;
    }
    return g;
}

inline std::string clipText(std::string s, size_t n) {
    if (s.size() > n) s = s.substr(0, n) + "...";
    return s;
}

// Mensagem amigavel (portugues) para quando a Gemini nao devolveu uma imagem.
inline std::string describeGeminiProblem(int httpCode, GeminiParsed const& g, std::string const& model) {
    std::string detail = clipText(g.errMessage, 220);
    std::string lower = detail;
    for (auto& c : lower) c = char(std::tolower((unsigned char)c));
    std::string code = std::to_string(httpCode);
    if (httpCode <= 0) return "Sem resposta da Gemini (internet fora, firewall ou tempo esgotado). Tente de novo.";
    if (httpCode == 400 && lower.find("api key") != std::string::npos) return "A Gemini nao aceitou a chave da API. Confira se copiou a chave inteira.";
    if (httpCode == 400) return "A Gemini recusou o pedido (400). " + detail;
    if (httpCode == 401 || httpCode == 403) return "A Gemini negou o acesso (" + code + "). Confira a chave e se ela pode gerar imagens. " + detail;
    if (httpCode == 404) return "Modelo '" + model + "' nao encontrado. Troque o modelo nas configuracoes do mod. " + detail;
    if (httpCode == 429) return "Limite de uso ou cota da Gemini atingido (429). Gerar imagens pode exigir faturamento ativo na conta Google. " + detail;
    if (httpCode >= 500) return "O servidor da Gemini esta com problema (" + code + "). Tente de novo em instantes. " + detail;
    if (httpCode >= 300) return "Erro " + code + " da Gemini. " + detail;
    // 200, mas sem imagem
    if (!g.blockReason.empty()) return "A Gemini bloqueou o pedido (" + g.blockReason + "). Tente descrever de outro jeito.";
    if (!g.text.empty()) return "A Gemini respondeu so com texto: " + clipText(g.text, 200);
    if (!g.finishReason.empty() && g.finishReason != "STOP") return "A Gemini nao devolveu imagem (motivo: " + g.finishReason + "). Tente outro texto.";
    return "A Gemini nao devolveu nenhuma imagem. Tente de novo.";
}

// ---------------------------------------------------------------- texto para a Gemini

inline std::string buildPrompt(std::string const& userText, float reachUnits, float regionWidthUnits) {
    float blockPct = 30.f / regionWidthUnits * 100.f;
    int reachBlocks = std::max(1, int(std::lround(reachUnits / 30.f)));
    char pct[32];
    std::snprintf(pct, sizeof pct, "%d", std::max(1, int(std::lround(blockPct))));
    std::string p =
        "You are a 2D level decorator for the game Geometry Dash.\n"
        "The input image is a flat layout reference: the level's solid shapes (blocks, slopes, spikes, saws) are drawn as plain gray silhouettes on a "
        "perfectly flat, solid magenta background (#FF00FF).\n"
        "Return the SAME image, with decoration added to the gray shapes, in the style requested by the user at the end.\n\n"
        "HARD RULES:\n"
        "1. Keep every gray shape exactly where it is, with the same size and silhouette. Do not move, resize, add, remove or redraw shapes.\n"
        "2. Decoration must stay attached to the shapes: borders, glows, patterns, lights, plants, chains, runes, panels, and similar details. "
        "Nothing may extend farther than about " + std::to_string(reachBlocks) + " block(s) away from a shape (one block is about " + pct +
        "% of the image width).\n"
        "3. EVERYTHING that is not a shape or decoration attached to a shape must remain the exact same flat solid magenta (#FF00FF). Do NOT paint a "
        "sky, ground, horizon, scenery, gradient, vignette, fog, stars, frame or border on the background.\n"
        "4. Never use magenta in the decoration itself.\n"
        "5. Flat 2D game-art look (Geometry Dash style): clean shapes, limited palette, no text, no watermark, no 3D perspective, no photorealism.\n"
        "6. Keep the exact framing and aspect ratio of the input image.\n\n"
        "USER STYLE REQUEST: " + userText;
    return p;
}

} // namespace adeco
