#pragma once

#include <borealis.hpp>

/** Schermata d'ingresso: la home cinematografica (P1.5) al posto della scheda a schede. */
class HomeActivity : public brls::Activity {
  public:
    brls::View* createContentView() override;
    void onContentAvailable() override;
};
