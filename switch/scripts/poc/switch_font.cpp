/*
    Copyright 2019 p-sam
    Copyright 2021 natinusala

    Licensed under the Apache License, Version 2.0 (the "License");
    you may not use this file except in compliance with the License.
    You may obtain a copy of the License at

        http://www.apache.org/licenses/LICENSE-2.0

    Unless required by applicable law or agreed to in writing, software
    distributed under the License is distributed on an "AS IS" BASIS,
    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
    See the License for the specific language governing permissions and
    limitations under the License.
*/

#include <switch.h>

#include <borealis/core/application.hpp>
#include <borealis/core/logger.hpp>
#include <borealis/platforms/switch/switch_font.hpp>

namespace brls
{

// POC-LOCAL: variante usata solo per la verifica in Ryujinx (nessun firmware console).
// Senza firmware plGetSharedFontByType fa abortire l'emulatore, quindi qui ogni font
// arriva da romfs. NON è la build distribuita: su hardware la versione originale usa
// i font di sistema della console.
void SwitchFontLoader::loadFonts()
{
    NVGcontext* vg = brls::Application::getNVGContext();

    brls::Logger::info("switch system locale: {}", brls::Application::getPlatform()->getLocale());

    if (!Application::loadFontFromFile(FONT_REGULAR, "romfs:/font/FreeSans.ttf"))
        Logger::error("switch: could not load romfs:/font/FreeSans.ttf");

    // cinese semplificato: font custom sulla SD se presente, altrimenti switch_font.ttf (romfs).
    // switch_font.ttf e' un sottoinsieme giapponese: senza un font cinese vero i caratteri
    // semplificati (药, 呢) escono come quadratini. Su hardware il font arriva dalla console.
    static const char* SD_FONT = "sdmc:/switch/anikku-switch/font.ttf";
    if (access(USER_FONT_PATH.c_str(), F_OK) != -1)
    {
        brls::Logger::info("Load custom font: {}", USER_FONT_PATH);
        this->loadFontFromFile(FONT_CHINESE_SIMPLIFIED, USER_FONT_PATH);
    }
    else if (access(SD_FONT, F_OK) != -1)
    {
        brls::Logger::info("Load custom font from SD: {}", SD_FONT);
        this->loadFontFromFile(FONT_CHINESE_SIMPLIFIED, SD_FONT);
    }
    else if (!Application::loadFontFromFile(FONT_CHINESE_SIMPLIFIED, "romfs:/font/switch_font.ttf"))
        Logger::error("switch: could not load romfs:/font/switch_font.ttf");

    if (!Application::loadFontFromFile(FONT_SWITCH_ICONS, "romfs:/font/switch_icons.ttf"))
        Logger::error("switch: could not load romfs:/font/switch_icons.ttf");

    // Material icons
    if (this->loadMaterialFromResources())
        nvgAddFallbackFontId(vg, Application::getFont(FONT_REGULAR), Application::getFont(FONT_MATERIAL_ICONS));
    else
        Logger::error("switch: could not load Material icons font from resources");

    // Load Emoji
    if (!USER_EMOJI_PATH.empty())
    {
        if (access(USER_EMOJI_PATH.c_str(), F_OK) != -1)
        {
            brls::Logger::info("Load emoji font: {}", USER_EMOJI_PATH);
            this->loadFontFromFile("emoji", USER_EMOJI_PATH);
            nvgAddFallbackFontId(vg, Application::getFont(FONT_CHINESE_SIMPLIFIED), Application::getFont("emoji"));
        }
        else
        {
            brls::Logger::warning("Cannot find custom emoji, (Searched at: {})", USER_EMOJI_PATH);
        }
    }
}

} // namespace brls
