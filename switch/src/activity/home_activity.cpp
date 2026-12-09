#include "activity/home_activity.hpp"

#include <functional>
#include <string>
#include <utility>

#include "activity/main_activity.hpp"
#include "activity/source_picker.hpp"
#include "activity/update_activity.hpp"
#include "config.hpp"
#include "util/i18n.hpp"
#include "view/home_view.hpp"
#ifdef POC_SCREENSHOT
#include "util/screenshot.hpp"
#endif

namespace {

/** Le sezioni che esistono gia' restano raggiungibili dalla barra laterale: qui vengono
 *  aperte una alla volta, con l'intestazione standard (e quindi il pulsante Indietro). */
class TabHostActivity : public brls::Activity {
  public:
    TabHostActivity(std::string title, std::function<brls::View*()> make)
        : title(std::move(title)), make(std::move(make)) {}

    brls::View* createContentView() override {
        auto* frame = new brls::AppletFrame(make());
        frame->getAppletFrameItem()->title    = title;
        frame->getAppletFrameItem()->iconPath = BRLS_ASSET("icon/icon_96.png");
        return frame;
    }

  private:
    std::string title;
    std::function<brls::View*()> make;
};

void openTab(const std::string& title, std::function<brls::View*()> make) {
    brls::Application::pushActivity(new TabHostActivity(title, std::move(make)));
}

}  // namespace

brls::View* HomeActivity::createContentView() {
    auto* home = new HomeView();

    // Voci della barra, dall'alto: 我的 搜索 日历 追番 看过 设置.
    // P1.5: "我的" apre ancora la scheda a schede (cosi' Scaricati e Sorgenti restano
    // raggiungibili); P2 la sostituisce con il profilo Bangumi.
    home->onRail = [](int i) {
        switch (i) {
            case 0: brls::Application::pushActivity(new MainActivity()); break;
            case 1: openTab(tr("Cerca ovunque"), [] { return new SearchTab(); }); break;
            case 2: brls::Application::notify(tr("Il calendario arriva con Bangumi (P2)")); break;
            case 3: openTab(tr("Libreria"), [] { return new LibraryTab(); }); break;
            case 4: openTab(tr("Continua a guardare"), [] { return new HistoryTab(); }); break;
            case 5: openTab(tr("Impostazioni"), [] { return new SettingsTab(); }); break;
        }
    };
    // Senza fonti e senza lettore (P4) i due pulsanti dell'hero e le carte spiegano cosa manca.
    home->onPrimary   = [] { brls::Application::notify(tr("La riproduzione arriva con la Fase 4")); };
    home->onSecondary = [] { brls::Application::notify(tr("Il calendario arriva con Bangumi (P2)")); };
    home->onCard      = [](const home::Card& c) {
        brls::Application::notify(tr("{}: la scheda arriva con Bangumi (P2)", c.title));
    };
#ifdef POC_SCREENSHOT
    capture::bindHome(home);
#endif
    return home;
}

void HomeActivity::onContentAvailable() {
    // Stessi compiti di avvio della vecchia MainActivity: senza questa home diventerebbe
    // l'unica schermata e la scelta delle fonti al primo avvio non comparirebbe piu'.
    std::string notice = Config::instance().crashNotice;
    Config::instance().crashNotice.clear();
    if (!notice.empty()) {
        std::string text = tr("L'app si e' chiusa durante la riproduzione. Ho disattivato il proxy locale "
                              "(Impostazioni > Riproduzione): senza proxy gli stream https non si aprono. "
                              "Riattivalo se il problema non si ripete.");
        brls::delay(800, [text] {
            auto* d = new brls::Dialog(text);
            d->addButton(tr("OK"), [] {});
            d->open();
        });
    }
    if (!Config::instance().sourcesChosen)
        brls::delay(100, [] { brls::Application::pushActivity(new SourcePickerActivity(true)); });
    else {
        if (Config::instance().checkUpdates) brls::delay(1500, [] { checkForUpdates(false); });
        if (Config::instance().checkNewEpisodes) brls::delay(4000, [] { checkNewEpisodesWhenOnline(); });
    }
}
