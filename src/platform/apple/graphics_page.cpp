/**
 * graphics_page.cpp — Graphics Settings and Visual Settings in the options, and the line Quit Game in the main menu
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The movie of the menu (pongui) stays as it is. Its pages are lists in variables: the
 * options get two more lines that lead to the page of the audio options, and while one of them is chosen, the page gets
 * another title and another list. A line of a list is [text, state, number of the value, value 0, value 1, ...]. The
 * movie does the rest: it draws the page and changes the numbers. The state of a line is the page it leads to. That of
 * Quit Game is no page of the movie; when the movie wants to go there, the program ends.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/host_graphics_page.hpp"

#include <vector>

#if TT_PLATFORM_MACOS
#include <SDL.h>
#endif

#include "platform/apple/graphics_settings.hpp"
#include "rage/swf.hpp"
#include "rage/swf_internal.hpp"
#include "ui/front_end_state.hpp"

using rage::swfCONTEXT;
using rage::swfSCRIPTARRAY;
using rage::swfVALUE;

namespace {

constexpr int kMainMenu = 2;       // indices in the lists of the menus
constexpr int kOptionsMenu = 6;
constexpr int kAudioMenu = 9;
constexpr int kValueColumn = 2;

enum Language { kEnglish, kSpanish, kFrench, kGerman, kItalian, kLanguageCount };
typedef const char* Text[kLanguageCount];

struct Page {
    Text              m_title;
    graphics::Setting m_begin, m_end;
    const char *      m_pList, *m_pDefaults;    // variables of the movie
};
const Page kPages[] = {
    {{"GRAPHICS SETTINGS", "AJUSTES GRÁFICOS", "PARAMÈTRES GRAPHIQUES", "GRAFIKEINSTELLUNGEN", "IMPOSTAZIONI GRAFICHE"},
     graphics::kResolution, graphics::kFirstEffect, "LIST_GRAPHICS_OPTIONS", "DEFAULTS_GRAPHICS_OPTIONS"},
    {{"VISUAL SETTINGS", "AJUSTES VISUALES", "PARAMÈTRES VISUELS", "VISUELLE EINSTELLUNGEN", "IMPOSTAZIONI VISIVE"},
     graphics::kFirstEffect, graphics::kSettingCount, "LIST_VISUAL_OPTIONS", "DEFAULTS_VISUAL_OPTIONS"},
};
constexpr int kPageCount = 2;
constexpr int kNoPage = -1;

const Text kNames[graphics::kSettingCount] = {
    {"RESOLUTION", "RESOLUCIÓN", "RÉSOLUTION", "AUFLÖSUNG", "RISOLUZIONE"},
    {"ASPECT RATIO", "RELACIÓN DE ASPECTO", "FORMAT D'IMAGE", "SEITENVERHÄLTNIS", "PROPORZIONI"},
    {"VSYNC", "VSYNC", "VSYNC", "VSYNC", "VSYNC"},
    {"ANTI-ALIASING", "ANTIALIASING", "ANTICRÉNELAGE", "KANTENGLÄTTUNG", "ANTI-ALIASING"},
    {"METALFX UPSCALING", "ESCALADO METALFX", "UPSCALING METALFX", "METALFX-SKALIERUNG", "UPSCALING METALFX"},
    {"FRAME GENERATION", "GENERACIÓN DE IMÁGENES", "GÉNÉRATION D'IMAGES", "BILDGENERIERUNG", "GENERAZIONE FRAME"},
    {"SHADOWS", "SOMBRAS", "OMBRES", "SCHATTEN", "OMBRE"},
    {"AMBIENT OCCLUSION", "OCLUSIÓN AMBIENTAL", "OCCLUSION AMBIANTE", "UMGEBUNGSVERDECKUNG", "OCCLUSIONE AMBIENTALE"},
    {"REFLECTIONS", "REFLEJOS", "REFLETS", "SPIEGELUNGEN", "RIFLESSI"},
    {"MOTION BLUR", "DESENFOQUE DE MOV.", "FLOU DE MOUVEMENT", "BEWEGUNGSUNSCHÄRFE", "SFOCATURA MOVIMENTO"},
    {"DEPTH OF FIELD", "PROFUNDIDAD DE CAMPO", "PROFONDEUR DE CHAMP", "TIEFENSCHÄRFE", "PROFONDITÀ DI CAMPO"},
    {"BLOOM", "RESPLANDOR", "BLOOM", "BLOOM", "BLOOM"},
    {"EYE ADAPTATION", "ADAPTACIÓN DEL OJO", "ADAPTATION VISUELLE", "AUGENANPASSUNG", "ADATTAMENTO OCCHIO"},
    {"HDR", "HDR", "HDR", "HDR", "HDR"},
    {"HDR PEAK", "PICO HDR", "PIC HDR", "HDR-SPITZENWERT", "PICCO HDR"},
    {"SEPIA", "SEPIA", "SÉPIA", "SEPIA", "SEPPIA"},
    {"RADIAL BLUR", "DESENFOQUE RADIAL", "FLOU RADIAL", "RADIALE UNSCHÄRFE", "SFOCATURA RADIALE"},
};

const Text kOff = {"OFF", "NO", "NON", "AUS", "NO"};
const Text kOn = {"ON", "SÍ", "OUI", "EIN", "SÌ"};
const Text kOriginal = {"ORIGINAL", "ORIGINAL", "ORIGINAL", "ORIGINAL", "ORIGINALE"};
const Text kModern = {"MODERN", "MODERNO", "MODERNE", "MODERN", "MODERNO"};
const Text kAuto = {"AUTO", "AUTO", "AUTO", "AUTO", "AUTO"};
const Text k720 = {"720P", "720P", "720P", "720P", "720P"};
const Text k900 = {"900P", "900P", "900P", "900P", "900P"};
const Text k1080 = {"1080P", "1080P", "1080P", "1080P", "1080P"};
const Text k1440 = {"1440P", "1440P", "1440P", "1440P", "1440P"};
const Text k2160 = {"2160P", "2160P", "2160P", "2160P", "2160P"};
const Text k16To9 = {"16:9", "16:9", "16:9", "16:9", "16:9"};
const Text k16To10 = {"16:10", "16:10", "16:10", "16:10", "16:10"};
const Text k21To9 = {"21:9", "21:9", "21:9", "21:9", "21:9"};
const Text k4To3 = {"4:3", "4:3", "4:3", "4:3", "4:3"};
const Text kTemporal = {"TAA", "TAA", "TAA", "TAA", "TAA"};
const Text kMetalFx = {"METALFX", "METALFX", "METALFX", "METALFX", "METALFX"};
const Text kNative = {"NATIVE", "NATIVA", "NATIVE", "NATIV", "NATIVA"};
const Text kQuality = {"QUALITY", "CALIDAD", "QUALITÉ", "QUALITÄT", "QUALITÀ"};
const Text kBalanced = {"BALANCED", "EQUILIBRADO", "ÉQUILIBRÉ", "AUSGEWOGEN", "BILANCIATO"};
const Text kPerformance = {"PERFORMANCE", "RENDIMIENTO", "PERFORMANCE", "LEISTUNG", "PRESTAZIONI"};
const Text kSoftLow = {"PCSS LOW", "PCSS BAJO", "PCSS FAIBLE", "PCSS GERING", "PCSS BASSO"};
const Text kSoftMedium = {"PCSS MEDIUM", "PCSS MEDIO", "PCSS MOYEN", "PCSS MITTEL", "PCSS MEDIO"};
const Text kSoftHigh = {"PCSS HIGH", "PCSS ALTO", "PCSS FORT", "PCSS HOCH", "PCSS ALTO"};
const Text kGtao = {"GTAO", "GTAO", "GTAO", "GTAO", "GTAO"};
const Text kScreen = {"SSR", "SSR", "SSR", "SSR", "SSR"};
const Text kHdrAuto = {"AUTO HDR", "HDR AUTOMÁTICO", "HDR AUTO", "AUTO-HDR", "HDR AUTOMATICO"};
const Text kHdrNative = {"NATIVE HDR", "HDR NATIVO", "HDR NATIF", "NATIVES HDR", "HDR NATIVO"};
const Text k2X = {"2X", "2X", "2X", "2X", "2X"};
const Text k3X = {"3X", "3X", "3X", "3X", "3X"};
const Text k4X = {"4X", "4X", "4X", "4X", "4X"};
const Text k6X = {"6X", "6X", "6X", "6X", "6X"};
const Text k8X = {"8X", "8X", "8X", "8X", "8X"};
const Text kCube = {"CUBEMAPS", "CUBEMAPS", "CUBEMAPS", "CUBEMAPS", "CUBEMAPS"};

const std::vector<const Text*> kValues[graphics::kSettingCount] = {
    {&kAuto, &k720, &k900, &k1080, &k1440, &k2160},
    {&kAuto, &k16To9, &k16To10, &k21To9, &k4To3},
    {&kOff, &kOn},
    {&kOff, &kTemporal, &kMetalFx},
    {&kNative, &kQuality, &kBalanced, &kPerformance},
    {&kOff, &kOn},
    {&kOriginal, &kSoftLow, &kSoftMedium, &kSoftHigh},
    {&kOff, &kGtao},
    {&kOriginal, &kScreen, &kCube},
    {&kOff, &kOriginal, &kModern},
    {&kOff, &kOriginal, &kModern},
    {&kOff, &kOriginal, &kModern},
    {&kOff, &kOn},
    {&kOff, &kHdrAuto, &kHdrNative},
    {&kAuto, &k2X, &k3X, &k4X, &k6X, &k8X},
    {&kOff, &kOn},
    {&kOff, &kOn},
};

int                            s_chosenPage = kNoPage;    // by the line in the options
int                            s_openPage = kNoPage;
std::vector<graphics::Setting> s_lines[kPageCount];

swfVALUE GetElement(const swfVALUE& array, int index) {
    swfVALUE value;
    if (rage::swfBASE* const pArray = array.ToObject()) {
        pArray->GetMember(swfVALUE(index), value);
    }
    return value;
}

int GetLength(const swfVALUE& array) {
    swfVALUE length(0);
    if (rage::swfBASE* const pArray = array.ToObject()) {
        pArray->GetMember(swfVALUE("length"), length);
    }
    return length.ToInt();
}

swfVALUE GetVariable(swfCONTEXT& movie, const char* pName) {
    const swfVALUE* const pVariable = movie.FindVariable(pName);
    return pVariable != nullptr ? *pVariable : swfVALUE();
}

/** The memory of the movie has to be bound. */
swfVALUE MakeArray(std::vector<swfVALUE>& elements) {
    swfSCRIPTARRAY* const pArray = new swfSCRIPTARRAY;
    if (pArray != nullptr) {
        swfSCRIPTARRAY::Construct(pArray, static_cast<int>(elements.size()), elements.data(), nullptr);
    }
    return swfVALUE(static_cast<rage::swfBASE*>(pArray));
}

bool IsShown(graphics::Setting setting) {
#if TT_PLATFORM_IOS
    if (setting == graphics::kVSync) {
        return false;    // always on there
    }
#endif
    return setting == graphics::kUpscaling ? graphics::SupportsMetalFx()
           : setting == graphics::kHdr || setting == graphics::kHdrPeak ? graphics::SupportsHdr() : true;
}

/** The list with one more line at its end. The memory of the movie has to be bound. */
swfVALUE AddLine(const swfVALUE& list, const char* pText, const swfVALUE& state) {
    std::vector<swfVALUE> lines;
    for (int i = 0; i < GetLength(list); ++i) {
        lines.push_back(GetElement(list, i));
    }
    std::vector<swfVALUE> line = {swfVALUE(pText), state, swfVALUE(-1)};
    lines.push_back(MakeArray(line));
    return MakeArray(lines);
}

#if TT_PLATFORM_MACOS
const Text kExit = {"QUIT GAME", "SALIR DEL JUEGO", "QUITTER LE JEU", "SPIEL BEENDEN", "ESCI DAL GIOCO"};
constexpr int kExitState = 2000;    // the pages of the movie end at 1000

/** Not on iOS, where a program does not end itself. */
void UpdateExit(swfCONTEXT& movie, int language) {
    const swfVALUE lines = GetVariable(movie, "LIST_MAIN");
    // The stand-in menu (tools/host/make_placeholder_files.py) has no LIST_CURRENT.
    if (movie.FindVariable("FE_QUIT_GAME") == nullptr && GetLength(lines) != 0 &&
        GetVariable(movie, "LIST_CURRENT").ToObject() != nullptr) {
        movie.Bind(true);
        const swfVALUE allLines = AddLine(lines, kExit[language], swfVALUE(kExitState));
        if (swfVALUE* const pVariable = movie.FindOrAddVariable("FE_QUIT_GAME")) {
            *pVariable = swfVALUE(kExitState);
        }
        *movie.FindVariable("LIST_MAIN") = allLines;
        movie.Unbind();
        movie.SetArrayElement("LIST_CURRENT", kMainMenu, allLines);
    }
    if (GetVariable(movie, "target_STATE_NEW").ToInt() == kExitState) {
        // The same way as with the button of the window.
        SDL_Event event{};
        event.type = SDL_QUIT;
        SDL_PushEvent(&event);
    }
}
#else
void UpdateExit(swfCONTEXT&, int) {}
#endif

/** Adds the line to the options and makes the list of the page. The movie keeps only what a variable leads to. */
void AddPage(swfCONTEXT& movie, int number, int language) {
    const Page& description = kPages[number];
    const swfVALUE options = GetVariable(movie, "LIST_OPTIONS");
    const bool isNew = movie.FindVariable(description.m_pList) == nullptr;
    // A screen with HDR can come or go: then the page has other lines.
    size_t shownCount = 0;
    for (int i = description.m_begin; i < description.m_end; ++i) {
        shownCount += IsShown(static_cast<graphics::Setting>(i)) ? 1 : 0;
    }
    if (GetLength(options) == 0 || (!isNew && shownCount == s_lines[number].size())) {
        return;
    }
    const swfVALUE state = GetVariable(movie, "FE_AUDIO_OPTIONS");    // the movie also compares the types
    movie.Bind(true);
    s_lines[number].clear();
    std::vector<swfVALUE> list;
    std::vector<swfVALUE> defaults;
    for (int i = description.m_begin; i < description.m_end; ++i) {
        const graphics::Setting setting = static_cast<graphics::Setting>(i);
        if (!IsShown(setting)) {
            continue;
        }
        std::vector<swfVALUE> line = {swfVALUE(kNames[i][language]), state,
                                      swfVALUE(graphics::Get(setting))};
        for (int value = 0; value < graphics::GetValueCount(setting); ++value) {
            line.push_back(swfVALUE((*kValues[i][static_cast<size_t>(value)])[language]));
        }
        list.push_back(MakeArray(line));
        defaults.push_back(swfVALUE(graphics::GetDefault(setting)));
        s_lines[number].push_back(setting);
    }
    const swfVALUE page = MakeArray(list);
    const swfVALUE defaultValues = MakeArray(defaults);

    const swfVALUE allOptions = isNew ? AddLine(options, description.m_title[language], state) : options;
    if (swfVALUE* const pVariable = movie.FindOrAddVariable(description.m_pList)) {
        *pVariable = page;
    }
    if (swfVALUE* const pVariable = movie.FindOrAddVariable(description.m_pDefaults)) {
        *pVariable = defaultValues;
    }
    *movie.FindVariable("LIST_OPTIONS") = allOptions;
    movie.Unbind();
    movie.SetArrayElement("LIST_CURRENT", kOptionsMenu, allOptions);
}

/**
 * The page is that of the audio options with other lines. Its button for the default values copies DEFAULTS_AUDIO_OPTIONS to
 * LIST_AUDIO_OPTIONS, so both are those of the graphics page while it is open. kNoPage = the audio options again.
 */
void ExchangeAudioOptions(swfCONTEXT& movie, int number) {
    const bool isOpen = number != kNoPage;
    struct Names {
        const char *m_pUsed, *m_pKept, *m_pOwn;
    };
    const Names lists[] = {
        {"LIST_AUDIO_OPTIONS", "KEPT_LIST_AUDIO_OPTIONS", isOpen ? kPages[number].m_pList : nullptr},
        {"DEFAULTS_AUDIO_OPTIONS", "KEPT_DEFAULTS_AUDIO_OPTIONS", isOpen ? kPages[number].m_pDefaults : nullptr}};
    movie.Bind(true);
    for (const Names& names : lists) {
        const swfVALUE used = GetVariable(movie, names.m_pUsed);
        const swfVALUE next = GetVariable(movie, isOpen ? names.m_pOwn : names.m_pKept);
        if (isOpen) {
            if (swfVALUE* const pKept = movie.FindOrAddVariable(names.m_pKept)) {
                *pKept = used;
            }
        }
        *movie.FindVariable(names.m_pUsed) = next;
    }
    movie.Unbind();
}

}  // namespace

bool hostGraphicsPage_Update(swfCONTEXT& movie, int page, int language) {
    const int text = language >= 0 && language < kLanguageCount ? language : static_cast<int>(kEnglish);
    UpdateExit(movie, text);
    if (page == FE_OPTIONS) {
        for (int i = 0; i < kPageCount; ++i) {
            AddPage(movie, i, text);
        }
        // The pages are the last lines.
        const int line = GetElement(GetVariable(movie, "MENU_SELECTIONS"), kOptionsMenu).ToInt();
        const int number = line - (GetLength(GetVariable(movie, "LIST_OPTIONS")) - kPageCount);
        s_chosenPage = number >= 0 && number < kPageCount && !s_lines[number].empty() ? number : kNoPage;
        const Page* const pPage = s_chosenPage != kNoPage ? &kPages[s_chosenPage] : nullptr;
        movie.SetArrayElement("LIST_CURRENT", kAudioMenu,
                              GetVariable(movie, pPage != nullptr ? pPage->m_pList : "LIST_AUDIO_OPTIONS"));
        movie.SetArrayElement("MENU_TITLES", kAudioMenu,
                              pPage != nullptr ? swfVALUE(pPage->m_title[text]) : GetVariable(movie, "t_audio_options"));
    }
    const int openPage = page == FE_AUDIO_OPTIONS ? s_chosenPage : kNoPage;
    if (openPage != s_openPage) {
        s_openPage = openPage;
        ExchangeAudioOptions(movie, openPage);
        if (openPage == kNoPage) {
            graphics::Save();
        }
    }
    if (openPage == kNoPage) {
        return false;
    }
    const swfVALUE list = GetVariable(movie, kPages[openPage].m_pList);
    for (size_t i = 0; i < s_lines[openPage].size(); ++i) {
        graphics::Set(s_lines[openPage][i], GetElement(GetElement(list, static_cast<int>(i)), kValueColumn).ToInt());
    }
    return true;
}

#endif  // TT_PLATFORM_APPLE
