/**
 * graphics_page.cpp — the page Graphics Settings in the options of the main menu
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The movie of the menu (pongui) stays as it is. Its pages are lists in variables: the options
 * get one more line that leads to the page of the audio options, and while that line is chosen, the page gets another title
 * and another list. A line of a list is [text, state, number of the value, value 0, value 1, ...]. The movie does the rest:
 * it draws the page and changes the numbers.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/host_graphics_page.hpp"

#include <vector>

#include "platform/apple/graphics_settings.hpp"
#include "rage/swf.hpp"
#include "rage/swf_internal.hpp"
#include "ui/front_end_state.hpp"

using rage::swfCONTEXT;
using rage::swfSCRIPTARRAY;
using rage::swfVALUE;

namespace {

constexpr int kOptionsMenu = 6;    // indices in the lists of the menus
constexpr int kAudioMenu = 9;
constexpr int kValueColumn = 2;

enum Language { kEnglish, kSpanish, kFrench, kGerman, kItalian, kLanguageCount };
typedef const char* Text[kLanguageCount];

const Text kTitle = {"GRAPHICS SETTINGS", "AJUSTES GRÁFICOS", "PARAMÈTRES GRAPHIQUES", "GRAFIKEINSTELLUNGEN",
                     "IMPOSTAZIONI GRAFICHE"};

const Text kNames[graphics::kSettingCount] = {
    {"ASPECT RATIO", "RELACIÓN DE ASPECTO", "FORMAT D'IMAGE", "SEITENVERHÄLTNIS", "PROPORZIONI"},
    {"VSYNC", "VSYNC", "VSYNC", "VSYNC", "VSYNC"},
    {"ANTI-ALIASING", "ANTIALIASING", "ANTICRÉNELAGE", "KANTENGLÄTTUNG", "ANTI-ALIASING"},
    {"METALFX UPSCALING", "ESCALADO METALFX", "UPSCALING METALFX", "METALFX-SKALIERUNG", "UPSCALING METALFX"},
    {"FRAME GENERATION", "GENERACIÓN DE IMÁGENES", "GÉNÉRATION D'IMAGES", "BILDGENERIERUNG", "GENERAZIONE FRAME"},
    {"MOTION BLUR", "DESENFOQUE DE MOV.", "FLOU DE MOUVEMENT", "BEWEGUNGSUNSCHÄRFE", "SFOCATURA MOVIMENTO"},
    {"DEPTH OF FIELD", "PROFUNDIDAD DE CAMPO", "PROFONDEUR DE CHAMP", "TIEFENSCHÄRFE", "PROFONDITÀ DI CAMPO"},
    {"BLOOM", "RESPLANDOR", "BLOOM", "BLOOM", "BLOOM"},
    {"SHADOWS", "SOMBRAS", "OMBRES", "SCHATTEN", "OMBRE"},
    {"SHADOW SOFTNESS", "SUAVIDAD DE SOMBRAS", "DOUCEUR DES OMBRES", "SCHATTENWEICHHEIT", "MORBIDEZZA OMBRE"},
};

const Text kOff = {"OFF", "NO", "NON", "AUS", "NO"};
const Text kOn = {"ON", "SÍ", "OUI", "EIN", "SÌ"};
const Text kOriginal = {"ORIGINAL", "ORIGINAL", "ORIGINAL", "ORIGINAL", "ORIGINALE"};
const Text kModern = {"MODERN", "MODERNO", "MODERNE", "MODERN", "MODERNO"};
const Text kAuto = {"AUTO", "AUTO", "AUTO", "AUTO", "AUTO"};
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
const Text kSoft = {"PCSS", "PCSS", "PCSS", "PCSS", "PCSS"};
const Text kLow = {"LOW", "BAJA", "FAIBLE", "GERING", "BASSA"};
const Text kMedium = {"MEDIUM", "MEDIA", "MOYENNE", "MITTEL", "MEDIA"};
const Text kHigh = {"HIGH", "ALTA", "FORTE", "HOCH", "ALTA"};

const std::vector<const Text*> kValues[graphics::kSettingCount] = {
    {&kAuto, &k16To9, &k16To10, &k21To9, &k4To3},
    {&kOff, &kOn},
    {&kOff, &kTemporal, &kMetalFx},
    {&kNative, &kQuality, &kBalanced, &kPerformance},
    {&kOff, &kOn},
    {&kOff, &kOriginal, &kModern},
    {&kOff, &kOriginal, &kModern},
    {&kOff, &kOriginal, &kModern},
    {&kOriginal, &kSoft},
    {&kLow, &kMedium, &kHigh},
};

bool                           s_isChosen = false;    // the line in the options, and so the page
bool                           s_isOpen = false;
std::vector<graphics::Setting> s_lines;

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
    return setting == graphics::kUpscaling         ? graphics::SupportsMetalFx()
           : setting == graphics::kFrameGeneration ? graphics::SupportsFrameGeneration() : true;
}

/** Adds the line to the options and makes the list of the page. The movie keeps only what a variable leads to. */
void AddPage(swfCONTEXT& movie, int language) {
    const swfVALUE options = GetVariable(movie, "LIST_OPTIONS");
    if (movie.FindVariable("LIST_GRAPHICS_OPTIONS") != nullptr || GetLength(options) == 0) {
        return;
    }
    const swfVALUE state = GetVariable(movie, "FE_AUDIO_OPTIONS");    // the movie also compares the types
    movie.Bind(true);
    s_lines.clear();
    std::vector<swfVALUE> list;
    std::vector<swfVALUE> defaults;
    for (int i = 0; i < graphics::kSettingCount; ++i) {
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
        s_lines.push_back(setting);
    }
    const swfVALUE page = MakeArray(list);
    const swfVALUE defaultValues = MakeArray(defaults);

    std::vector<swfVALUE> newOptions;
    for (int i = 0; i < GetLength(options); ++i) {
        newOptions.push_back(GetElement(options, i));
    }
    std::vector<swfVALUE> line = {swfVALUE(kTitle[language]), state, swfVALUE(-1)};
    newOptions.push_back(MakeArray(line));
    const swfVALUE allOptions = MakeArray(newOptions);
    if (swfVALUE* const pVariable = movie.FindOrAddVariable("LIST_GRAPHICS_OPTIONS")) {
        *pVariable = page;
    }
    if (swfVALUE* const pVariable = movie.FindOrAddVariable("DEFAULTS_GRAPHICS_OPTIONS")) {
        *pVariable = defaultValues;
    }
    *movie.FindVariable("LIST_OPTIONS") = allOptions;
    movie.Unbind();
    movie.SetArrayElement("LIST_CURRENT", kOptionsMenu, allOptions);
}

/**
 * The page is that of the audio options with other lines. Its button for the default values copies DEFAULTS_AUDIO_OPTIONS to
 * LIST_AUDIO_OPTIONS, so both are those of the graphics settings while the page is open.
 */
void ExchangeAudioOptions(swfCONTEXT& movie, bool isOpen) {
    struct Names {
        const char *m_pUsed, *m_pKept, *m_pOwn;
    };
    constexpr Names kLists[] = {{"LIST_AUDIO_OPTIONS", "KEPT_LIST_AUDIO_OPTIONS", "LIST_GRAPHICS_OPTIONS"},
                                {"DEFAULTS_AUDIO_OPTIONS", "KEPT_DEFAULTS_AUDIO_OPTIONS", "DEFAULTS_GRAPHICS_OPTIONS"}};
    movie.Bind(true);
    for (const Names& names : kLists) {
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
    if (page == FE_OPTIONS) {
        AddPage(movie, text);
        const int line = GetElement(GetVariable(movie, "MENU_SELECTIONS"), kOptionsMenu).ToInt();
        const int count = GetLength(GetVariable(movie, "LIST_OPTIONS"));
        s_isChosen = !s_lines.empty() && line == count - 1;
        movie.SetArrayElement("LIST_CURRENT", kAudioMenu,
                              GetVariable(movie, s_isChosen ? "LIST_GRAPHICS_OPTIONS" : "LIST_AUDIO_OPTIONS"));
        movie.SetArrayElement("MENU_TITLES", kAudioMenu,
                              s_isChosen ? swfVALUE(kTitle[text]) : GetVariable(movie, "t_audio_options"));
    }
    const bool isOpen = s_isChosen && page == FE_AUDIO_OPTIONS;
    if (isOpen != s_isOpen) {
        s_isOpen = isOpen;
        ExchangeAudioOptions(movie, isOpen);
        if (!isOpen) {
            graphics::Save();
        }
    }
    if (!isOpen) {
        return false;
    }
    const swfVALUE list = GetVariable(movie, "LIST_GRAPHICS_OPTIONS");
    for (size_t i = 0; i < s_lines.size(); ++i) {
        graphics::Set(s_lines[i], GetElement(GetElement(list, static_cast<int>(i)), kValueColumn).ToInt());
    }
    return true;
}

#endif  // TT_PLATFORM_APPLE
