#pragma once

#include <borealis.hpp>

#include <functional>
#include <string>
#include <vector>

/** Stati della home. In P1.5 il feed e' finto: gli stati servono a definire e verificare
 *  l'aspetto, i segnali veri (Bangumi, rete) arrivano con P2. */
enum class HomeState { READY, LOADING, EMPTY, ERROR, OFFLINE };

namespace home {

struct Card {
    std::string title;
    std::string badge;     // vuoto = nessun angolo
    std::string synopsis;  // mostrata nell'hero quando la carta ha il focus
    float progress = 0.f;  // 0..1, 0 = nessuna barra
    int art = 0;           // tavolozza segnaposto 0..6 (niente poster con copyright)
};

struct Hero {
    std::string eyebrow;
    std::string title;
    std::string rating;    // "7.0"
    std::string air;       // "in onda, ep. 09"
    std::string total;     // "12 episodi previsti"
    std::string season;    // "ottobre 2026"
    std::string synopsis;
};

struct Feed {
    Hero hero;
    std::string rowTitle;
    std::string rowMore;
    std::vector<Card> cards;
};

/** Feed segnaposto con la stessa composizione di home-mock.html. */
Feed demoFeed();

}  // namespace home

/**
 * Home a schermo intero in stile izuko: disegnata interamente a mano in uno spazio di
 * progetto 1920x1080 (lo stesso del mock), quindi scalata sulla dimensione reale della
 * vista. Il parco di focus e' gestito qui dentro: borealis non ha scale per vista e la
 * sua navigazione e' per indice, non geometrica.
 */
class HomeView : public brls::Box {
  public:
    HomeView();
    ~HomeView() override;

    void setState(HomeState s);
    HomeState getState() const { return state; }

    void setFeed(const home::Feed& f);
    const home::Feed& getFeed() const { return feed; }

    /** voce della barra laterale premuta (0..5) */
    std::function<void(int)> onRail;
    /** pulsante primario dell'hero, secondario, carta */
    std::function<void()> onPrimary;
    std::function<void()> onSecondary;
    std::function<void(const home::Card&)> onCard;

    /** mostra FPS e bordi di riferimento (diagnostica) */
    void setOverlay(bool on) { overlay = on; }

    brls::View* getDefaultFocus() override { return this; }
    void draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style,
              brls::FrameContext* ctx) override;
    void onFocusGained() override;
    void onFocusLost() override;

    /** rettangoli calcolati nell'ultimo disegno, in coordinate di progetto: usati dal
     *  confronto con il mock e dalla diagnostica */
    struct Rect {
        const char* name;
        float x, y, w, h;
    };
    const std::vector<Rect>& getLayout() const { return layout; }

    /** geometria dell'ultimo disegno, in unita' di contenuto (diagnostica) */
    float drawX = 0, drawY = 0, drawW = 0, drawH = 0;

    /** tocco: coordinate di finestra, come arrivano dal pannello. Instrada su barra, pulsanti
     *  o carte; con lo stesso elemento gia' a fuoco equivale a premerlo. */
    void tapAt(float wx, float wy);

#ifdef POC_SCREENSHOT
    /** Solo per le catture in emulatore: porta il fuoco su zona (0 barra, 1 pulsanti, 2 carte)
     *  e indice, come farebbe il telecomando. */
    void pocFocus(int zoneIndex, int index);
    /** Come un dito al centro della carta `i`: passa per tapAt, quindi prova tutto il percorso. */
    void pocTouchCard(int i);
    /** Valore corrente dell'animazione di fuoco della carta `i` (0..1), per misurare la transizione. */
    float pocCardScale(int i) const;
    /** Preme un tasto di direzione come il telecomando: 0 sinistra, 1 destra, 2 su, 3 giu'. */
    void pocPress(int dir);
    int pocZone() const { return (int)zone; }  // 0 barra, 1 pulsanti, 2 carte
    int pocIndex() const { return zone == Zone::RAIL ? railIndex : zone == Zone::ACTIONS ? actionIndex : cardIndex; }
#endif

  private:
    enum class Zone { RAIL, ACTIONS, CARDS };

    void moveLeft();
    void moveRight();
    void moveUp();
    void moveDown();
    void activate();
    bool hitRect(const char* name, int nth, float pad) const;
    void updateLayout(NVGcontext* vg);
    void drawReady(NVGcontext* vg);
    void drawLoading(NVGcontext* vg);
    void drawNotice(NVGcontext* vg, const std::string& title, const std::string& text, const std::string& action);
    void drawBackdrop(NVGcontext* vg);
    void drawRail(NVGcontext* vg);
    void drawHero(NVGcontext* vg);
    void drawRow(NVGcontext* vg);
    void drawDots(NVGcontext* vg);
    void drawHint(NVGcontext* vg);

    home::Feed feed;
    HomeState state = HomeState::READY;

    Zone zone = Zone::CARDS;
    int railIndex  = 0;
    int actionIndex = 0;
    int cardIndex  = 0;

    // animazione del focus
    float scale[8]  = {0};
    float glow[8]   = {0};
    float railGlow[6] = {0};
    float btnGlow[2]  = {0};
    float lastTime  = 0;

    bool overlay = false;
    std::vector<Rect> layout;
    float tapX = 0, tapY = 0;   // ultimo tocco, in coordinate di progetto
    Rect noticeButton{nullptr, 0, 0, 0, 0};  // pulsante unico degli stati di errore, calcolato nel disegno
    std::string heroTitle;      // titolo mostrato nell'hero (cambia con la carta)
    std::string heroSynopsis;
};
