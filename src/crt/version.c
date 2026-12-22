/**
 * version.c - start-up check for PAL-50 displays
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * The names of the functions here are misleading: nothing checks an XDK version
 * and nothing deals with C locales.
 */

#include "crt/crt_internal.h"

typedef uint16_t WideChar;   /* UTF-16, two bytes on every host */

int      xe_XexCheckEcutablePrivilege_5DBC(uint32_t privilege);  /* @ 0x82585DBC */
int32_t  ExGetXConfigSetting(uint32_t category, uint32_t setting, void* value,
                             uint32_t valueSize, uint32_t* requiredSize); /* @ 0x82585DAC */
uint32_t XGetLanguage(void);                                     /* @ 0x82585CFC */
void*    XMemAlloc(uint32_t size, uint32_t attributes); /* @ 0x820C01B8 (was rage_AllocInternal) */
void     XMemFree(void* memory, uint32_t attributes);            /* @ 0x820C02D0 (was _locale_register), frees */
uint32_t xam_XamShowMessageBoxUIEx_5CEC(uint32_t user, const WideChar* title, const WideChar* text,
                             uint32_t buttonCount, const WideChar* const* buttons,
                             uint32_t focusedButton, uint32_t flags,
                             uint32_t* pressedButton, void* overlapped); /* @ 0x82585CEC */

static const uint32_t kMessageHeapTag = 0x24830000u;

/* Message box texts. @ 0x82000960 (each is preceded by its length there) */
static const WideChar* const kMessages[] = {
    /*  0 */ u"OK",
    /*  1 */ u"OK",
    /*  2 */ u"OK",
    /*  3 */ u"OK",
    /*  4 */ u"OK",
    /*  5 */ u"\uD655\uC778",
    /*  6 */ u"OK",
    /*  7 */ u"Aceptar",
    /*  8 */ u"\u78BA\u5B9A",
    /*  9 */ u"This game does not support PAL-50. Please change your display setting to PAL"
             u"-60. To change your setting, in System, select Console Settings, Display.",
    /* 10 */ u"Ce jeu ne prend pas en charge le mode PAL-50. Configurez l'affichage en mode"
             u" PAL-60. Pour ce faire, allez dans Syst\u00E8me et s\u00E9lectionnez Param"
             u"\u00E8tres de la console, puis Affichage.",
    /* 11 */ u"Dieses Spiel unterst\u00FCtzt PAL-50 nicht. Bitte \u00E4ndern Sie Ihre Anzei"
             u"geeinstellungen auf PAL-60. Um Ihre Einstellungen zu \u00E4ndern, w\u00E4hle"
             u"n Sie in \"System\" \"Konsoleneinstellungen\" und dann \"Anzeige\".",
    /* 12 */ u"Questo gioco non supporta la modalit\u00E0 PAL-50. Modifica le tue impostazi"
             u"oni video per abilitare la modalit\u00E0 PAL-60. Per farlo, vai alla voce Si"
             u"stema, seleziona Impostazioni console e Display.",
    /* 13 */ u"\u3053\u306E\u30B2\u30FC\u30E0\u306F\u3001PAL-50 \u306B\u5BFE\u5FDC\u3057"
             u"\u3066\u3044\u307E\u305B\u3093\u3002PAL-60 \u306B\u5909\u66F4\u3057\u3066"
             u"\u304F\u3060\u3055\u3044\u3002\u753B\u9762\u8A2D\u5B9A\u306F\u3001[\u30B7"
             u"\u30B9\u30C6\u30E0] \u753B\u9762\u3001[\u672C\u4F53\u306E\u8A2D\u5B9A] "
             u"\u3067 [\u753B\u9762] \u3092\u9078\u3076\u3068\u5909\u66F4\u3067\u304D\u307E"
             u"\u3059",
    /* 14 */ u"\uC774 \uAC8C\uC784\uC740 PAL-50\uC744 \uC9C0\uC6D0\uD558\uC9C0 \uC54A\uC2B5"
             u"\uB2C8\uB2E4. \uB514\uC2A4\uD50C\uB808\uC774 \uC124\uC815\uC744 PAL-60\uC73C"
             u"\uB85C \uBCC0\uACBD\uD558\uC2ED\uC2DC\uC624. \uC124\uC815\uC744 \uBCC0\uACBD"
             u"\uD558\uB824\uBA74 [\uC2DC\uC2A4\uD15C]\uC5D0\uC11C [\uBCF8\uCCB4 \uC124"
             u"\uC815]-[\uB514\uC2A4\uD50C\uB808\uC774]\uB97C \uC120\uD0DD\uD558\uC2ED"
             u"\uC2DC\uC624.",
    /* 15 */ u"Este jogo n\u00E3o suporta PAL-50. Mude sua configura\u00E7\u00E3o para PAL-"
             u"60. Para modificar sua configura\u00E7\u00E3o, em Sistema. selecione Configu"
             u"ra\u00E7\u00F5es do Console, Exibi\u00E7\u00E3o.",
    /* 16 */ u"Este juego no es compatible con PAL-50. Cambia la configuraci\u00F3n de la p"
             u"antalla a PAL-60. Para cambiar la configuraci\u00F3n, dentro de Sistema, sel"
             u"ecciona Configuraci\u00F3n de consola, Pantalla.",
    /* 17 */ u"\u6B64\u904A\u6232\u4E0D\u652F\u63F4 PAL-50\u3002 \u8ACB\u8B8A\u66F4\u60A8"
             u"\u7684\u986F\u793A\u8F38\u51FA\u8A2D\u5B9A\u70BA PAL-60\u3002 \u5982\u8981"
             u"\u8B8A\u66F4\u60A8\u7684\u8A2D\u5B9A\uFF0C\u8ACB\u81F3[\u7CFB\u7D71]\uFF0C"
             u"\u9078\u53D6[\u4E3B\u6A5F\u8A2D\u5B9A]\uFF0C\u7136\u5F8C\u9078\u53D6[\u986F"
             u"\u793A]\u3002",
};

/**
 * _locale_lookup @ 0x8242BAC8 | size: 0xA8
 *
 * Returns a copy of a message in newly allocated memory, or NULL.
 */
static WideChar* CopyMessage(uint32_t index)
{
    const WideChar* const message = kMessages[index];
    size_t length = 0;
    while (message[length] != 0) {
        ++length;
    }

    WideChar* const copy = (WideChar*)XMemAlloc(
        (uint32_t)((length + 1) * sizeof(WideChar)), kMessageHeapTag);
    if (copy != NULL) {
        for (size_t i = 0; i <= length; ++i) {
            copy[i] = message[i];
        }
    }
    return copy;
}

/**
 * _locale_merge @ 0x8242B9F0 | size: 0xD8
 *
 * Shows a message box with one button. The original creates an event and waits
 * for the box to close; the host function is called without an overlapped
 * structure, which means that it returns when it has finished.
 */
static void ShowMessage(const WideChar* text, const WideChar* button, uint32_t flags)
{
    uint32_t pressedButton = 0;
    xam_XamShowMessageBoxUIEx_5CEC(0xFF, NULL, text, 1, &button, 0, flags, &pressedButton, NULL);
}

/**
 * _check_xdk_version @ 0x8242BB70 | size: 0x1A4
 *
 * A title may be marked as unable to run at 50 Hz. If this one is, and the
 * console is a PAL one set to 50 Hz, the player is told to change the setting.
 *
 * @return 1 if the title must not start, else 0.
 */
int _check_xdk_version(void)
{
    /* Indexed by XGetLanguage(). Entry 0 is not a language. */
    static const uint8_t kTextIndex[10]   = { 9, 9, 13, 11, 10, 16, 12, 14, 17, 15 };
    static const uint8_t kButtonIndex[10] = { 0, 0, 4, 2, 1, 7, 3, 5, 8, 6 };

    enum { kPal50Incompatible = 10 };
    uint32_t requiredSize = 0;
    uint32_t videoStandard = 0;
    uint32_t videoFlags = 0;

    if (xe_XexCheckEcutablePrivilege_5DBC(kPal50Incompatible) == 0) {
        return 0;
    }
    if (ExGetXConfigSetting(2, 2, &videoStandard, sizeof(videoStandard), &requiredSize) != 0
        || (videoStandard & 0xFF00u) != 0x0300u) {
        return 0;
    }
    if (ExGetXConfigSetting(3, 10, &videoFlags, sizeof(videoFlags), &requiredSize) != 0) {
        return 0;
    }
    if ((videoFlags & 0x00800000u) == 0 && (videoFlags & 0x00400000u) != 0) {
        return 0;
    }

    uint32_t language = XGetLanguage();
    if (language >= 10u) {
        language = 1u;
    }

    WideChar* const text = CopyMessage(kTextIndex[language]);
    if (text != NULL) {
        WideChar* const button = CopyMessage(kButtonIndex[language]);
        if (button != NULL) {
            ShowMessage(text, button, 1);
            XMemFree(button, kMessageHeapTag);
        }
        XMemFree(text, kMessageHeapTag);
    }
    return 1;
}
