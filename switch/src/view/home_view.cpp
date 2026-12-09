#include "view/home_view.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#ifdef POC_SCREENSHOT
int gPocPanX = 0;
#endif

#include "util/i18n.hpp"

namespace {

/** Spazio di progetto: identico a home-mock.html. Tutto viene disegnato qui dentro e poi
 *  scalato sulla vista (a 1080p la scala e' 1:1, in portatile 0.667 come da specifica). */
constexpr float DW = 1920.0f;
constexpr float DH = 1080.0f;

const NVGcolor C_TEXT   = nvgRGB(242, 242, 242);
const NVGcolor C_SOFT   = nvgRGB(230, 230, 234);
const NVGcolor C_DIM    = nvgRGB(195, 195, 203);
const NVGcolor C_MUTE   = nvgRGB(125, 125, 136);
const NVGcolor C_ACCENT = nvgRGB(192, 172, 241);
const NVGcolor C_INK    = nvgRGB(26, 16, 36);
const NVGcolor C_ACC_HI = nvgRGB(211, 195, 255);
const NVGcolor C_STAR   = nvgRGB(255, 215, 106);
const NVGcolor C_WHITE  = nvgRGB(255, 255, 255);

inline NVGcolor withAlpha(NVGcolor c, float a) {
    c.a = a;
    return c;
}

// ------------------------------------------------------------------ sfondi e gradazioni

struct Stop {
    float p;
    NVGcolor c;
};

/** Gradiente orizzontale a N fermate: CSS interpola linearmente fra fermate consecutive,
 *  quindi N-1 riquadri con gradiente a due colori sono esatti. */
void fillStopsH(NVGcontext* vg, float x, float y, float w, float h, const Stop* s, int n) {
    for (int i = 0; i + 1 < n; i++) {
        float x0 = x + w * s[i].p, x1 = x + w * s[i + 1].p;
        if (x1 <= x0) continue;
        NVGpaint p = nvgLinearGradient(vg, x0, y, x1, y, s[i].c, s[i + 1].c);
        nvgBeginPath(vg);
        nvgRect(vg, x0, y, x1 - x0, h);
        nvgFillPaint(vg, p);
        nvgFill(vg);
    }
}

/** Gradiente verticale: p=0 in alto, p=1 in basso. */
void fillStopsV(NVGcontext* vg, float x, float y, float w, float h, const Stop* s, int n) {
    for (int i = 0; i + 1 < n; i++) {
        float y0 = y + h * s[i].p, y1 = y + h * s[i + 1].p;
        if (y1 <= y0) continue;
        NVGpaint p = nvgLinearGradient(vg, x, y0, x, y1, s[i].c, s[i + 1].c);
        nvgBeginPath(vg);
        nvgRect(vg, x, y0, w, y1 - y0);
        nvgFillPaint(vg, p);
        nvgFill(vg);
    }
}

/** Gradiente lungo una direzione qualsiasi, come linear-gradient(<angolo>deg,...) del CSS:
 *  l'asse parte dal punto piu' arretrato dell'area e la sua lunghezza copre l'area intera. */
void fillStopsLine(NVGcontext* vg, float x, float y, float w, float h, float cssDeg, const Stop* s, int n) {
    float ang = cssDeg * 3.14159265f / 180.0f;
    float dx = std::sin(ang), dy = -std::cos(ang);
    float len = std::fabs(w * dx) + std::fabs(h * dy);
    float cx = x + w * 0.5f, cy = y + h * 0.5f;
    float sx = cx - dx * len * 0.5f, sy = cy - dy * len * 0.5f;
    for (int i = 0; i + 1 < n; i++) {
        NVGpaint p = nvgLinearGradient(vg, sx + dx * len * s[i].p, sy + dy * len * s[i].p,
                                       sx + dx * len * s[i + 1].p, sy + dy * len * s[i + 1].p, s[i].c,
                                       s[i + 1].c);
        nvgBeginPath(vg);
        nvgRect(vg, x, y, w, h);
        nvgFillPaint(vg, p);
        nvgFill(vg);
    }
}

/** Alone ellittico: nanoVG ha solo aloni circolari, l'ellisse arriva dalla trasformazione. */
void glowEllipse(NVGcontext* vg, float cx, float cy, float rx, float ry, float r0, float r1, NVGcolor c) {
    nvgSave(vg);
    nvgTranslate(vg, cx, cy);
    nvgScale(vg, 1.0f, ry / rx);
    NVGpaint g = nvgRadialGradient(vg, 0, 0, r0 * rx, r1 * rx, c, withAlpha(c, 0.0f));
    nvgBeginPath(vg);
    nvgRect(vg, -8000, -8000, 16000, 16000);
    nvgFillPaint(vg, g);
    nvgFill(vg);
    nvgRestore(vg);
}

// ------------------------------------------------------------------ testo

int defaultFont() {
    static int f = -1;
    if (f < 0) f = brls::Application::getDefaultFont();
    return f;
}

void setFont(NVGcontext* vg, float size) {
    nvgFontFaceId(vg, defaultFont());
    nvgFontSize(vg, size);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
}

float textWidth(NVGcontext* vg, float size, const char* s, const char* end = nullptr) {
    setFont(vg, size);
    float b[4];
    nvgTextBounds(vg, 0, 0, s, end, b);
    return b[2] - b[0];
}

/** I font di sistema della console hanno un solo peso: il grassetto si ottiene disegnando
 *  lo stesso testo tre volte con uno scostamento orizzontale. */
float fakeBold(float size, float weight) { return size * 0.03f * std::max(0.0f, (weight - 400.0f) / 300.0f); }

void drawText(NVGcontext* vg, float x, float baseline, float size, NVGcolor color, const char* s,
              const char* end = nullptr, float weight = 400.0f) {
    setFont(vg, size);
    nvgFillColor(vg, color);
    float d = fakeBold(size, weight);
    if (d <= 0.05f) {
        nvgText(vg, x, baseline, s, end);
        return;
    }
    nvgText(vg, x - d * 0.5f, baseline, s, end);
    nvgText(vg, x + d * 0.5f, baseline, s, end);
    nvgText(vg, x, baseline, s, end);
}

float baselineForCenter(NVGcontext* vg, float size, float centerY) {
    setFont(vg, size);
    float asc = 0, desc = 0, lh = 0;
    nvgTextMetrics(vg, &asc, &desc, &lh);
    return centerY + (asc + desc) * 0.5f;
}

/** Titolo con spaziatura fra le lettere (l'eyebrow del mock usa letter-spacing .18em). */
float trackedWidth(NVGcontext* vg, float size, const std::string& s, float tracking) {
    float w = 0;
    size_t i = 0;
    while (i < s.size()) {
        size_t n = 1;
        while (i + n < s.size() && ((unsigned char)s[i + n] & 0xC0) == 0x80) n++;
        w += textWidth(vg, size, s.c_str() + i, s.c_str() + i + n) + tracking;
        i += n;
    }
    return w;
}

void drawTracked(NVGcontext* vg, float x, float baseline, float size, NVGcolor color, const std::string& s,
                 float tracking) {
    float cx = x;
    size_t i = 0;
    while (i < s.size()) {
        size_t n = 1;
        while (i + n < s.size() && ((unsigned char)s[i + n] & 0xC0) == 0x80) n++;
        drawText(vg, cx, baseline, size, color, s.c_str() + i, s.c_str() + i + n);
        cx += textWidth(vg, size, s.c_str() + i, s.c_str() + i + n) + tracking;
        i += n;
    }
}

/** Spezza il testo in righe con le stesse regole del browser (spazi per il latino, fra i
 *  caratteri per il CJK). Oltre maxLines taglia e mette i puntini. */
std::vector<std::string> breakLines(NVGcontext* vg, const std::string& text, float size, float maxWidth,
                                   int maxLines) {
    std::vector<std::string> out;
    if (text.empty()) return out;
    setFont(vg, size);
    const char* begin = text.c_str();
    const char* end   = begin + text.size();
    std::vector<NVGtextRow> rows((size_t)maxLines + 1);
    int n = nvgTextBreakLines(vg, begin, end, maxWidth, rows.data(), maxLines + 1);
    bool truncated = n > maxLines;
    if (n > maxLines) n = maxLines;
    for (int i = 0; i < n; i++) out.emplace_back(rows[i].start, rows[i].end);
    if (truncated && !out.empty()) {
        std::string last = out.back();
        while (!last.empty() && textWidth(vg, size, (last + "\xE2\x80\xA6").c_str()) > maxWidth) {
            do {
                last.pop_back();
            } while (!last.empty() && ((unsigned char)last.back() & 0xC0) == 0x80);
        }
        out.back() = last + "\xE2\x80\xA6";
    }
    return out;
}

// ------------------------------------------------------------------ tavolozze segnaposto

/** Sostituiscono i poster: niente immagini coperte da copyright, come nel mock. */
struct Art {
    NVGcolor inner, mid, outer;
    float px, py;
};

const Art ART[7] = {
    {nvgRGB(255, 138, 181), nvgRGB(138, 45, 99), nvgRGB(26, 16, 32), 0.30f, 0.10f},
    {nvgRGB(159, 216, 255), nvgRGB(43, 92, 158), nvgRGB(11, 18, 32), 0.70f, 0.10f},
    {nvgRGB(255, 211, 138), nvgRGB(194, 106, 47), nvgRGB(26, 18, 8), 0.40f, 0.00f},
    {nvgRGB(255, 179, 217), nvgRGB(166, 58, 127), nvgRGB(23, 11, 21), 0.60f, 0.08f},
    {nvgRGB(183, 255, 207), nvgRGB(47, 122, 90), nvgRGB(8, 19, 15), 0.30f, 0.00f},
    {nvgRGB(201, 182, 255), nvgRGB(90, 63, 168), nvgRGB(16, 11, 28), 0.70f, 0.06f},
    {nvgRGB(168, 230, 255), nvgRGB(47, 111, 158), nvgRGB(8, 16, 24), 0.40f, 0.00f},
};

void drawArt(NVGcontext* vg, float x, float y, float w, float h, float radius, int idx) {
    const Art& a = ART[((idx % 7) + 7) % 7];
    float cx = x + w * a.px, cy = y + h * a.py;
    float rx = w * 1.2f, ry = h * 0.9f;

    // fondo della scheda, per le zone che restassero scoperte
    NVGpaint card = nvgLinearGradient(vg, x, y, x + w * 0.34f, y + h, nvgRGB(42, 51, 80), nvgRGB(15, 20, 32));
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, y, w, h, radius);
    nvgFillPaint(vg, card);
    nvgFill(vg);

    nvgSave(vg);
    nvgGlobalAlpha(vg, 0.95f);  // .card .art{opacity:.95}

    // fascia 34%→74%: nanoVG satura sotto il raggio interno, quindi fino al 34% resta mid
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, y, w, h, radius);
    nvgSave(vg);
    nvgTranslate(vg, cx, cy);
    nvgScale(vg, 1.0f, ry / rx);
    NVGpaint band = nvgRadialGradient(vg, 0, 0, rx * 0.34f, rx * 0.74f, a.mid, a.outer);
    nvgFillPaint(vg, band);
    nvgFill(vg);
    nvgRestore(vg);

    // nucleo 0%→34%: stesso riquadro della fascia, altrimenti l'ellisse esce dalla scheda
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, y, w, h, radius);
    nvgSave(vg);
    nvgTranslate(vg, cx, cy);
    nvgScale(vg, 1.0f, ry / rx);
    NVGpaint core = nvgRadialGradient(vg, 0, 0, 0, rx * 0.34f, a.inner, a.mid);
    nvgFillPaint(vg, core);
    nvgFill(vg);
    nvgRestore(vg);

    // velo scuro in basso per il titolo
    float vy = y + h * 0.54f;
    NVGpaint veil =
        nvgLinearGradient(vg, x, y + h, x, vy, withAlpha(nvgRGB(0, 0, 0), 0.78f), withAlpha(nvgRGB(0, 0, 0), 0.0f));
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, y, w, h, radius);
    nvgFillPaint(vg, veil);
    nvgFill(vg);

    nvgRestore(vg);
}

// ------------------------------------------------------------------ icone della barra

enum class Icon { PERSON, SEARCH, CALENDAR, STAR, CHECK, GEAR };

void strokeIcon(NVGcontext* vg, Icon which, float cx, float cy, float size, NVGcolor color, float thickness) {
    float s = size / 24.0f;
    nvgSave(vg);
    nvgTranslate(vg, cx - size * 0.5f, cy - size * 0.5f);
    nvgScale(vg, s, s);
    nvgStrokeColor(vg, color);
    nvgFillColor(vg, color);
    nvgStrokeWidth(vg, thickness / s);
    nvgLineCap(vg, NVG_ROUND);
    nvgLineJoin(vg, NVG_ROUND);

    nvgBeginPath(vg);
    switch (which) {
        case Icon::PERSON:
            nvgCircle(vg, 12, 8, 3.4f);
            nvgStroke(vg);
            nvgBeginPath(vg);
            nvgMoveTo(vg, 5, 20);
            nvgBezierTo(vg, 5.8f, 16.4f, 8.5f, 14.6f, 12, 14.6f);
            nvgBezierTo(vg, 15.5f, 14.6f, 18.2f, 16.4f, 19, 20);
            nvgStroke(vg);
            break;
        case Icon::SEARCH:
            nvgCircle(vg, 10.5f, 10.5f, 6.5f);
            nvgStroke(vg);
            nvgBeginPath(vg);
            nvgMoveTo(vg, 15.5f, 15.5f);
            nvgLineTo(vg, 21, 21);
            nvgStroke(vg);
            break;
        case Icon::CALENDAR:
            nvgRoundedRect(vg, 3.5f, 5, 17, 15.5f, 2.5f);
            nvgStroke(vg);
            nvgBeginPath(vg);
            nvgMoveTo(vg, 3.5f, 10);
            nvgLineTo(vg, 20.5f, 10);
            nvgMoveTo(vg, 8, 3.5f);
            nvgLineTo(vg, 8, 7);
            nvgMoveTo(vg, 16, 3.5f);
            nvgLineTo(vg, 16, 7);
            nvgStroke(vg);
            break;
        case Icon::STAR: {
            const float px[10] = {12, 14.6f, 20.5f, 16.2f, 17.2f, 12, 6.8f, 7.8f, 3.5f, 9.4f};
            const float py[10] = {3.6f, 8.9f, 9.8f, 14, 19.8f, 17.1f, 19.8f, 14, 9.8f, 8.9f};
            nvgMoveTo(vg, px[0], py[0]);
            for (int i = 1; i < 10; i++) nvgLineTo(vg, px[i], py[i]);
            nvgClosePath(vg);
            nvgStroke(vg);
            break;
        }
        case Icon::CHECK:
            nvgMoveTo(vg, 4.5f, 12.5f);
            nvgLineTo(vg, 9.5f, 17.5f);
            nvgLineTo(vg, 19.5f, 6);
            nvgStroke(vg);
            break;
        case Icon::GEAR:
            nvgCircle(vg, 12, 12, 3.2f);
            nvgStroke(vg);
            nvgBeginPath(vg);
            nvgMoveTo(vg, 12, 2.8f);
            nvgLineTo(vg, 12, 5.2f);
            nvgMoveTo(vg, 12, 18.8f);
            nvgLineTo(vg, 12, 21.2f);
            nvgMoveTo(vg, 2.8f, 12);
            nvgLineTo(vg, 5.2f, 12);
            nvgMoveTo(vg, 18.8f, 12);
            nvgLineTo(vg, 21.2f, 12);
            nvgMoveTo(vg, 5.5f, 5.5f);
            nvgLineTo(vg, 7.2f, 7.2f);
            nvgMoveTo(vg, 16.8f, 16.8f);
            nvgLineTo(vg, 18.5f, 18.5f);
            nvgMoveTo(vg, 18.5f, 5.5f);
            nvgLineTo(vg, 16.8f, 7.2f);
            nvgMoveTo(vg, 7.2f, 16.8f);
            nvgLineTo(vg, 5.5f, 18.5f);
            nvgStroke(vg);
            break;
    }
    nvgRestore(vg);
}

const Icon RAIL_ICON[6] = {Icon::PERSON, Icon::SEARCH, Icon::CALENDAR, Icon::STAR, Icon::CHECK, Icon::GEAR};

// ------------------------------------------------------------------ geometria del mock

constexpr float RAIL_X = 40, RAIL_TOP = 64, RAIL_BOTTOM = 56, RAIL_W = 44, RAIL_BTN = 44, RAIL_GAP = 38;
constexpr float RAIL_ICON_SIZE = 26;
constexpr float COPY_X = 130, COPY_TOP = 74, COPY_W = 660;
constexpr float ROW_X = 130, ROW_RIGHT = 56, ROW_BOTTOM = 64;
constexpr float CARD_W = 220, CARD_H = 312, CARD_GAP = 20, CARD_R = 14;
constexpr float DOTS_BOTTOM = 404;
constexpr float HINT_RIGHT = 56, HINT_BOTTOM = 22;
constexpr float FOCUS_SCALE = 1.055f;
constexpr float RING = 4.0f;

/** y del pulsante i-esimo della barra: cinque in cima, l'ultimo ancorato in fondo. */
float railButtonY(int i) {
    if (i >= 5) return DH - RAIL_BOTTOM - RAIL_BTN;
    return RAIL_TOP + i * (RAIL_BTN + RAIL_GAP);
}

}  // namespace

namespace home {

/** Stessi testi del mock: dati finti finche' il feed non arriva da Bangumi (P2). */
Feed demoFeed() {
    Feed f;
    f.hero.eyebrow  = tr("Consigli di oggi · Nuove uscite");
    f.hero.title    = "某暗部的少女共栖";
    f.hero.rating   = "7.0";
    f.hero.air      = tr("In onda, ep. 09");
    f.hero.total    = tr("12 episodi previsti");
    f.hero.season   = tr("ottobre 2026");
    f.hero.synopsis =
        "位于东京西部的巨大「学园都市」。在这座人口多达 230 万、其中约八成都是学生的城市，实施着为开发超能力而设计的"
        "特殊课程。学生们的能力从「无能力（Level 0）」到「超能力（Level 5）」，被划分为六个等级……";

    f.rowTitle = tr("Consigliati");
    f.rowMore  = tr("Tieni premuto → per altri");

    f.cards = {
        {"某暗部的少女共栖", tr("Aggiornato all'ep. 09"),
         "位于东京西部的巨大「学园都市」。在这座人口多达 230 万、其中约八成都是学生的城市，实施着为开发超能力而设计的特殊"
         "课程。学生们的能力从「无能力（Level 0）」到「超能力（Level 5）」，被划分为六个等级……",
         0.62f, 0},
        {"命运石之门", "",
         "自称疯狂科学家的大学生冈部伦太郎，与伙伴们偶然发明了能向过去发送短信的「电话烤箱」。一次次改变过去的尝试，把所有人"
         "推向无法回头的世界线……",
         0.f, 1},
        {"药屋少女的呢喃 第三季", tr("Novita'"),
         "在后宫担任试毒少女的猫猫，凭借药学知识与冷静的头脑，卷入一桩桩宫廷谜案。第三季，她与壬氏的关系也将迎来新的变化……",
         0.f, 2},
        {"【我推的孩子】", "",
         "在演艺圈最黑暗的地方，星野爱留下了两个孩子。转生为她的孩子的阿库亚与露比，带着前世的记忆，踏入这个光鲜又残酷的"
         "世界……",
         0.f, 3},
        {"摇曳露营△", "",
         "喜欢独自露营的志摩凛，与元气满满的各务原抚子相遇。围着篝火、吃着热腾腾的露营饭，少女们的户外日常就此展开……", 0.f,
         4},
        {"魔法少女小圆", "",
         "就读初二的鹿目圆，遇见了神秘生物丘比，被告知可以成为魔法少女实现一个愿望。然而，这份契约的背后，是远比想象残酷的"
         "真相……",
         0.f, 5},
        {"你的名字。", "",
         "住在深山小镇的女高中生三叶，与东京的少年泷，在梦中交换了身体。两条原本平行的命运，因一颗彗星而交汇……", 0.f, 6},
    };
    return f;
}

}  // namespace home

// ============================================================================ HomeView

namespace {

/** Tocco singolo con la posizione: TapGestureRecognizer non la passa, e qui serve per
 *  capire quale carta o voce di barra e' stata toccata. */
class TapPointRecognizer : public brls::GestureRecognizer {
  public:
    explicit TapPointRecognizer(std::function<void(float, float)> cb) : cb(std::move(cb)) {}

    brls::GestureState recognitionLoop(brls::TouchState touch, brls::MouseState, brls::View* view,
                                       brls::Sound*) override {
        if (touch.phase == brls::TouchPhase::NONE) {
            state = brls::GestureState::FAILED;
            return state;
        }
        switch (touch.phase) {
            case brls::TouchPhase::START:
                start = touch.position;
                state = brls::GestureState::UNSURE;
                brls::Application::giveFocus(view);
                break;
            case brls::TouchPhase::STAY: {
                // oltre 24 px il gesto e' un trascinamento, non un tocco
                float dx = touch.position.x - start.x, dy = touch.position.y - start.y;
                if (dx * dx + dy * dy > 24.0f * 24.0f) state = brls::GestureState::FAILED;
                else if (state == brls::GestureState::UNSURE) state = brls::GestureState::START;
                break;
            }
            case brls::TouchPhase::END:
                if (state != brls::GestureState::FAILED) {
                    state = brls::GestureState::END;
                    cb(touch.position.x, touch.position.y);
                }
                break;
            default: break;
        }
        return state;
    }

  private:
    std::function<void(float, float)> cb;
    brls::Point start{0, 0};
};

}  // namespace

HomeView::HomeView() : brls::Box(brls::Axis::COLUMN) {
    this->setFocusable(true);
    this->setHideHighlight(true);
    this->setBackgroundColor(nvgRGB(0, 0, 0));
    this->setGrow(1.0f);

    // Il parco di focus e' interno alla vista: borealis naviga per indice e la barra
    // laterale ha una voce ancorata in fondo, quindi la griglia predefinita non va bene.
    this->registerAction("", brls::BUTTON_NAV_LEFT, [this](brls::View*) { this->moveLeft(); return true; }, true, true);
    this->registerAction("", brls::BUTTON_NAV_RIGHT, [this](brls::View*) { this->moveRight(); return true; }, true, true);
    this->registerAction("", brls::BUTTON_NAV_UP, [this](brls::View*) { this->moveUp(); return true; }, true, true);
    this->registerAction("", brls::BUTTON_NAV_DOWN, [this](brls::View*) { this->moveDown(); return true; }, true, true);
    this->registerAction("", brls::BUTTON_LEFT, [this](brls::View*) { this->moveLeft(); return true; }, true, true);
    this->registerAction("", brls::BUTTON_RIGHT, [this](brls::View*) { this->moveRight(); return true; }, true, true);
    this->registerAction("", brls::BUTTON_UP, [this](brls::View*) { this->moveUp(); return true; }, true, true);
    this->registerAction("", brls::BUTTON_DOWN, [this](brls::View*) { this->moveDown(); return true; }, true, true);
    this->registerAction("", brls::BUTTON_A, [this](brls::View*) { this->activate(); return true; }, true);
    // Il ciclo degli stati e la diagnostica servono alla verifica: tasti nascosti, non in legenda.
    this->registerAction("", brls::BUTTON_LB, [this](brls::View*) {
        switch (state) {
            case HomeState::READY: state = HomeState::LOADING; break;
            case HomeState::LOADING: state = HomeState::EMPTY; break;
            case HomeState::EMPTY: state = HomeState::ERROR; break;
            case HomeState::ERROR: state = HomeState::OFFLINE; break;
            case HomeState::OFFLINE: state = HomeState::READY; break;
        }
        layout.clear();
        return true;
    }, true);
    this->registerAction("", brls::BUTTON_RB, [this](brls::View*) { overlay = !overlay; return true; }, true);

    this->addGestureRecognizer(new TapPointRecognizer([this](float x, float y) { this->tapAt(x, y); }));

    this->setFeed(home::demoFeed());
    this->setState(HomeState::READY);
}

HomeView::~HomeView() = default;

void HomeView::setState(HomeState s) {
    state = s;
    layout.clear();
}

void HomeView::setFeed(const home::Feed& f) {
    feed = f;
    heroTitle    = f.hero.title;
    heroSynopsis = f.hero.synopsis;
    if (cardIndex >= (int)feed.cards.size()) cardIndex = 0;
    layout.clear();
}

void HomeView::onFocusGained() { brls::Box::onFocusGained(); }

void HomeView::onFocusLost() { brls::Box::onFocusLost(); }

#ifdef POC_SCREENSHOT
void HomeView::pocFocus(int zoneIndex, int index) {
    if (zoneIndex == 0) {
        zone      = Zone::RAIL;
        railIndex = std::min(std::max(index, 0), 5);
    } else if (zoneIndex == 1) {
        zone        = Zone::ACTIONS;
        actionIndex = std::min(std::max(index, 0), 1);
    } else {
        zone      = Zone::CARDS;
        cardIndex = std::min(std::max(index, 0), (int)feed.cards.size() - 1);
        if (cardIndex >= 0 && cardIndex < (int)feed.cards.size()) {
            heroTitle    = feed.cards[cardIndex].title;
            heroSynopsis = feed.cards[cardIndex].synopsis;
        }
    }
    layout.clear();
}

void HomeView::pocTouchCard(int i) {
    for (const Rect& r : layout) {
        if (std::strcmp(r.name, "card") != 0) continue;
        if (i-- > 0) continue;
        // centro della carta in unita' di progetto, riportato in coordinate di finestra
        tapAt(drawX + (r.x + r.w * 0.5f) * drawW / DW, drawY + (r.y + r.h * 0.5f) * drawH / DH);
        return;
    }
}

float HomeView::pocCardScale(int i) const {
    return (i >= 0 && i < 8) ? scale[i] : 0.0f;
}

void HomeView::pocPress(int dir) {
    switch (dir) {
        case 0: moveLeft(); break;
        case 1: moveRight(); break;
        case 2: moveUp(); break;
        default: moveDown(); break;
    }
}
#endif

// ------------------------------------------------------------------ focus

void HomeView::moveLeft() {
    if (state != HomeState::READY) return;
    if (zone == Zone::ACTIONS) {
        if (actionIndex > 0) actionIndex--;
    } else if (zone == Zone::CARDS) {
        if (cardIndex > 0) {
            cardIndex--;
            if (cardIndex < (int)feed.cards.size()) {
                heroTitle    = feed.cards[cardIndex].title;
                heroSynopsis = feed.cards[cardIndex].synopsis;
            }
        }
    }
    layout.clear();  // la carta a fuoco cambia dimensione: i rettangoli vanno rifatti
}

void HomeView::moveRight() {
    if (state != HomeState::READY) return;
    if (zone == Zone::RAIL) {
        zone = Zone::ACTIONS;  // la barra e' una colonna: a destra si va ai pulsanti
    } else if (zone == Zone::ACTIONS) {
        if (actionIndex < 1) actionIndex++;
    } else if (zone == Zone::CARDS) {
        if (cardIndex + 1 < (int)feed.cards.size()) {
            cardIndex++;
            heroTitle    = feed.cards[cardIndex].title;
            heroSynopsis = feed.cards[cardIndex].synopsis;
        }
    }
    layout.clear();
}

void HomeView::moveUp() {
    if (state != HomeState::READY) return;
    if (zone == Zone::CARDS) {
        zone = Zone::ACTIONS;
    } else if (zone == Zone::ACTIONS) {
        zone = Zone::RAIL;
        railIndex = std::min(railIndex, 4);  // le voci in cima; l'ingranaggio resta in fondo
    } else if (zone == Zone::RAIL) {
        if (railIndex > 0) railIndex--;
    }
    layout.clear();
}

void HomeView::moveDown() {
    if (state != HomeState::READY) return;
    if (zone == Zone::RAIL) {
        if (railIndex < 5) railIndex++;
    } else if (zone == Zone::ACTIONS) {
        zone = Zone::CARDS;
    }
    // nell'ultima riga non si va piu' in basso: nessun avvolgimento
    layout.clear();
}

// ------------------------------------------------------------------ tocco

/** Il tocco arriva in coordinate di finestra; i rettangoli sono in unita' di progetto. */
bool HomeView::hitRect(const char* name, int nth, float pad) const {
    for (const Rect& r : layout) {
        if (std::strcmp(r.name, name) != 0) continue;
        if (nth-- > 0) continue;
        return tapX >= r.x - pad && tapX <= r.x + r.w + pad && tapY >= r.y - pad && tapY <= r.y + r.h + pad;
    }
    return false;
}

void HomeView::tapAt(float wx, float wy) {
    if (drawW <= 0 || drawH <= 0) return;
    tapX = (wx - drawX) * DW / drawW;
    tapY = (wy - drawY) * DH / drawH;

    if (state != HomeState::READY) {
        // gli stati di errore hanno un solo pulsante sotto il testo
        if (noticeButton.name && tapX >= noticeButton.x && tapX <= noticeButton.x + noticeButton.w &&
            tapY >= noticeButton.y && tapY <= noticeButton.y + noticeButton.h) {
            if (state == HomeState::ERROR && onPrimary) onPrimary();
            else if (state == HomeState::OFFLINE && onSecondary) onSecondary();
        }
        return;
    }

    // barra laterale: i pulsanti sono 44 px, l'area di tocco si allarga
    for (int i = 0; i < 6; i++) {
        if (!hitRect("rail.button", i, 14)) continue;
        bool again = zone == Zone::RAIL && railIndex == i;
        zone      = Zone::RAIL;
        railIndex = i;
        if (again) activate();
        layout.clear();
        return;
    }

    // pulsanti dell'hero: qui il tocco agisce subito, come un dito su un pulsante
    if (hitRect("btn.primary", 0, 6)) {
        zone        = Zone::ACTIONS;
        actionIndex = 0;
        activate();
        layout.clear();
        return;
    }
    if (hitRect("btn.ghost", 0, 6)) {
        zone        = Zone::ACTIONS;
        actionIndex = 1;
        activate();
        layout.clear();
        return;
    }

    for (int i = 0; i < (int)feed.cards.size(); i++) {
        if (!hitRect("card", i, 6)) continue;
        bool again = zone == Zone::CARDS && cardIndex == i;
        zone       = Zone::CARDS;
        cardIndex  = i;
        heroTitle    = feed.cards[i].title;
        heroSynopsis = feed.cards[i].synopsis;
        if (again) activate();  // secondo tocco sulla stessa carta: la apre
        layout.clear();
        return;
    }
}

void HomeView::activate() {
    switch (state) {
        case HomeState::READY:
            if (zone == Zone::RAIL) {
                if (onRail) onRail(railIndex);
            } else if (zone == Zone::ACTIONS) {
                if (actionIndex == 0) {
                    if (onPrimary) onPrimary();
                } else if (onSecondary)
                    onSecondary();
            } else if (cardIndex < (int)feed.cards.size() && onCard) {
                onCard(feed.cards[cardIndex]);
            }
            break;
        case HomeState::ERROR:
            if (onPrimary) onPrimary();  // riprova
            break;
        case HomeState::OFFLINE:
            if (onSecondary) onSecondary();  // vai agli scaricati
            break;
        default: break;
    }
}

// ------------------------------------------------------------------ disegno

void HomeView::draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style,
                    brls::FrameContext* ctx) {
    // animazione del focus: inseguimento esponenziale, ~0.18s come la transizione del mock
    brls::Time now = brls::getCPUTimeUsec();
    float dt       = lastTime ? std::min(0.1f, (float)(now - lastTime) / 1e6f) : 0.016f;
    lastTime       = now;
    float k        = 1.0f - std::exp(-dt / 0.09f);
    for (int i = 0; i < 8; i++) {
        float want = (state == HomeState::READY && zone == Zone::CARDS && i == cardIndex) ? 1.0f : 0.0f;
        scale[i] += (want - scale[i]) * k;
    }
    for (int i = 0; i < 6; i++) {
        float want = (state == HomeState::READY && zone == Zone::RAIL && i == railIndex) ? 1.0f : 0.0f;
        railGlow[i] += (want - railGlow[i]) * k;
    }
    for (int i = 0; i < 2; i++) {
        float want = (state == HomeState::READY && zone == Zone::ACTIONS && i == actionIndex) ? 1.0f : 0.0f;
        btnGlow[i] += (want - btnGlow[i]) * k;
    }

    drawX = x;
    drawY = y;
    drawW = width;
    drawH = height;
    float s = width / DW;
    nvgSave(vg);
    nvgScissor(vg, x, y, width, height);
    nvgTranslate(vg, x, y);
    nvgScale(vg, s, s);
#ifdef POC_SCREENSHOT
    // Solo per la cattura: sposta il contenuto in spazio dispositivo. Serve a comporre i fotogrammi
    // 1080p a riquadri, perche' Ryujinx in modalita' docked rasterizza solo i primi 480 px.
    nvgTranslate(vg, -(float)gPocPanX, 0.0f);
#endif

    if (layout.empty()) updateLayout(vg);

    drawBackdrop(vg);
    drawRail(vg);
    if (state == HomeState::READY) {
        drawHero(vg);
        drawRow(vg);
        drawDots(vg);
    } else if (state == HomeState::LOADING) {
        drawLoading(vg);
    } else if (state == HomeState::EMPTY) {
        drawNotice(vg, tr("La tua libreria e' vuota"), tr("Aggiungi un anime ai preferiti per ritrovarlo qui."),
                   tr("Sfoglia le sorgenti"));
    } else if (state == HomeState::ERROR) {
        drawNotice(vg, tr("Bangumi non raggiungibile"), tr("Controlla la connessione e riprova fra poco."),
                   tr("Riprova"));
    } else if (state == HomeState::OFFLINE) {
        drawNotice(vg, tr("Sei offline"), tr("I contenuti online non sono disponibili: puoi guardare gli episodi gia' scaricati."),
                   tr("Vai ai scaricati"));
    }
    drawHint(vg);

    if (overlay) {
        drawText(vg, DW - 56 - 150, 40, 20, withAlpha(C_WHITE, 0.85f), "1920x1080  design space", nullptr, 500);
        char buf[64];
        snprintf(buf, sizeof(buf), "scale %.3f", s);
        drawText(vg, DW - 56 - 150, 70, 20, withAlpha(C_WHITE, 0.85f), buf, nullptr, 500);
    }

    nvgRestore(vg);
}

void HomeView::drawBackdrop(NVGcontext* vg) {
    nvgBeginPath(vg);
    nvgRect(vg, 0, 0, DW, DH);
    nvgFillColor(vg, nvgRGB(8, 8, 12));
    nvgFill(vg);

    // linear-gradient(115deg,#05060a,#0a1420 38%,#10242c 62%,#0b1118)
    Stop base[4] = {{0.0f, nvgRGB(5, 6, 10)},
                    {0.38f, nvgRGB(10, 20, 32)},
                    {0.62f, nvgRGB(16, 36, 44)},
                    {1.0f, nvgRGB(11, 17, 24)}};
    fillStopsLine(vg, 0, 0, DW, DH, 115.0f, base, 4);

    nvgSave(vg);
    nvgScissor(vg, 0, 0, DW, DH);
    glowEllipse(vg, DW * 0.78f, DH * 0.42f, 900 * 0.62f, 620 * 0.62f, 0.0f, 1.0f, nvgRGBA(64, 190, 160, 56));
    glowEllipse(vg, DW * 0.58f, DH * 0.18f, 700 * 0.60f, 500 * 0.60f, 0.0f, 1.0f, nvgRGBA(120, 90, 220, 46));
    glowEllipse(vg, DW * 0.86f, DH * 0.50f, 1200 * 0.60f, 700 * 0.60f, 0.0f, 1.0f, nvgRGBA(40, 220, 180, 26));

    // righe verticali sottilissime del ::after
    nvgBeginPath(vg);
    for (float lx = 0; lx < DW; lx += 90) nvgRect(vg, lx, 0, 1, DH);
    nvgFillColor(vg, nvgRGBA(255, 255, 255, 5));
    nvgFill(vg);

    // scrim: due gradienti, orizzontale e verticale
    Stop h[5] = {{0.0f, nvgRGBA(0, 0, 0, 255)},
                 {0.26f, nvgRGBA(0, 0, 0, 235)},
                 {0.44f, nvgRGBA(0, 0, 0, 168)},
                 {0.62f, nvgRGBA(0, 0, 0, 46)},
                 {0.76f, nvgRGBA(0, 0, 0, 0)}};
    fillStopsH(vg, 0, 0, DW, DH, h, 5);
    // linear-gradient(0deg,#000 0%,rgba(0,0,0,.55) 16%,transparent 36%) rovesciata in p dall'alto
    Stop v[4] = {{0.0f, nvgRGBA(0, 0, 0, 0)},
                 {0.64f, nvgRGBA(0, 0, 0, 0)},
                 {0.84f, nvgRGBA(0, 0, 0, 140)},
                 {1.0f, nvgRGBA(0, 0, 0, 255)}};
    fillStopsV(vg, 0, 0, DW, DH, v, 4);
    nvgRestore(vg);
}

void HomeView::drawRail(NVGcontext* vg) {
    for (int i = 0; i < 6; i++) {
        float bx = RAIL_X, by = railButtonY(i);
        float g  = railGlow[i];
        if (g > 0.01f) {
            nvgBeginPath(vg);
            nvgRoundedRect(vg, bx, by, RAIL_BTN, RAIL_BTN, 12);
            nvgFillColor(vg, nvgRGBA(255, 255, 255, (int)(26 * g)));
            nvgFill(vg);
        }
        NVGcolor col = nvgLerpRGBA(C_MUTE, C_WHITE, g);
        strokeIcon(vg, RAIL_ICON[i], bx + RAIL_BTN * 0.5f, by + RAIL_BTN * 0.5f, RAIL_ICON_SIZE, col, 1.8f);
        if (g > 0.5f) {
            // anello di focus, 4px come da specifica
            nvgBeginPath(vg);
            nvgRoundedRect(vg, bx - RING * 0.5f, by - RING * 0.5f, RAIL_BTN + RING, RAIL_BTN + RING, 14);
            nvgStrokeColor(vg, withAlpha(C_WHITE, 0.9f * (g - 0.5f) * 2.0f));
            nvgStrokeWidth(vg, RING);
            nvgStroke(vg);
        }
    }
}

void HomeView::drawHero(NVGcontext* vg) {
    const home::Hero& h = feed.hero;

    // eyebrow
    drawTracked(vg, COPY_X, COPY_TOP + 20, 20, C_ACCENT, h.eyebrow, 20 * 0.18f);

    // H1 (62/1.12, peso 750)
    float hy = COPY_TOP + 28 + 14;  // eyebrow 28 + margine 14
    auto titleLines = breakLines(vg, heroTitle, 62, COPY_W, 2);
    for (size_t i = 0; i < titleLines.size(); i++)
        drawText(vg, COPY_X, hy + 62 * 1.12f * (float)i + 62 * 0.86f, 62, C_TEXT, titleLines[i].c_str(), nullptr, 750);
    float titleH = 62 * 1.12f * (float)std::max<size_t>(1, titleLines.size());
    float metaY  = hy + titleH + 16;

    // meta: valutazione + tre voci, separate da un punto
    {
        std::string items[4] = {"\xE2\x98\x85 " + h.rating + "/10", h.air, h.total, h.season};
        float size = 27, gap = 26;
        auto widthOf = [&](float sz, float gp) {
            float w = 0;
            for (int i = 0; i < 4; i++) {
                if (i) w += gp;
                if (i) w += 15;  // punto + margine
                w += textWidth(vg, sz, items[i].c_str());
            }
            return w;
        };
        while (widthOf(size, gap) > COPY_W && size > 22) {
            size -= 1;
            gap = std::max(16.0f, gap - 1);
        }
        float cy = metaY + 38;  // il mock lascia una fascia alta 76: testo centrato
        float bx = COPY_X;
        for (int i = 0; i < 4; i++) {
            if (i) {
                nvgBeginPath(vg);
                nvgCircle(vg, bx + 2.5f, cy, 2.5f);
                nvgFillColor(vg, nvgRGB(102, 102, 102));
                nvgFill(vg);
                bx += 15;
            }
            NVGcolor col = i == 0 ? C_STAR : C_DIM;
            drawText(vg, bx, baselineForCenter(vg, size, cy), size, col, items[i].c_str(), nullptr,
                     i == 0 ? 700 : 500);
            bx += textWidth(vg, size, items[i].c_str()) + (i ? gap : gap);
        }
    }

    // sinossi, massimo 4 righe
    float synY = metaY + 76 + 22;
    auto lines = breakLines(vg, heroSynopsis, 29, COPY_W, 4);
    for (size_t i = 0; i < lines.size(); i++)
        drawText(vg, COPY_X, synY + 29 * 1.5f * (float)i + 29 * 0.8f, 29, C_SOFT, lines[i].c_str());

    // pulsanti
    float actionsY = synY + 29 * 1.5f * 4 + 30;
    {
        std::string primaryText   = tr("Guarda ora");
        std::string secondaryText = tr("Palinsesto");
        float pad = 30, iconSz = 26, iconGap = 12, fontSize = 28;
        float pw = pad * 2 + iconSz + iconGap + textWidth(vg, fontSize, primaryText.c_str());
        float gw = pad * 2 + iconSz + iconGap + textWidth(vg, fontSize, secondaryText.c_str()) + 2;
        float ph = 60, gh = 62;
        float bandCenter = actionsY + gh * 0.5f;

        // primario
        {
            float bx = COPY_X, by = bandCenter - ph * 0.5f;
            float g  = btnGlow[0];
            nvgBeginPath(vg);
            nvgRoundedRect(vg, bx, by, pw, ph, 12);
            nvgFillColor(vg, nvgLerpRGBA(C_ACCENT, C_ACC_HI, g));
            nvgFill(vg);
            if (g > 0.01f) {
                nvgBeginPath(vg);
                nvgRoundedRect(vg, bx - 2, by - 2, pw + 4, ph + 4, 14);
                nvgStrokeColor(vg, withAlpha(C_WHITE, 0.9f * g));
                nvgStrokeWidth(vg, RING);
                nvgStroke(vg);
            }
            // triangolo play
            float ix = bx + pad + 5, iy = by + ph * 0.5f;
            nvgBeginPath(vg);
            nvgMoveTo(vg, ix - 5, iy - 10);
            nvgLineTo(vg, ix + 12, iy);
            nvgLineTo(vg, ix - 5, iy + 10);
            nvgClosePath(vg);
            nvgFillColor(vg, C_INK);
            nvgFill(vg);
            drawText(vg, bx + pad + iconSz + iconGap, baselineForCenter(vg, fontSize, by + ph * 0.5f), fontSize,
                     C_INK, primaryText.c_str(), nullptr, 650);
        }
        // secondario
        {
            float bx = COPY_X + pw + 16, by = bandCenter - gh * 0.5f;
            float g  = btnGlow[1];
            nvgBeginPath(vg);
            nvgRoundedRect(vg, bx, by, gw, gh, 12);
            nvgFillColor(vg, nvgLerpRGBA(nvgRGBA(255, 255, 255, 20), nvgRGBA(255, 255, 255, 36), g));
            nvgFill(vg);
            nvgStrokeColor(vg, nvgRGBA(255, 255, 255, 31));
            nvgStrokeWidth(vg, 1);
            nvgStroke(vg);
            if (g > 0.01f) {
                nvgBeginPath(vg);
                nvgRoundedRect(vg, bx - 1.5f, by - 1.5f, gw + 3, gh + 3, 14);
                nvgStrokeColor(vg, withAlpha(C_WHITE, 0.55f * g));
                nvgStrokeWidth(vg, RING);
                nvgStroke(vg);
            }
            strokeIcon(vg, Icon::CALENDAR, bx + pad + 13, by + gh * 0.5f, 26, C_WHITE, 2.0f);
            drawText(vg, bx + pad + iconSz + iconGap, baselineForCenter(vg, fontSize, by + gh * 0.5f), fontSize,
                     C_WHITE, secondaryText.c_str(), nullptr, 650);
        }
    }
}

void HomeView::drawRow(NVGcontext* vg) {
    float rowH = 48 + 16 + CARD_H;  // intestazione + margine + carte
    float rowY = DH - ROW_BOTTOM - rowH;
    float cardsY = rowY + 48 + 16;

    drawText(vg, ROW_X, rowY + 48 * 0.5f + 34 * 0.36f, 34, C_TEXT, feed.rowTitle.c_str(), nullptr, 700);
    {
        float w = textWidth(vg, 22, feed.rowMore.c_str());
        drawText(vg, DW - ROW_RIGHT - w, rowY + 48 * 0.5f + 22 * 0.36f + 3, 22, C_MUTE, feed.rowMore.c_str());
    }

    for (int i = 0; i < (int)feed.cards.size() && i < 8; i++) {
        const home::Card& c = feed.cards[i];
        float cx = ROW_X + i * (CARD_W + CARD_GAP);
        float g  = scale[i];
        float k  = 1.0f + (FOCUS_SCALE - 1.0f) * g;
        float w  = CARD_W * k, hh = CARD_H * k;
        float bx = cx - (w - CARD_W) * 0.5f, by = cardsY - (hh - CARD_H) * 0.5f;

        if (g > 0.01f) {
            // ombra morbida sotto la carta a fuoco
            nvgBeginPath(vg);
            nvgRoundedRect(vg, bx + 2, by + 18 * g, w, hh, CARD_R);
            nvgFillColor(vg, nvgRGBA(0, 0, 0, (int)(140 * g)));
            nvgFill(vg);
        }

        drawArt(vg, bx, by, w, hh, CARD_R, c.art);

        if (!c.badge.empty()) {
            float fs = 17, padX = 9, padY = 4;
            float tw = textWidth(vg, fs, c.badge.c_str());
            float bw = tw + padX * 2, bh = fs + padY * 2 + 4;
            nvgBeginPath(vg);
            nvgRoundedRect(vg, bx + 12, by + 12, bw, bh, 7);
            nvgFillColor(vg, nvgRGBA(0, 0, 0, 140));
            nvgFill(vg);
            drawText(vg, bx + 12 + padX, baselineForCenter(vg, fs, by + 12 + bh * 0.5f), fs, C_WHITE,
                     c.badge.c_str(), nullptr, 700);
        }

        {
            float fs = 23 * (1.0f + (24.0f / 23.0f - 1.0f) * g);
            auto lines = breakLines(vg, c.title, fs, w - 28, 2);
            float lineH = fs * 1.25f;
            float ty    = by + hh - 12 - lineH * (float)lines.size();
            for (size_t j = 0; j < lines.size(); j++)
                drawText(vg, bx + 14, ty + lineH * (float)j + fs * 0.82f, fs, C_WHITE, lines[j].c_str(), nullptr,
                         650);
        }

        if (c.progress > 0) {
            nvgBeginPath(vg);
            nvgRect(vg, bx, by + hh - 5, w, 5);
            nvgFillColor(vg, nvgRGBA(255, 255, 255, 46));
            nvgFill(vg);
            nvgBeginPath(vg);
            nvgRect(vg, bx, by + hh - 5, w * c.progress, 5);
            nvgFillColor(vg, C_ACCENT);
            nvgFill(vg);
        }

        if (g > 0.01f) {
            nvgBeginPath(vg);
            nvgRoundedRect(vg, bx - RING * 0.5f, by - RING * 0.5f, w + RING, hh + RING, CARD_R + 2);
            nvgStrokeColor(vg, withAlpha(C_WHITE, g));
            nvgStrokeWidth(vg, RING);
            nvgStroke(vg);
        }
    }
}

void HomeView::drawDots(NVGcontext* vg) {
    const int n = 9;
    float bx = COPY_X, by = DH - DOTS_BOTTOM - 4;
    for (int i = 0; i < n; i++) {
        float w = i == 0 ? 34 : 26;
        nvgBeginPath(vg);
        nvgRoundedRect(vg, bx, by, w, 4, 2);
        nvgFillColor(vg, i == 0 ? C_WHITE : nvgRGBA(255, 255, 255, 71));
        nvgFill(vg);
        bx += w + 10;
    }
}

void HomeView::drawHint(NVGcontext* vg) {
    struct Hint {
        const char* key;
        std::string label;
    };
    Hint hints[3] = {{"A", tr("Riproduci")}, {"Y", tr("Preferiti")}, {"B", tr("Indietro")}};

    float fs = 22, kfs = 20, gap = 18, chipGap = 10;
    float total = 0;
    for (int i = 0; i < 3; i++) {
        float kw = textWidth(vg, kfs, hints[i].key) + 18;
        total += kw + chipGap + textWidth(vg, fs, hints[i].label.c_str());
        if (i) total += gap;
    }
    float bx  = DW - HINT_RIGHT - total;
    float cy  = DH - HINT_BOTTOM - 30 * 0.5f;  // fascia alta 30 come nel mock
    for (int i = 0; i < 3; i++) {
        float kw = textWidth(vg, kfs, hints[i].key) + 18;
        nvgBeginPath(vg);
        nvgRoundedRect(vg, bx, cy - 18, kw, 36, 6);
        nvgFillColor(vg, nvgRGBA(255, 255, 255, 31));
        nvgFill(vg);
        nvgStrokeColor(vg, nvgRGBA(255, 255, 255, 41));
        nvgStrokeWidth(vg, 1);
        nvgStroke(vg);
        drawText(vg, bx + 9, baselineForCenter(vg, kfs, cy), kfs, nvgRGB(185, 185, 194), hints[i].key);
        bx += kw + chipGap;
        drawText(vg, bx, baselineForCenter(vg, fs, cy), fs, nvgRGB(185, 185, 194), hints[i].label.c_str());
        bx += textWidth(vg, fs, hints[i].label.c_str()) + gap;
    }
}

void HomeView::drawLoading(NVGcontext* vg) {
    // scheletro: stessa impaginazione, barre al posto dei testi
    float pulse = 0.5f + 0.5f * std::sin((float)brls::getCPUTimeUsec() / 1e6f * 2.2f);
    NVGcolor bar = nvgRGBA(255, 255, 255, (int)(18 + 14 * pulse));
    auto rect    = [&](float x, float y, float w, float h, float r) {
        nvgBeginPath(vg);
        nvgRoundedRect(vg, x, y, w, h, r);
        nvgFillColor(vg, bar);
        nvgFill(vg);
    };

    rect(COPY_X, COPY_TOP, 220, 20, 10);
    rect(COPY_X, COPY_TOP + 42, COPY_W * 0.82f, 58, 12);
    rect(COPY_X, COPY_TOP + 118, 320, 26, 13);
    float sy = COPY_TOP + 178;
    for (int i = 0; i < 4; i++) rect(COPY_X, sy + i * 43.5f, COPY_W * (i == 3 ? 0.55f : 1.0f), 24, 8);
    rect(COPY_X, sy + 4 * 43.5f + 30, 212, 60, 12);
    rect(COPY_X + 228, sy + 4 * 43.5f + 29, 242, 62, 12);

    float rowY   = DH - ROW_BOTTOM - (48 + 16 + CARD_H);
    float cardsY = rowY + 64;
    rect(ROW_X, rowY + 4, 140, 40, 10);
    for (int i = 0; i < 7; i++) {
        float cx = ROW_X + i * (CARD_W + CARD_GAP);
        rect(cx, cardsY, CARD_W, CARD_H, CARD_R);
    }
    std::string loading = tr("Caricamento...");
    drawText(vg, COPY_X, DH - DOTS_BOTTOM - 16, 20, withAlpha(C_MUTE, 0.9f), loading.c_str(), nullptr, 500);
}

void HomeView::drawNotice(NVGcontext* vg, const std::string& title, const std::string& text,
                          const std::string& action) {
    float w = 960, h = 380;
    float x = (DW - w) * 0.5f;
    float y = (DH - h) * 0.5f - 40;

    nvgBeginPath(vg);
    nvgRect(vg, 0, 0, DW, DH);
    nvgFillColor(vg, nvgRGBA(0, 0, 0, 120));
    nvgFill(vg);

    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, y, w, h, 22);
    nvgFillColor(vg, nvgRGBA(255, 255, 255, 16));
    nvgFill(vg);
    nvgStrokeColor(vg, nvgRGBA(255, 255, 255, 31));
    nvgStrokeWidth(vg, 1);
    nvgStroke(vg);

    // simbolo: cerchio con la prima lettera dello stato
    nvgBeginPath(vg);
    nvgCircle(vg, DW * 0.5f, y + 86, 34);
    nvgFillColor(vg, nvgRGBA(192, 172, 241, 40));
    nvgFill(vg);
    strokeIcon(vg, state == HomeState::OFFLINE ? Icon::CALENDAR : Icon::STAR, DW * 0.5f, y + 86, 34, C_ACCENT,
               2.0f);

    float tw = textWidth(vg, 44, title.c_str());
    drawText(vg, DW * 0.5f - tw * 0.5f, y + 178, 44, C_TEXT, title.c_str(), nullptr, 700);

    auto lines = breakLines(vg, text, 26, w - 160, 2);
    for (size_t i = 0; i < lines.size(); i++) {
        float lw = textWidth(vg, 26, lines[i].c_str());
        drawText(vg, DW * 0.5f - lw * 0.5f, y + 232 + 26 * 1.5f * (float)i, 26, C_DIM, lines[i].c_str());
    }

    float bw = 60 + textWidth(vg, 28, action.c_str());
    float bx = DW * 0.5f - bw * 0.5f, by = y + h - 108;
    noticeButton = Rect{"notice.action", bx, by, bw, 60};
    nvgBeginPath(vg);
    nvgRoundedRect(vg, bx, by, bw, 60, 12);
    nvgFillColor(vg, C_ACCENT);
    nvgFill(vg);
    drawText(vg, bx + 30, baselineForCenter(vg, 28, by + 30), 28, C_INK, action.c_str(), nullptr, 650);
}

// ------------------------------------------------------------------ rettangoli di riferimento

void HomeView::updateLayout(NVGcontext* vg) {
    layout.clear();
    auto rec = [&](const char* name, float x, float y, float w, float h) { layout.push_back({name, x, y, w, h}); };

    rec("stage", 0, 0, DW, DH);
    for (int i = 0; i < 6; i++) rec("rail.button", RAIL_X, railButtonY(i), RAIL_BTN, RAIL_BTN);
    rec("copy", COPY_X, COPY_TOP, COPY_W, 491.4f);

    float hy     = COPY_TOP + 42;
    auto titleLines = breakLines(vg, heroTitle, 62, COPY_W, 2);
    float titleH = 62 * 1.12f * (float)std::max<size_t>(1, titleLines.size());
    rec("eyebrow", COPY_X, COPY_TOP, COPY_W, 28);
    rec("h1", COPY_X, hy, COPY_W, titleH);
    rec("meta", COPY_X, hy + titleH + 16, COPY_W, 76);
    float synY = hy + titleH + 16 + 76 + 22;
    rec("synopsis", COPY_X, synY, COPY_W, 29 * 1.5f * 4);
    float actionsY = synY + 29 * 1.5f * 4 + 30;
    rec("actions", COPY_X, actionsY, COPY_W, 62);

    std::string primaryText   = tr("Guarda ora");
    std::string secondaryText = tr("Palinsesto");
    float pw = 60 + 26 + 12 + textWidth(vg, 28, primaryText.c_str());
    float gw = 60 + 26 + 12 + textWidth(vg, 28, secondaryText.c_str()) + 2;
    rec("btn.primary", COPY_X, actionsY + 1, pw, 60);
    rec("btn.ghost", COPY_X + pw + 16, actionsY, gw, 62);

    float rowH   = 48 + 16 + CARD_H;
    float rowY   = DH - ROW_BOTTOM - rowH;
    float cardsY = rowY + 64;
    rec("row", ROW_X, rowY, DW - ROW_X - ROW_RIGHT, rowH);
    rec("row.head", ROW_X, rowY, DW - ROW_X - ROW_RIGHT, 48);
    rec("cards", ROW_X, cardsY, DW - ROW_X - ROW_RIGHT, CARD_H);
    for (int i = 0; i < (int)feed.cards.size() && i < 8; i++) {
        float k  = (zone == Zone::CARDS && i == cardIndex) ? FOCUS_SCALE : 1.0f;
        float w  = CARD_W * k, hh = CARD_H * k;
        float cx = ROW_X + i * (CARD_W + CARD_GAP);
        rec("card", cx - (w - CARD_W) * 0.5f, cardsY - (hh - CARD_H) * 0.5f, w, hh);
    }
    rec("dots", COPY_X, DH - DOTS_BOTTOM - 4, 322, 4);
    {
        // stessa larghezza calcolata da drawHint: tasti + etichette
        const char* keys[3]   = {"A", "Y", "B"};
        std::string labels[3] = {tr("Riproduci"), tr("Preferiti"), tr("Indietro")};
        float total = 0;
        for (int i = 0; i < 3; i++) {
            if (i) total += 18;
            total += textWidth(vg, 20, keys[i]) + 18 + 10 + textWidth(vg, 22, labels[i].c_str());
        }
        rec("hint", DW - HINT_RIGHT - total, DH - HINT_BOTTOM - 30, total, 30);
    }
}
