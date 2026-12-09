#pragma once

class HomeView;

/** Cattura schermo lato app (POC_SCREENSHOT, solo build di verifica): legge il framebuffer
 *  con glReadPixels e scrive le immagini su scheda SD, cosi' le prove visive non dipendono
 *  dalla cattura schermo del sistema operativo host. */
namespace capture {
void bindHome(HomeView* view);
}
