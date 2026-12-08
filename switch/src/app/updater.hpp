#pragma once

#include <functional>
#include <string>

/**
 * Aggiornamento dell'app dalle release di GitHub.
 * La versione corrente (APP_VERSION) e il repository (UPDATE_REPO) arrivano da CMakeLists.txt.
 * I dati arrivano dal manifest `update.json` allegato alla release (versione, URL, dimensione, sha256);
 * se il manifest manca si ricade sull'API GitHub.
 */
namespace updater {

struct Release {
    std::string version;  // es. "0.3.2"
    std::string tag;      // es. "v0.3.2"
    std::string notes;    // testo della release
    std::string nroUrl;   // link diretto a anikku-switch.nro
    std::string sha256;   // impronta SHA-256 del .nro (hex), vuota se non dichiarata
    long long size = 0;
    std::string source;   // "manifest" oppure "api" (da dove arrivano i dati)
};

/** Versione in esecuzione, es. "0.3.1". */
std::string currentVersion();
/** true se la versione a e' piu' recente di b (confronto numerico x.y.z). */
bool isNewer(const std::string& a, const std::string& b);
/** Percorso del .nro in esecuzione (da argv[0]); va impostato all'avvio. */
void setAppPath(const std::string& argv0);
std::string appPath();

/** Legge l'ultima release (bloccante, lancia http::Error): prima update.json, poi l'API GitHub. */
Release latest();
/** Scarica e sostituisce il .nro installato (bloccante). progress(0..1); se ritorna false annulla. */
void install(const Release& r, std::function<bool(float)> progress);
/** Controlla (firma NRO0, dimensione e sha256 se noti) e installa un .nro gia' presente su SD al posto di quello in uso.
 *  Dopo questa chiamata l'app va chiusa (la romfs viene smontata). */
void installLocalFile(const std::string& path, long long expectedSize = 0, const std::string& expectedSha256 = "");

}  // namespace updater
