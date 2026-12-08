#pragma once

#include <string>

#include "net/http.hpp"

/**
 * Piccolo proxy HTTP locale (127.0.0.1) per gli stream che mpv non riesce a prendere da solo.
 *
 * Due motivi:
 *  - l'mpv di Switch non ha TLS: ogni URL https passa di qui e lo scarica libcurl;
 *  - alcuni CDN (es. i server HD-1 di Anichi/Anikoto) camuffano i segmenti MPEG-TS da immagini: ogni
 *    segmento inizia con un'intestazione PNG/JPEG finta. ffmpeg li riconosce come immagini, "riproduce"
 *    un fotogramma e arriva subito alla fine. Il proxy scarica playlist e segmenti con le intestazioni
 *    della fonte, riscrive le playlist in modo che puntino al proxy e toglie l'intestazione finta.
 *
 * Le playlist e i segmenti passano in memoria (sono piccoli); i file diretti (mp4 e simili) vengono
 * inoltrati a pezzi, con il Range del player, senza mai tenerli in memoria.
 */
namespace hlsproxy {

/** true se lo stream HLS ha segmenti camuffati (controlla la playlist e l'inizio del primo segmento). */
bool needsProxy(const std::string& url, const http::Headers& headers);

/** true se mpv non puo' aprire l'URL da solo (https senza TLS). */
bool needsTlsProxy(const std::string& url);

/** Restituisce l'URL locale da passare a mpv (avvia il server se serve). Se il server non parte, "" */
std::string wrap(const std::string& url, const http::Headers& headers);

/** URL locale per un file diretto (mp4/webm/...): inoltro a pezzi con Range. "" se il server non parte. */
std::string wrapFile(const std::string& url, const http::Headers& headers);

/** Scrive un diario delle richieste in questo file (svuotato a ogni avvio del proxy). */
void setLogFile(const std::string& path);

/** Toglie l'intestazione immagine finta davanti a un segmento TS/fMP4 (usata anche dai test). */
std::string stripFakeHeader(const std::string& data);

}  // namespace hlsproxy
