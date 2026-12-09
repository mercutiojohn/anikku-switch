#include "util/screenshot.hpp"

#ifdef POC_SCREENSHOT

#include <borealis.hpp>
#include <glad/glad.h>
#include <borealis/core/video.hpp>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "view/home_view.hpp"

extern int gPocPanX;

namespace {

HomeView* gView = nullptr;
bool gDone      = false;
bool gDiagDone  = false;
int gFrame      = 0;
int gStep       = 0;
int gStepFrame  = 0;
int gTile       = 0;
int gTiles      = 0;  // deciso al primo fotogramma: alla creazione della vista la finestra non e' ancora quella finale
int gWait       = 0;
bool gTouchDone = false;

// misura della fluidita': si scartano i primi fotogrammi (avvio, caricamento risorse)
constexpr int WARMUP = 45;
std::vector<double> gDts;  // tempi fra fotogrammi dopo l'avvio, per i percentili
double gDtSum = 0;
double gMaxDt = 0;
int gDtCount  = 0;

std::chrono::steady_clock::time_point gPrev;

struct Step {
    int action;
    const char* name;
};

/** Ogni passo applica uno stato o sposta il fuoco, lascia assestare l'animazione e cattura. */
const Step STEPS[] = {
    {0, "01-ready"},  {1, "02-focus-card-3"}, {2, "03-focus-actions"}, {3, "04-focus-rail"},
    {4, "05-loading"}, {5, "06-empty"},       {6, "07-error"},         {7, "08-offline"},
    {8, "09-touch-card-5"}, {9, "10-focus-anim"},
};
constexpr int SETTLE    = 40;  // fotogrammi: l'inseguimento del fuoco ha costante 90 ms
constexpr int TILE_HOLD = 3;   // fotogrammi perche' un cambio di pan arrivi a schermo
constexpr int TILE_W    = 480; // larghezza utile per fotogramma in docked (vedi sotto)
constexpr int NSTEP     = (int)(sizeof(STEPS) / sizeof(STEPS[0]));
constexpr int TOUCH_STEP = 8;  // il tocco si applica a vista gia' disegnata
// la transizione di fuoco si registra solo in portatile: in docked il framebuffer e' tagliato a 480 px
constexpr int ANIM_STEP = 9;
constexpr int ANIM_N    = 10;  // fotogrammi consecutivi dopo lo spostamento del fuoco

FILE* openOut(const std::string& name) {
    for (const char* base : {"sdmc:/switch/anikku-switch/capture/", "sdmc:/switch/anikku-switch/", "sdmc:/"}) {
        FILE* f = fopen((std::string(base) + name).c_str(), "wb");
        if (f) return f;
    }
    return nullptr;
}

// transizione di fuoco registrata fotogramma per fotogramma: valori dell'animazione e tempi
std::vector<float> gAnimScale;
std::vector<double> gAnimMs;
std::chrono::steady_clock::time_point gAnimStart;

std::string tileName(const char* step, int tile, int tiles) {
    if (tiles == 1) return step;
    char buf[64];
    snprintf(buf, sizeof(buf), "%s-t%d", step, tile);
    return buf;
}

/** Trasla il disegno di `tile` riquadri verso sinistra. L'unita' e' quella di progetto: in docked
 *  il rapporto di progetto e' 1:1, quindi un riquadro equivale a TILE_W pixel di dispositivo. */
void setPan(int tile) {
    gPocPanX = tile * TILE_W;
}

void writeLayout(const std::string& name) {
    if (!gView) return;
    FILE* f = openOut(name + ".json");
    if (!f) return;
    const std::vector<HomeView::Rect>& rects = gView->getLayout();
    fprintf(f, "{\n  \"window\": [%u, %u],\n  \"rects\": [\n", brls::Application::windowWidth,
            brls::Application::windowHeight);
    for (size_t i = 0; i < rects.size(); i++) {
        fprintf(f, "    {\"name\": \"%s\", \"x\": %.1f, \"y\": %.1f, \"w\": %.1f, \"h\": %.1f}%s\n",
                rects[i].name, rects[i].x, rects[i].y, rects[i].w, rects[i].h,
                i + 1 < rects.size() ? "," : "");
    }
    fprintf(f, "  ]\n}\n");
    fclose(f);
}

void writeDiag(GLint vp[4], int w, int h) {
    auto* vc = brls::Application::getPlatform()->getVideoContext();
    if (FILE* f = openOut("diag.txt")) {
        fprintf(f,
                "viewport=%dx%d\nreadback=%dx%d\nwindow=%ux%u\nwindowScale=%.3f\ncontent=%.1fx%.1f\n"
                "pxRatio=%.3f\noriginal=%dx%d\ndrawable=%dx%d\ntiles=%d\n",
                vp[2], vp[3], w, h, brls::Application::windowWidth, brls::Application::windowHeight,
                brls::Application::windowScale, brls::Application::contentWidth,
                brls::Application::contentHeight, vc->getScaleFactor(), brls::Application::ORIGINAL_WINDOW_WIDTH,
                brls::Application::ORIGINAL_WINDOW_HEIGHT, w, h, gTiles);
        if (gView)
            fprintf(f, "view=%.1fx%.1f at %.1f,%.1f\n", gView->drawW, gView->drawH, gView->drawX, gView->drawY);
        fclose(f);
    }
}

const char* zoneName(int z) { return z == 0 ? "barra" : z == 1 ? "pulsanti" : "carte"; }

/** Percorre il parco di focus con i soli tasti di direzione: mostra quanti tasti servono
 *  per raggiungere ogni modulo e che ai bordi il fuoco si ferma invece di avvolgere. */
void writeFocusWalk() {
    if (!gView) return;
    FILE* f = openOut("focus.txt");
    if (!f) return;
    gView->setState(HomeState::READY);

    auto line = [&](const char* label, int n) {
        fprintf(f, "%-34s %2d -> %s[%d]\n", label, n, zoneName(gView->pocZone()), gView->pocIndex());
    };

    // raggiungibilita' dal fuoco iniziale (prima carta)
    gView->pocFocus(2, 0);
    gView->pocPress(2);
    line("carte -> pulsanti (su)", 1);
    gView->pocPress(2);
    line("carte -> barra (su x2)", 2);
    gView->pocFocus(2, 0);
    for (int i = 0; i < 6; i++) gView->pocPress(1);
    line("carte -> ultima carta (destra x6)", 6);
    gView->pocFocus(0, 0);
    for (int i = 0; i < 5; i++) gView->pocPress(3);
    line("barra -> ingranaggio (giu x5)", 5);

    // bordi: niente avvolgimento
    gView->pocFocus(2, 0);
    for (int i = 0; i < 3; i++) gView->pocPress(0);
    line("bordo sinistro carte (sinistra x3)", 3);
    gView->pocFocus(2, 6);
    for (int i = 0; i < 3; i++) gView->pocPress(1);
    line("bordo destro carte (destra x3)", 3);
    gView->pocFocus(2, 3);
    for (int i = 0; i < 3; i++) gView->pocPress(3);
    line("bordo inferiore carte (giu x3)", 3);
    gView->pocFocus(0, 0);
    for (int i = 0; i < 3; i++) gView->pocPress(2);
    line("bordo superiore barra (su x3)", 3);
    gView->pocFocus(0, 5);
    for (int i = 0; i < 3; i++) gView->pocPress(3);
    line("bordo inferiore barra (giu x3)", 3);
    gView->pocFocus(1, 1);
    for (int i = 0; i < 3; i++) gView->pocPress(1);
    line("bordo destro pulsanti (destra x3)", 3);

    fclose(f);
}

/** Formato grezzo: [larghezza, altezza] come uint32 seguiti dai pixel RGBA riga per riga *  dall'alto in basso. La conversione in PNG la fa scripts/rgba2png.py sull'host. */
void grab(const std::string& name) {
    GLint vp[4] = {0, 0, 0, 0};
    glGetIntegerv(GL_VIEWPORT, vp);
    int w = vp[2] > 0 ? vp[2] : (int)brls::Application::windowWidth;
    int h = vp[3] > 0 ? vp[3] : (int)brls::Application::windowHeight;
    if (w <= 0 || h <= 0 || w > 4096 || h > 4096) return;

    std::vector<unsigned char> px((size_t)w * (size_t)h * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());

    // OpenGL ha l'origine in basso a sinistra: si riscrive dall'alto verso il basso
    std::vector<unsigned char> rows(px.size());
    size_t stride = (size_t)w * 4;
    for (int y = 0; y < h; y++)
        std::memcpy(rows.data() + (size_t)y * stride, px.data() + (size_t)(h - 1 - y) * stride, stride);

    FILE* f = openOut(name + ".rgba");
    if (!f) return;
    unsigned head[2] = {(unsigned)w, (unsigned)h};
    fwrite(head, sizeof(head), 1, f);
    fwrite(rows.data(), 1, rows.size(), f);
    fclose(f);
    writeLayout(name);
    if (!gDiagDone) {
        gDiagDone = true;
        writeDiag(vp, w, h);
    }
}

void applyAction(int action) {
    if (!gView) return;
    switch (action) {
        case 0:
            gView->setState(HomeState::READY);
            gView->pocFocus(2, 0);
            break;
        case 1: gView->pocFocus(2, 2); break;
        case 2: gView->pocFocus(1, 0); break;
        case 3: gView->pocFocus(0, 3); break;
        case 4: gView->setState(HomeState::LOADING); break;
        case 5: gView->setState(HomeState::EMPTY); break;
        case 6: gView->setState(HomeState::ERROR); break;
        case 7: gView->setState(HomeState::OFFLINE); break;
        case 8:
            gView->setState(HomeState::READY);
            gView->pocFocus(2, 0);
            break;
        default: break;
    }
}

void finish() {
    gDone = true;
    FILE* f = openOut("fps.txt");
    if (f) {
        double avg = gDtCount > 0 ? gDtSum / gDtCount : 0;
        std::vector<double> d = gDts;
        std::sort(d.begin(), d.end());
        auto pct = [&](double p) { return d.empty() ? 0.0 : d[(size_t)(p * (double)(d.size() - 1))]; };
        int slow = 0, hitch = 0;
        for (double x : d) {
            if (x > 1.0 / 30.0) slow++;
            if (x > 1.0 / 20.0) hitch++;
        }
        fprintf(f,
                "frames=%d\nsamples=%d\navg_ms=%.2f\navg_fps=%.1f\nmin_fps=%.1f\np50_fps=%.1f\np95_fps=%.1f\n"
                "p99_fps=%.1f\nover_33ms=%d\nover_50ms=%d\nwindow=%ux%u\n",
                gFrame, gDtCount, avg * 1000.0, avg > 0 ? 1.0 / avg : 0.0, gMaxDt > 0 ? 1.0 / gMaxDt : 0.0,
                pct(0.50) > 0 ? 1.0 / pct(0.50) : 0.0, pct(0.95) > 0 ? 1.0 / pct(0.95) : 0.0,
                pct(0.99) > 0 ? 1.0 / pct(0.99) : 0.0, slow, hitch, brls::Application::windowWidth,
                brls::Application::windowHeight);
        fclose(f);
    }
    brls::Application::quit();
}

void writeAnim() {
    FILE* f = openOut("anim.txt");
    if (!f) return;
    fprintf(f, "samples=%d\ntarget=1.055\n", (int)gAnimScale.size());
    for (size_t i = 0; i < gAnimScale.size(); i++)
        fprintf(f, "f%d %.4f %.1f\n", (int)i + 1, gAnimScale[i], gAnimMs[i]);
    fclose(f);
}

/** La transizione di fuoco, fotogramma per fotogramma: sostituisce il video, che Ryujinx non
 *  produce. Solo in portatile, dove il framebuffer non e' tagliato a 480 px. */
void animHook() {
    if (brls::Application::windowWidth >= 1920) {
        gStep++;
        gStepFrame = 0;
        if (gStep >= NSTEP) finish();
        return;
    }
    if (gStepFrame == 0) {
        setPan(0);
        gView->setState(HomeState::READY);
        gView->pocFocus(2, 0);
        gAnimScale.clear();
        gAnimMs.clear();
    }
    gStepFrame++;
    if (gStepFrame <= SETTLE) return;

    int k = gStepFrame - SETTLE - 1;
    if (k == 0) {
        // ultimo fotogramma con la carta 0 a fuoco, poi lo spostamento sulla 5
        grab("10-focus-anim-f0");
        gView->pocFocus(2, 5);
        gAnimStart = std::chrono::steady_clock::now();
        return;
    }
    if (k > ANIM_N) {
        writeAnim();
        gStep++;
        gStepFrame = 0;
        if (gStep >= NSTEP) finish();
        return;
    }
    char name[64];
    snprintf(name, sizeof(name), "10-focus-anim-f%d", k);
    grab(name);
    gAnimScale.push_back(gView->pocCardScale(5));
    gAnimMs.push_back(std::chrono::duration<double>(std::chrono::steady_clock::now() - gAnimStart).count() * 1000.0);
}

}  // namespace

namespace capture {
void bindHome(HomeView* view) {
    gView = view;
    gPrev = std::chrono::steady_clock::now();
    brls::Logger::info("capture: sequenza delle prove avviata");
    writeFocusWalk();
}
}  // namespace capture

extern "C" void brls_capture_hook() {
    auto now  = std::chrono::steady_clock::now();
    double dt = std::chrono::duration<double>(now - gPrev).count();
    gPrev     = now;
    if (!gView || gDone) return;

    if (++gFrame > WARMUP && dt > 0 && gStep < ANIM_STEP) {
        gDtSum += dt;
        gDtCount++;
        gDts.push_back(dt);
        if (dt > gMaxDt) gMaxDt = dt;
    }

    if (gStep >= NSTEP) return;
    if (gStep == ANIM_STEP) {
        // le letture del framebuffer fermano il ciclo: il passo resta fuori dalle statistiche
        animHook();
        return;
    }
    if (gStepFrame == 0) {
        gTile = 0;
        gTouchDone = false;
        setPan(0);
        applyAction(STEPS[gStep].action);
    }
    gStepFrame++;
    if (gStep == TOUCH_STEP && !gTouchDone && gStepFrame >= 2) {
        // un fotogramma dopo l'azione: i rettangoli della vista sono quelli appena disegnati
        gTouchDone = true;
        gView->pocTouchCard(5);
    }
    if (gWait > 0) {
        gWait--;
        return;
    }
    if (gStepFrame <= SETTLE) return;

    if (gTiles <= 0) {
        // Ryujinx in docked rasterizza solo i primi TILE_W pixel di larghezza; in portatile il
        // fotogramma e' intero. Quindi: 1080p a riquadri, 720p in un colpo solo.
        gTiles = brls::Application::windowWidth >= 1920 ? (int)(brls::Application::windowWidth / TILE_W) : 1;
    }
    grab(tileName(STEPS[gStep].name, gTile, gTiles));
    gTile++;
    if (gTile < gTiles) {
        setPan(gTile);
        gWait = TILE_HOLD;
        return;
    }
    gStep++;
    gStepFrame = 0;
    if (gStep >= NSTEP) finish();
}

#endif  // POC_SCREENSHOT
