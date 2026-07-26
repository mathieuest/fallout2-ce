#include "options.h"

#include <algorithm>
#include <cassert>

#include "art.h"
#include "color.h"
#include "config.h"
#include "cycle.h"
#include "debug.h"
#include "draw.h"
#include "game.h"
#include "game_mouse.h"
#include "game_sound.h"
#include "graph_lib.h"
#include "input.h"
#include "kb.h"
#include "loadsave.h"
#include "memory.h"
#include "message.h"
#include "mouse.h"
#include "preferences.h"
#include "settings.h"
#include "svga.h"
#include "text_font.h"
#include "tile.h"
#include "window_manager.h"

namespace fallout {

#define OPTIONS_WINDOW_BUTTONS_COUNT (10)
#define SCREEN_SETTINGS_WIDTH (640)
#define SCREEN_SETTINGS_HEIGHT (480)
#define SCREEN_SETTINGS_VISIBLE_RESOLUTIONS (9)

typedef struct ScreenResolution {
    int width;
    int height;
} ScreenResolution;

typedef enum PauseWindowFrm {
    PAUSE_WINDOW_FRM_BACKGROUND,
    PAUSE_WINDOW_FRM_DONE_BOX,
    PAUSE_WINDOW_FRM_LITTLE_RED_BUTTON_UP,
    PAUSE_WINDOW_FRM_LITTLE_RED_BUTTON_DOWN,
    PAUSE_WINDOW_FRM_COUNT,
} PauseWindowFrm;

typedef enum OptionsWindowFrm {
    OPTIONS_WINDOW_FRM_BACKGROUND,
    OPTIONS_WINDOW_FRM_BUTTON_ON,
    OPTIONS_WINDOW_FRM_BUTTON_OFF,
    OPTIONS_WINDOW_FRM_COUNT,
} OptionsWindowFrm;

static int optionsWindowInit();
static int optionsWindowFree();
static void _ShadeScreen(bool a1);

static const ScreenResolution gScreenResolutions[] = {
    { 1600, 900 },
    { 1440, 900 },
    { 1366, 768 },
    { 1360, 768 },
    { 1280, 800 },
    { 1280, 768 },
    { 1280, 720 },
    { 1280, 600 },
    { 1152, 864 },
    { 1024, 768 },
    { 800, 600 },
    { 640, 480 },
};

static const int gRefreshRates[] = { 0, 60, 75, 120, 144 };

// 0x48FC0C
static const int gPauseWindowFrmIds[PAUSE_WINDOW_FRM_COUNT] = {
    208, // charwin.frm - character editor
    209, // donebox.frm - character editor
    8, // lilredup.frm - little red button up
    9, // lilreddn.frm - little red button down
};

// 0x5197C0
static const int gOptionsWindowFrmIds[OPTIONS_WINDOW_FRM_COUNT] = {
    220, // opbase.frm - character editor
    222, // opbtnon.frm - character editor
    221, // opbtnoff.frm - character editor
};

// 0x6637E8
static MessageList gPreferencesMessageList;

// 0x663840
static MessageListItem gPreferencesMessageListItem;

// 0x663878
static unsigned char* _opbtns[OPTIONS_WINDOW_BUTTONS_COUNT];

// 0x6638FC
static bool gOptionsWindowGameMouseObjectsWasVisible;

// 0x663900
static int gOptionsWindow;

// 0x663908
static unsigned char* gOptionsWindowBuffer;

// 0x66398C
static int gOptionsWindowOldFont;

// 0x663994
static bool gOptionsWindowIsoWasEnabled;

static FrmImage _optionsFrmImages[OPTIONS_WINDOW_FRM_COUNT];

static bool screenSettingsSupportsScale2x(const ScreenResolution& resolution)
{
    return resolution.width >= 1280 && resolution.height >= 960;
}

static void drawMetalBackground(int window, int width, int height, unsigned char* source)
{
    if (source == nullptr) {
        windowFill(window, 0, 0, width, height, _colorTable[10570]);
        return;
    }

    unsigned char* destination = windowGetBuffer(window);
    for (int y = 0; y < height; y += 32) {
        for (int x = 0; x < width; x += 32) {
            int tileWidth = x + 32 <= width ? 32 : width - x;
            int tileHeight = y + 32 <= height ? 32 : height - y;
            blitBufferToBuffer(source + 20 * 640 + 600,
                tileWidth,
                tileHeight,
                640,
                destination + y * width + x,
                width);
        }
    }
}

static void drawMetalPanel(unsigned char* buffer, int pitch, int left, int top, int right, int bottom)
{
    bufferDrawRectShadowed(buffer,
        pitch,
        left,
        top,
        right,
        bottom,
        _colorTable[18917],
        _colorTable[4228]);
}

static void screenSettingsDraw(int window, unsigned char* background, const ScreenResolution* resolutions, int resolutionCount, int firstResolution, int selectedResolution, bool reversed, bool windowed, bool scale2x, int colourBits, int refreshRate, bool interfaceBarMode, int movieSize, int interfaceSideArt, bool fogOfWar, int fogLightLevel, bool ignorePlayerScrollLimits, int pathfinderNodes)
{
    const bool french = settings.system.language == FRENCH;
    const int titleColor = _colorTable[18979] | 0x02000000;
    const int valueColor = _colorTable[992] | 0x02000000;
    const int disabledColor = _colorTable[14570] | 0x02000000;
    unsigned char* buffer = windowGetBuffer(window);

    if (background != nullptr) {
        blitBufferToBuffer(background,
            SCREEN_SETTINGS_WIDTH,
            SCREEN_SETTINGS_HEIGHT,
            SCREEN_SETTINGS_WIDTH,
            buffer,
            SCREEN_SETTINGS_WIDTH);
    } else {
        drawMetalBackground(window, SCREEN_SETTINGS_WIDTH, SCREEN_SETTINGS_HEIGHT, nullptr);
        windowDrawBorder(window);
        drawMetalPanel(buffer, SCREEN_SETTINGS_WIDTH, 14, 46, 354, 431);
        drawMetalPanel(buffer, SCREEN_SETTINGS_WIDTH, 365, 46, 625, 431);
        drawMetalPanel(buffer, SCREEN_SETTINGS_WIDTH, 46, 136, 196, 371);
        drawMetalPanel(buffer, SCREEN_SETTINGS_WIDTH, 89, 393, 176, 421);
        drawMetalPanel(buffer, SCREEN_SETTINGS_WIDTH, 211, 393, 298, 421);
        drawMetalPanel(buffer, SCREEN_SETTINGS_WIDTH, 385, 444, 487, 472);
        drawMetalPanel(buffer, SCREEN_SETTINGS_WIDTH, 506, 444, 610, 472);
    }

    fontSetCurrent(103);
    windowDrawText(window, french ? "OPTIONS VIDEO" : "VIDEO OPTIONS", 300, 91, 12, titleColor);
    fontSetCurrent(101);

    windowDrawText(window, french ? "MODE GRAPHIQUE : 2" : "GRAPHICS MODE: 2", 280, 38, 58, titleColor);
    windowDrawText(window, scale2x ? "[X] ECHELLE X2" : "[ ] ECHELLE X2", 250, 40, 91, scale2x || screenSettingsSupportsScale2x(resolutions[selectedResolution]) ? titleColor : disabledColor);
    windowDrawText(window, windowed ? "[ ] PLEIN ECRAN" : "[X] PLEIN ECRAN", 145, 60, 134, titleColor);
    windowDrawText(window, windowed ? "[X] MODE FENETRE" : "[ ] MODE FENETRE", 145, 211, 134, titleColor);

    for (int row = 0; row < SCREEN_SETTINGS_VISIBLE_RESOLUTIONS && firstResolution + row < resolutionCount; row++) {
        int position = firstResolution + row;
        int index = reversed ? resolutionCount - position - 1 : position;
        char resolutionText[32];
        snprintf(resolutionText,
            sizeof(resolutionText),
            "%s%dX%d",
            index == selectedResolution ? "> " : "",
            resolutions[index].width,
            resolutions[index].height);
        windowDrawText(window, resolutionText, 125, 68, 193 + row * 16, valueColor);
    }

    windowDrawText(window, reversed ? "[X] INVERSER LA LISTE" : "[ ] INVERSER LA LISTE", 250, 72, 352, titleColor);
    windowDrawText(window, french ? "LARGEUR" : "WIDTH", 100, 98, 388, titleColor);
    windowDrawText(window, french ? "HAUTEUR" : "HEIGHT", 100, 216, 388, titleColor);

    char value[16];
    snprintf(value, sizeof(value), "%d", resolutions[selectedResolution].width);
    windowDrawText(window, value, 70, 107, 420, valueColor);
    snprintf(value, sizeof(value), "%d", resolutions[selectedResolution].height);
    windowDrawText(window, value, 70, 225, 420, valueColor);

    windowDrawText(window, french ? "COULEURS" : "COLOURS", 110, 244, 161, titleColor);
    windowDrawText(window, colourBits == 16 ? "[X] 16 BIT" : "[ ] 16 BIT", 95, 251, 188, colourBits == 16 ? valueColor : titleColor);
    windowDrawText(window, colourBits == 8 ? "[X] 8 BIT" : "[ ] 8 BIT", 85, 218, 211, colourBits == 8 ? valueColor : titleColor);
    windowDrawText(window, colourBits == 32 ? "[X] 32 BIT" : "[ ] 32 BIT", 95, 292, 211, colourBits == 32 ? valueColor : titleColor);
    windowDrawText(window, french ? "FREQ. DE RAFR." : "REFRESH RATE", 140, 238, 266, titleColor);
    snprintf(value, sizeof(value), "%d HZ", refreshRate);
    windowDrawText(window, value, 80, 266, 306, valueColor);

    windowDrawText(window, fogOfWar ? "[X]" : "[ ]", 24, 376, 61, fogOfWar ? disabledColor : titleColor);
    windowDrawText(window, french ? "BROUILLARD DE GUERRE" : "FOG OF WAR", 220, 400, 61, titleColor);
    windowDrawText(window, french ? "VISIBILITE" : "VISIBILITY", 100, 400, 84, titleColor);
    windowDrawText(window, "OFF", 45, 400, 101, titleColor);
    windowDrawText(window, french ? "FONCE" : "DARK", 55, 430, 101, titleColor);
    windowDrawText(window, french ? "CLAIR" : "LIGHT", 55, 574, 101, titleColor);
    windowFill(window, 401 + fogLightLevel * 18, 116, 4, 9, fogOfWar ? _colorTable[992] : _colorTable[14570]);

    windowDrawText(window, ignorePlayerScrollLimits ? "[X]" : "[ ]", 24, 376, 143, ignorePlayerScrollLimits ? disabledColor : titleColor);
    windowDrawText(window, french ? "IGNORER LIM. DEPL. JOUEUR" : "IGNORE PLAYER SCROLL LIMIT", 230, 400, 143, titleColor);

    windowDrawText(window, french ? "LIMITE DU PATH FINDING" : "PATH FINDING LIMIT", 220, 400, 174, titleColor);
    windowDrawText(window, french ? "NORMAL" : "NORMAL", 80, 400, 195, titleColor);
    windowDrawText(window, "MAX", 50, 578, 195, titleColor);
    int pathfinderMarkerX = 401 + (pathfinderNodes - 1) * 10;
    windowFill(window, pathfinderMarkerX, 211, 4, 10, _colorTable[992]);

    windowDrawText(window, french ? "ECHELLE PANNEAUX" : "PANEL SCALING", 220, 400, 235, titleColor);
    windowDrawText(window, french ? "VIDEOS" : "MOVIES", 90, 400, 257, valueColor);
    windowDrawText(window, "NON", 45, 497, 257, movieSize == 0 ? valueColor : titleColor);
    windowDrawText(window, french ? "AJUS." : "FIT", 55, 533, 257, movieSize == 1 ? valueColor : titleColor);
    windowDrawText(window, french ? "REMP." : "FILL", 55, 574, 257, movieSize == 2 ? valueColor : titleColor);
    windowDrawText(window, french ? "INTERFACE VISUELLE" : "VISUAL INTERFACE", 220, 400, 294, titleColor);
    const char* interfaceName = interfaceSideArt == 0
        ? (french ? "NOIRE" : "BLACK")
        : interfaceSideArt == 1
        ? "METAL"
        : (french ? "CUIR" : "LEATHER");
    windowDrawText(window, interfaceName, 100, 460, 320, valueColor);
    windowDrawText(window, interfaceBarMode ? "[X] MODE ETENDU" : "[ ] MODE ETENDU", 170, 440, 397, titleColor);
    windowDrawText(window, french ? "REDEMARRAGE REQUIS" : "RESTART REQUIRED", 220, 400, 374, valueColor);
    windowDrawText(window, french ? "APRES VALIDATION" : "AFTER APPLYING", 220, 412, 392, valueColor);

    windowDrawText(window, french ? "ANNULER" : "CANCEL", 90, 424, 440, titleColor);
    windowDrawText(window, french ? "VALIDER" : "APPLY", 90, 548, 440, titleColor);
    windowRefresh(window);
}

static bool screenSettingsSave(const ScreenResolution& resolution, bool windowed, bool scale2x, int colourBits, int refreshRate, bool interfaceBarMode, int movieSize, int interfaceSideArt, bool fogOfWar, int fogLightLevel, bool ignorePlayerScrollLimits, int pathfinderNodes)
{
    Config config;
    if (!configInit(&config)) {
        return false;
    }

    configRead(&config, "f2_res.ini", false);
    bool success = configSetInt(&config, "MAIN", "SCR_WIDTH", resolution.width)
        && configSetInt(&config, "MAIN", "SCR_HEIGHT", resolution.height)
        && configSetBool(&config, "MAIN", "WINDOWED", windowed)
        && configSetInt(&config, "MAIN", "SCALE_2X", scale2x ? 1 : 0)
        && configSetInt(&config, "MAIN", "COLOUR_BITS", colourBits)
        && configSetInt(&config, "MAIN", "REFRESH_RATE", refreshRate)
        && configSetBool(&config, "IFACE", "IFACE_BAR_MODE", interfaceBarMode)
        && configSetInt(&config, "IFACE", "IFACE_BAR_SIDE_ART", interfaceSideArt)
        && configSetInt(&config, "MOVIES", "MOVIE_SIZE", movieSize)
        && configSetBool(&config, "MAPS", "FOG_OF_WAR", fogOfWar)
        && configSetInt(&config, "MAPS", "FOG_LIGHT_LEVEL", fogLightLevel)
        && configSetBool(&config, "MAPS", "IGNORE_PLAYER_SCROLL_LIMITS", ignorePlayerScrollLimits)
        && configSetInt(&config, "MAPS", "NumPathNodes", pathfinderNodes)
        && configWrite(&config, "f2_res.ini", false);
    configFree(&config);

    return success;
}

int showMainOptionsMenu()
{
    Art* background = artLoad("art\\intrface\\hr_options_bg.frm");
    Art* buttonNormal = artLoad("art\\intrface\\hr_options_up.frm");
    Art* buttonPressed = artLoad("art\\intrface\\hr_options_dn.frm");
    if (background == nullptr || buttonNormal == nullptr || buttonPressed == nullptr) {
        internal_free(background);
        internal_free(buttonNormal);
        internal_free(buttonPressed);
        return 0;
    }

    int width = artGetWidth(background, 0, 0);
    int height = artGetHeight(background, 0, 0);
    int buttonWidth = artGetWidth(buttonNormal, 0, 0);
    int buttonHeight = artGetHeight(buttonNormal, 0, 0);
    int buttonSize = buttonWidth * buttonHeight;
    unsigned char* buttonImages[4];
    for (int index = 0; index < 4; index++) {
        buttonImages[index] = (unsigned char*)internal_malloc(buttonSize);
        if (buttonImages[index] == nullptr) {
            while (--index >= 0) {
                internal_free(buttonImages[index]);
            }
            internal_free(background);
            internal_free(buttonNormal);
            internal_free(buttonPressed);
            return 0;
        }
        memcpy(buttonImages[index],
            artGetFrameData(index % 2 == 0 ? buttonNormal : buttonPressed, 0, 0),
            buttonSize);
    }

    int window = windowCreate((screenGetWidth() - 640) / 2 + 225,
        (screenGetHeight() - 480) / 2 + 135,
        width,
        height,
        _colorTable[0],
        WINDOW_MODAL | WINDOW_MOVE_ON_TOP);
    if (window == -1) {
        for (int index = 0; index < 4; index++) {
            internal_free(buttonImages[index]);
        }
        internal_free(background);
        internal_free(buttonNormal);
        internal_free(buttonPressed);
        return 0;
    }

    blitBufferToBuffer(artGetFrameData(background, 0, 0),
        width,
        height,
        width,
        windowGetBuffer(window),
        width);

    int oldFont = fontGetCurrent();
    fontSetCurrent(103);
    const char* labels[2] = {
        "PREFERENCES",
        settings.system.language == FRENCH ? "PREFERENCES VIDEO" : "VIDEO PREFERENCES",
    };
    for (int index = 0; index < 2; index++) {
        int textX = (buttonWidth - fontGetStringWidth(labels[index])) / 2;
        if (textX < 0) {
            textX = 0;
        }
        int textY = (buttonHeight - fontGetLineHeight()) / 2;
        fontDrawText(buttonImages[index * 2] + textY * buttonWidth + textX,
            labels[index],
            buttonWidth,
            buttonWidth,
            _colorTable[18979]);
        fontDrawText(buttonImages[index * 2 + 1] + textY * buttonWidth + textX,
            labels[index],
            buttonWidth,
            buttonWidth,
            _colorTable[14723]);
    }

    int buttonX = (width - buttonWidth) / 2;
    int preferenceButton = buttonCreate(window,
        buttonX,
        17,
        buttonWidth,
        buttonHeight,
        -1,
        -1,
        -1,
        700,
        buttonImages[0],
        buttonImages[1],
        nullptr,
        BUTTON_FLAG_TRANSPARENT);
    int videoButton = buttonCreate(window,
        buttonX,
        69,
        buttonWidth,
        buttonHeight,
        -1,
        -1,
        -1,
        701,
        buttonImages[2],
        buttonImages[3],
        nullptr,
        BUTTON_FLAG_TRANSPARENT);
    if (preferenceButton != -1) {
        buttonSetCallbacks(preferenceButton, _gsound_lrg_butt_press, _gsound_lrg_butt_release);
    }
    if (videoButton != -1) {
        buttonSetCallbacks(videoButton, _gsound_lrg_butt_press, _gsound_lrg_butt_release);
    }
    windowRefresh(window);

    int result = 0;
    while (result == 0 && _game_user_wants_to_quit == 0) {
        sharedFpsLimiter.mark();
        int keyCode = inputGetInput();
        if (keyCode == 700) {
            result = 1;
        } else if (keyCode == 701) {
            result = 2;
        } else if (keyCode == KEY_ESCAPE) {
            result = -1;
        }
        renderPresent();
        sharedFpsLimiter.throttle();
    }

    fontSetCurrent(oldFont);
    windowDestroy(window);
    for (int index = 0; index < 4; index++) {
        internal_free(buttonImages[index]);
    }
    internal_free(background);
    internal_free(buttonNormal);
    internal_free(buttonPressed);

    return result > 0 ? result : 0;
}

void showScreenSettings()
{
#ifndef NDEBUG
    assert(screenSettingsSupportsScale2x({ 1280, 960 }));
    assert(!screenSettingsSupportsScale2x({ 1280, 800 }));
#endif

    ScreenResolution resolutions[sizeof(gScreenResolutions) / sizeof(gScreenResolutions[0]) + 1];
    int resolutionCount = sizeof(gScreenResolutions) / sizeof(gScreenResolutions[0]);
    memcpy(resolutions, gScreenResolutions, sizeof(gScreenResolutions));

    int currentWidth = screenGetWidth();
    int currentHeight = screenGetHeight();
    bool windowed = false;
    bool scale2x = false;
    int colourBits = 32;
    int refreshRate = 0;
    bool interfaceBarMode = false;
    int movieSize = 0;
    int interfaceSideArt = 0;
    bool fogOfWar = false;
    int fogLightLevel = 0;
    bool ignorePlayerScrollLimits = false;
    int pathfinderNodes = 1;

    Config config;
    if (configInit(&config)) {
        if (configRead(&config, "f2_res.ini", false)) {
            configGetInt(&config, "MAIN", "SCR_WIDTH", &currentWidth);
            configGetInt(&config, "MAIN", "SCR_HEIGHT", &currentHeight);
            configGetBool(&config, "MAIN", "WINDOWED", &windowed);
            configGetBool(&config, "MAIN", "SCALE_2X", &scale2x);
            configGetInt(&config, "MAIN", "COLOUR_BITS", &colourBits);
            configGetInt(&config, "MAIN", "REFRESH_RATE", &refreshRate);
            configGetBool(&config, "IFACE", "IFACE_BAR_MODE", &interfaceBarMode);
            configGetInt(&config, "IFACE", "IFACE_BAR_SIDE_ART", &interfaceSideArt);
            configGetInt(&config, "MOVIES", "MOVIE_SIZE", &movieSize);
            configGetBool(&config, "MAPS", "FOG_OF_WAR", &fogOfWar);
            configGetInt(&config, "MAPS", "FOG_LIGHT_LEVEL", &fogLightLevel);
            configGetBool(&config, "MAPS", "IGNORE_PLAYER_SCROLL_LIMITS", &ignorePlayerScrollLimits);
            configGetInt(&config, "MAPS", "NumPathNodes", &pathfinderNodes);
        }
        configFree(&config);
    }

    int selectedResolution = -1;
    for (int index = 0; index < resolutionCount; index++) {
        if (resolutions[index].width == currentWidth && resolutions[index].height == currentHeight) {
            selectedResolution = index;
            break;
        }
    }

    if (selectedResolution == -1) {
        selectedResolution = resolutionCount;
        resolutions[resolutionCount++] = { currentWidth, currentHeight };
    }
    if (!screenSettingsSupportsScale2x(resolutions[selectedResolution])) {
        scale2x = false;
    }
    pathfinderNodes = std::clamp(pathfinderNodes, 1, 20);
    fogLightLevel = std::clamp(fogLightLevel, 0, 10);
    if (colourBits != 8 && colourBits != 16 && colourBits != 32) {
        colourBits = 32;
    }
    movieSize = std::clamp(movieSize, 0, 2);
    interfaceSideArt = std::clamp(interfaceSideArt, 0, 2);

    Art* backgroundImage = artLoad("art\\intrface\\hr_scrn_bg.frm");
    unsigned char* background = backgroundImage != nullptr
        ? artGetFrameData(backgroundImage, 0, 0)
        : nullptr;

    int window = windowCreate((screenGetWidth() - SCREEN_SETTINGS_WIDTH) / 2,
        (screenGetHeight() - SCREEN_SETTINGS_HEIGHT) / 2,
        SCREEN_SETTINGS_WIDTH,
        SCREEN_SETTINGS_HEIGHT,
        _colorTable[10570],
        WINDOW_MODAL | WINDOW_MOVE_ON_TOP);
    if (window == -1) {
        internal_free(backgroundImage);
        return;
    }

    for (int row = 0; row < SCREEN_SETTINGS_VISIBLE_RESOLUTIONS; row++) {
        buttonCreate(window, 54, 190 + row * 16, 132, 16, -1, -1, -1, 600 + row, nullptr, nullptr, nullptr, BUTTON_FLAG_TRANSPARENT);
    }
    buttonCreate(window, 180, 174, 40, 42, -1, -1, -1, 624, nullptr, nullptr, nullptr, BUTTON_FLAG_TRANSPARENT);
    buttonCreate(window, 180, 298, 40, 42, -1, -1, -1, 625, nullptr, nullptr, nullptr, BUTTON_FLAG_TRANSPARENT);
    buttonCreate(window, 38, 84, 170, 24, -1, -1, -1, 622, nullptr, nullptr, nullptr, BUTTON_FLAG_TRANSPARENT);
    buttonCreate(window, 35, 127, 305, 26, -1, -1, -1, 621, nullptr, nullptr, nullptr, BUTTON_FLAG_TRANSPARENT);
    buttonCreate(window, 210, 198, 70, 32, -1, -1, -1, 690, nullptr, nullptr, nullptr, BUTTON_FLAG_TRANSPARENT);
    buttonCreate(window, 244, 176, 90, 28, -1, -1, -1, 691, nullptr, nullptr, nullptr, BUTTON_FLAG_TRANSPARENT);
    buttonCreate(window, 286, 198, 70, 32, -1, -1, -1, 692, nullptr, nullptr, nullptr, BUTTON_FLAG_TRANSPARENT);
    buttonCreate(window, 248, 294, 35, 38, -1, -1, -1, 695, nullptr, nullptr, nullptr, BUTTON_FLAG_TRANSPARENT);
    buttonCreate(window, 292, 294, 35, 38, -1, -1, -1, 696, nullptr, nullptr, nullptr, BUTTON_FLAG_TRANSPARENT);
    buttonCreate(window, 66, 344, 225, 24, -1, -1, -1, 620, nullptr, nullptr, nullptr, BUTTON_FLAG_TRANSPARENT);
    buttonCreate(window, 370, 52, 250, 30, -1, -1, -1, 640, nullptr, nullptr, nullptr, BUTTON_FLAG_TRANSPARENT);
    for (int value = 0; value <= 10; value++) {
        buttonCreate(window, 396 + value * 18, 105, 18, 28, -1, -1, -1, 670 + value, nullptr, nullptr, nullptr, BUTTON_FLAG_TRANSPARENT);
    }
    buttonCreate(window, 370, 132, 250, 32, -1, -1, -1, 626, nullptr, nullptr, nullptr, BUTTON_FLAG_TRANSPARENT);
    for (int value = 1; value <= 20; value++) {
        buttonCreate(window, 396 + (value - 1) * 10, 202, 10, 28, -1, -1, -1, 649 + value, nullptr, nullptr, nullptr, BUTTON_FLAG_TRANSPARENT);
    }
    buttonCreate(window, 490, 246, 40, 36, -1, -1, -1, 681, nullptr, nullptr, nullptr, BUTTON_FLAG_TRANSPARENT);
    buttonCreate(window, 530, 246, 42, 36, -1, -1, -1, 682, nullptr, nullptr, nullptr, BUTTON_FLAG_TRANSPARENT);
    buttonCreate(window, 570, 246, 48, 36, -1, -1, -1, 683, nullptr, nullptr, nullptr, BUTTON_FLAG_TRANSPARENT);
    buttonCreate(window, 392, 285, 220, 105, -1, -1, -1, 684, nullptr, nullptr, nullptr, BUTTON_FLAG_TRANSPARENT);
    buttonCreate(window, 420, 387, 190, 32, -1, -1, -1, 623, nullptr, nullptr, nullptr, BUTTON_FLAG_TRANSPARENT);
    int cancelButton = buttonCreate(window, 384, 428, 105, 36, -1, -1, -1, 630, nullptr, nullptr, nullptr, BUTTON_FLAG_TRANSPARENT);
    int applyButton = buttonCreate(window, 507, 428, 105, 36, -1, -1, -1, 631, nullptr, nullptr, nullptr, BUTTON_FLAG_TRANSPARENT);
    if (cancelButton != -1) {
        buttonSetCallbacks(cancelButton, _gsound_red_butt_press, _gsound_red_butt_release);
    }
    if (applyButton != -1) {
        buttonSetCallbacks(applyButton, _gsound_red_butt_press, _gsound_red_butt_release);
    }

    int oldFont = fontGetCurrent();
    bool reversed = false;
    int firstResolution = selectedResolution - SCREEN_SETTINGS_VISIBLE_RESOLUTIONS / 2;
    if (firstResolution < 0) {
        firstResolution = 0;
    }
    int maxFirstResolution = resolutionCount - SCREEN_SETTINGS_VISIBLE_RESOLUTIONS;
    if (maxFirstResolution < 0) {
        maxFirstResolution = 0;
    }
    if (firstResolution > maxFirstResolution) {
        firstResolution = maxFirstResolution;
    }
    bool done = false;
    screenSettingsDraw(window, background, resolutions, resolutionCount, firstResolution, selectedResolution, reversed, windowed, scale2x, colourBits, refreshRate, interfaceBarMode, movieSize, interfaceSideArt, fogOfWar, fogLightLevel, ignorePlayerScrollLimits, pathfinderNodes);

    while (!done && _game_user_wants_to_quit == 0) {
        sharedFpsLimiter.mark();
        int keyCode = inputGetInput();

        if (keyCode >= 600 && keyCode < 600 + SCREEN_SETTINGS_VISIBLE_RESOLUTIONS) {
            int row = keyCode - 600;
            int position = firstResolution + row;
            if (position < resolutionCount) {
                selectedResolution = reversed ? resolutionCount - position - 1 : position;
                if (!screenSettingsSupportsScale2x(resolutions[selectedResolution])) {
                    scale2x = false;
                }
            }
        } else if (keyCode >= 650 && keyCode <= 669) {
            pathfinderNodes = keyCode - 649;
        } else if (keyCode >= 670 && keyCode <= 680) {
            fogLightLevel = keyCode - 670;
            fogOfWar = true;
        } else {
            switch (keyCode) {
            case KEY_ESCAPE:
            case 630:
                done = true;
                break;
            case 620:
                reversed = !reversed;
                firstResolution = (reversed ? resolutionCount - selectedResolution - 1 : selectedResolution)
                    - SCREEN_SETTINGS_VISIBLE_RESOLUTIONS / 2;
                if (firstResolution < 0) {
                    firstResolution = 0;
                } else if (firstResolution > maxFirstResolution) {
                    firstResolution = maxFirstResolution;
                }
                break;
            case 621:
                windowed = !windowed;
                break;
            case 622:
                if (screenSettingsSupportsScale2x(resolutions[selectedResolution])) {
                    scale2x = !scale2x;
                }
                break;
            case 623:
                interfaceBarMode = !interfaceBarMode;
                break;
            case 681:
            case 682:
            case 683:
                movieSize = keyCode - 681;
                break;
            case 684:
                interfaceSideArt = (interfaceSideArt + 1) % 3;
                break;
            case 690:
                colourBits = 8;
                break;
            case 691:
                colourBits = 16;
                break;
            case 692:
                colourBits = 32;
                break;
            case 695: {
                int index = 0;
                while (index < 5 && gRefreshRates[index] != refreshRate) {
                    index++;
                }
                refreshRate = gRefreshRates[index > 0 && index < 5 ? index - 1 : 0];
                break;
            }
            case 696: {
                int index = 0;
                while (index < 5 && gRefreshRates[index] != refreshRate) {
                    index++;
                }
                refreshRate = gRefreshRates[index < 4 ? index + 1 : 4];
                break;
            }
            case 626:
                ignorePlayerScrollLimits = !ignorePlayerScrollLimits;
                break;
            case 640:
                fogOfWar = !fogOfWar;
                if (fogOfWar && fogLightLevel == 0) {
                    fogLightLevel = 5;
                }
                break;
            case 624:
                if (firstResolution > 0) {
                    firstResolution--;
                }
                break;
            case 625:
                if (firstResolution < maxFirstResolution) {
                    firstResolution++;
                }
                break;
            case KEY_RETURN:
            case 631:
                if (screenSettingsSave(resolutions[selectedResolution], windowed, scale2x, colourBits, refreshRate, interfaceBarMode, movieSize, interfaceSideArt, fogOfWar, fogLightLevel, ignorePlayerScrollLimits, pathfinderNodes)) {
                    showMesageBox(settings.system.language == FRENCH
                            ? "Reglages enregistres. Redemarrez le jeu pour les appliquer."
                            : "Settings saved. Restart the game to apply them.");
                    done = true;
                } else {
                    showMesageBox(settings.system.language == FRENCH
                            ? "Impossible d'ecrire f2_res.ini."
                            : "Unable to write f2_res.ini.");
                }
                break;
            }
        }

        if (!done) {
            screenSettingsDraw(window, background, resolutions, resolutionCount, firstResolution, selectedResolution, reversed, windowed, scale2x, colourBits, refreshRate, interfaceBarMode, movieSize, interfaceSideArt, fogOfWar, fogLightLevel, ignorePlayerScrollLimits, pathfinderNodes);
        }
        renderPresent();
        sharedFpsLimiter.throttle();
    }

    fontSetCurrent(oldFont);
    windowDestroy(window);
    internal_free(backgroundImage);
}

// 0x48FC50
int showOptions()
{
    ScopedGameMode gm(GameMode::kOptions);

    if (optionsWindowInit() == -1) {
        debugPrint("\nOPTION MENU: Error loading option dialog data!\n");
        return -1;
    }

    int rc = -1;
    while (rc == -1) {
        sharedFpsLimiter.mark();

        int keyCode = inputGetInput();

        if (keyCode == KEY_ESCAPE || keyCode == 504 || _game_user_wants_to_quit != 0) {
            rc = 0;
        } else {
            switch (keyCode) {
            case KEY_RETURN:
            case KEY_UPPERCASE_O:
            case KEY_LOWERCASE_O:
            case KEY_UPPERCASE_D:
            case KEY_LOWERCASE_D:
                soundPlayFile("ib1p1xx1");
                rc = 0;
                break;
            case KEY_UPPERCASE_S:
            case KEY_LOWERCASE_S:
            case 500:
                if (lsgSaveGame(LOAD_SAVE_MODE_NORMAL) == 1) {
                    rc = 1;
                }
                break;
            case KEY_UPPERCASE_L:
            case KEY_LOWERCASE_L:
            case 501:
                if (lsgLoadGame(LOAD_SAVE_MODE_NORMAL) == 1) {
                    rc = 1;
                }
                break;
            case KEY_UPPERCASE_P:
            case KEY_LOWERCASE_P:
                soundPlayFile("ib1p1xx1");
                // FALLTHROUGH
            case 502:
                // PREFERENCES
                doPreferences(false);
                break;
            case KEY_UPPERCASE_V:
            case KEY_LOWERCASE_V:
            case 505:
                showScreenSettings();
                windowRefresh(gOptionsWindow);
                break;
            case KEY_PLUS:
            case KEY_EQUAL:
                brightnessIncrease();
                break;
            case KEY_UNDERSCORE:
            case KEY_MINUS:
                brightnessDecrease();
                break;
            case KEY_F12:
                takeScreenshot();
                break;
            case KEY_UPPERCASE_E:
            case KEY_LOWERCASE_E:
            case KEY_CTRL_Q:
            case KEY_CTRL_X:
            case KEY_F10:
            case 503:
                showQuitConfirmationDialog();
                break;
            }
        }

        renderPresent();
        sharedFpsLimiter.throttle();
    }

    optionsWindowFree();

    return rc;
}

// 0x48FE14
static int optionsWindowInit()
{
    gOptionsWindowOldFont = fontGetCurrent();

    if (!messageListInit(&gPreferencesMessageList)) {
        return -1;
    }

    char path[COMPAT_MAX_PATH];
    snprintf(path, sizeof(path), "%s%s", asc_5186C8, "options.msg");
    if (!messageListLoad(&gPreferencesMessageList, path)) {
        return -1;
    }

    for (int index = 0; index < OPTIONS_WINDOW_FRM_COUNT; index++) {
        int fid = buildFid(OBJ_TYPE_INTERFACE, gOptionsWindowFrmIds[index], 0, 0, 0);
        if (!_optionsFrmImages[index].lock(fid)) {
            while (--index >= 0) {
                _optionsFrmImages[index].unlock();
            }

            messageListFree(&gPreferencesMessageList);

            return -1;
        }
    }

    int cycle = 0;
    for (int index = 0; index < OPTIONS_WINDOW_BUTTONS_COUNT; index++) {
        _opbtns[index] = (unsigned char*)internal_malloc(_optionsFrmImages[OPTIONS_WINDOW_FRM_BUTTON_ON].getWidth() * _optionsFrmImages[OPTIONS_WINDOW_FRM_BUTTON_ON].getHeight() + 1024);
        if (_opbtns[index] == nullptr) {
            while (--index >= 0) {
                internal_free(_opbtns[index]);
            }

            for (int index = 0; index < OPTIONS_WINDOW_FRM_COUNT; index++) {
                _optionsFrmImages[index].unlock();
            }

            messageListFree(&gPreferencesMessageList);

            return -1;
        }

        cycle = cycle ^ 1;

        memcpy(_opbtns[index], _optionsFrmImages[cycle + 1].getData(), _optionsFrmImages[OPTIONS_WINDOW_FRM_BUTTON_ON].getWidth() * _optionsFrmImages[OPTIONS_WINDOW_FRM_BUTTON_ON].getHeight());
    }

    int optionsWindowWidth = _optionsFrmImages[OPTIONS_WINDOW_FRM_BACKGROUND].getWidth() + 170;
    int optionsWindowX = (screenGetWidth() - optionsWindowWidth) / 2;
    int optionsWindowY = (screenGetHeight() - _optionsFrmImages[OPTIONS_WINDOW_FRM_BACKGROUND].getHeight()) / 2 - 60;
    gOptionsWindow = windowCreate(optionsWindowX,
        optionsWindowY,
        optionsWindowWidth,
        _optionsFrmImages[0].getHeight(),
        256,
        WINDOW_MODAL | WINDOW_DONT_MOVE_TOP);

    if (gOptionsWindow == -1) {
        for (int index = 0; index < OPTIONS_WINDOW_BUTTONS_COUNT; index++) {
            internal_free(_opbtns[index]);
        }

        for (int index = 0; index < OPTIONS_WINDOW_FRM_COUNT; index++) {
            _optionsFrmImages[index].unlock();
        }

        messageListFree(&gPreferencesMessageList);

        return -1;
    }

    gOptionsWindowIsoWasEnabled = isoDisable();

    gOptionsWindowGameMouseObjectsWasVisible = gameMouseObjectsIsVisible();
    if (gOptionsWindowGameMouseObjectsWasVisible) {
        gameMouseObjectsHide();
    }

    gameMouseSetCursor(MOUSE_CURSOR_ARROW);

    gOptionsWindowBuffer = windowGetBuffer(gOptionsWindow);
    blitBufferToBuffer(_optionsFrmImages[OPTIONS_WINDOW_FRM_BACKGROUND].getData(),
        _optionsFrmImages[OPTIONS_WINDOW_FRM_BACKGROUND].getWidth(),
        _optionsFrmImages[OPTIONS_WINDOW_FRM_BACKGROUND].getHeight(),
        _optionsFrmImages[OPTIONS_WINDOW_FRM_BACKGROUND].getWidth(),
        gOptionsWindowBuffer,
        optionsWindowWidth);

    fontSetCurrent(103);

    int videoPanelX = _optionsFrmImages[OPTIONS_WINDOW_FRM_BACKGROUND].getWidth() + 8;
    bufferDrawRectShadowed(gOptionsWindowBuffer,
        optionsWindowWidth,
        videoPanelX,
        8,
        optionsWindowWidth - 9,
        _optionsFrmImages[OPTIONS_WINDOW_FRM_BACKGROUND].getHeight() - 9,
        _colorTable[_GNW_wcolor[2]],
        _colorTable[_GNW_wcolor[1]]);
    windowDrawText(gOptionsWindow,
        settings.system.language == FRENCH ? "OPTIONS VIDEO" : "VIDEO OPTIONS",
        145,
        videoPanelX + 10,
        18,
        _colorTable[18979] | 0x02000000);
    int videoButton = _win_register_text_button(gOptionsWindow,
        videoPanelX + 17,
        50,
        -1,
        -1,
        -1,
        505,
        settings.system.language == FRENCH ? "REGLER L'ECRAN" : "SCREEN SETTINGS",
        0);
    if (videoButton != -1) {
        buttonSetCallbacks(videoButton, _gsound_lrg_butt_press, _gsound_lrg_butt_release);
    }

    int textY = (_optionsFrmImages[OPTIONS_WINDOW_FRM_BUTTON_ON].getHeight() - fontGetLineHeight()) / 2 + 1;
    int buttonY = 17;

    for (int index = 0; index < OPTIONS_WINDOW_BUTTONS_COUNT; index += 2) {
        char text[128];

        const char* msg = getmsg(&gPreferencesMessageList, &gPreferencesMessageListItem, index / 2);
        strcpy(text, msg);

        int textX = (_optionsFrmImages[OPTIONS_WINDOW_FRM_BUTTON_ON].getWidth() - fontGetStringWidth(text)) / 2;
        if (textX < 0) {
            textX = 0;
        }

        fontDrawText(_opbtns[index] + _optionsFrmImages[OPTIONS_WINDOW_FRM_BUTTON_ON].getWidth() * textY + textX, text, _optionsFrmImages[OPTIONS_WINDOW_FRM_BUTTON_ON].getWidth(), _optionsFrmImages[OPTIONS_WINDOW_FRM_BUTTON_ON].getWidth(), _colorTable[18979]);
        fontDrawText(_opbtns[index + 1] + _optionsFrmImages[OPTIONS_WINDOW_FRM_BUTTON_ON].getWidth() * textY + textX, text, _optionsFrmImages[OPTIONS_WINDOW_FRM_BUTTON_ON].getWidth(), _optionsFrmImages[OPTIONS_WINDOW_FRM_BUTTON_ON].getWidth(), _colorTable[14723]);

        int btn = buttonCreate(gOptionsWindow,
            13,
            buttonY,
            _optionsFrmImages[OPTIONS_WINDOW_FRM_BUTTON_ON].getWidth(),
            _optionsFrmImages[OPTIONS_WINDOW_FRM_BUTTON_ON].getHeight(),
            -1,
            -1,
            -1,
            index / 2 + 500,
            _opbtns[index],
            _opbtns[index + 1],
            nullptr,
            BUTTON_FLAG_TRANSPARENT);
        if (btn != -1) {
            buttonSetCallbacks(btn, _gsound_lrg_butt_press, _gsound_lrg_butt_release);
        }

        buttonY += _optionsFrmImages[OPTIONS_WINDOW_FRM_BUTTON_ON].getHeight() + 3;
    }

    fontSetCurrent(101);

    windowRefresh(gOptionsWindow);

    return 0;
}

// 0x490244
static int optionsWindowFree()
{
    windowDestroy(gOptionsWindow);
    fontSetCurrent(gOptionsWindowOldFont);
    messageListFree(&gPreferencesMessageList);

    for (int index = 0; index < OPTIONS_WINDOW_BUTTONS_COUNT; index++) {
        internal_free(_opbtns[index]);
    }

    for (int index = 0; index < OPTIONS_WINDOW_FRM_COUNT; index++) {
        _optionsFrmImages[index].unlock();
    }

    if (gOptionsWindowGameMouseObjectsWasVisible) {
        gameMouseObjectsShow();
    }

    if (gOptionsWindowIsoWasEnabled) {
        isoEnable();
    }

    return 0;
}

// 0x4902B0
int showPause(bool a1)
{
    bool gameMouseWasVisible;
    if (!a1) {
        gOptionsWindowIsoWasEnabled = isoDisable();
        colorCycleDisable();

        gameMouseWasVisible = gameMouseObjectsIsVisible();
        if (gameMouseWasVisible) {
            gameMouseObjectsHide();
        }
    }

    gameMouseSetCursor(MOUSE_CURSOR_ARROW);
    _ShadeScreen(a1);

    FrmImage frmImages[PAUSE_WINDOW_FRM_COUNT];
    for (int index = 0; index < PAUSE_WINDOW_FRM_COUNT; index++) {
        int fid = buildFid(OBJ_TYPE_INTERFACE, gPauseWindowFrmIds[index], 0, 0, 0);
        if (!frmImages[index].lock(fid)) {
            debugPrint("\n** Error loading pause window graphics! **\n");
            return -1;
        }
    }

    if (!messageListInit(&gPreferencesMessageList)) {
        // FIXME: Leaking graphics.
        return -1;
    }

    char path[COMPAT_MAX_PATH];
    snprintf(path, sizeof(path), "%s%s", asc_5186C8, "options.msg");
    if (!messageListLoad(&gPreferencesMessageList, path)) {
        // FIXME: Leaking graphics.
        return -1;
    }

    int pauseWindowX = (screenGetWidth() - frmImages[PAUSE_WINDOW_FRM_BACKGROUND].getWidth()) / 2;
    int pauseWindowY = (screenGetHeight() - frmImages[PAUSE_WINDOW_FRM_BACKGROUND].getHeight()) / 2;

    if (a1) {
        pauseWindowX -= 65;
        pauseWindowY -= 24;
    } else {
        pauseWindowY -= 54;
    }

    int window = windowCreate(pauseWindowX,
        pauseWindowY,
        frmImages[PAUSE_WINDOW_FRM_BACKGROUND].getWidth(),
        frmImages[PAUSE_WINDOW_FRM_BACKGROUND].getHeight(),
        256,
        WINDOW_MODAL | WINDOW_DONT_MOVE_TOP);
    if (window == -1) {
        messageListFree(&gPreferencesMessageList);

        debugPrint("\n** Error opening pause window! **\n");
        return -1;
    }

    unsigned char* windowBuffer = windowGetBuffer(window);
    memcpy(windowBuffer,
        frmImages[PAUSE_WINDOW_FRM_BACKGROUND].getData(),
        frmImages[PAUSE_WINDOW_FRM_BACKGROUND].getWidth() * frmImages[PAUSE_WINDOW_FRM_BACKGROUND].getHeight());

    blitBufferToBufferTrans(frmImages[PAUSE_WINDOW_FRM_DONE_BOX].getData(),
        frmImages[PAUSE_WINDOW_FRM_DONE_BOX].getWidth(),
        frmImages[PAUSE_WINDOW_FRM_DONE_BOX].getHeight(),
        frmImages[PAUSE_WINDOW_FRM_DONE_BOX].getWidth(),
        windowBuffer + frmImages[PAUSE_WINDOW_FRM_BACKGROUND].getWidth() * 42 + 13,
        frmImages[PAUSE_WINDOW_FRM_BACKGROUND].getWidth());

    gOptionsWindowOldFont = fontGetCurrent();
    fontSetCurrent(103);

    char* messageItemText;

    messageItemText = getmsg(&gPreferencesMessageList, &gPreferencesMessageListItem, 300);
    fontDrawText(windowBuffer + frmImages[PAUSE_WINDOW_FRM_BACKGROUND].getWidth() * 45 + 52,
        messageItemText,
        frmImages[PAUSE_WINDOW_FRM_BACKGROUND].getWidth(),
        frmImages[PAUSE_WINDOW_FRM_BACKGROUND].getWidth(),
        _colorTable[18979]);

    fontSetCurrent(104);

    messageItemText = getmsg(&gPreferencesMessageList, &gPreferencesMessageListItem, 301);
    strcpy(path, messageItemText);

    int length = fontGetStringWidth(path);
    fontDrawText(windowBuffer + frmImages[PAUSE_WINDOW_FRM_BACKGROUND].getWidth() * 10 + 2 + (frmImages[PAUSE_WINDOW_FRM_BACKGROUND].getWidth() - length) / 2,
        path,
        frmImages[PAUSE_WINDOW_FRM_BACKGROUND].getWidth(),
        frmImages[PAUSE_WINDOW_FRM_BACKGROUND].getWidth(),
        _colorTable[18979]);

    int doneBtn = buttonCreate(window,
        26,
        46,
        frmImages[PAUSE_WINDOW_FRM_LITTLE_RED_BUTTON_UP].getWidth(),
        frmImages[PAUSE_WINDOW_FRM_LITTLE_RED_BUTTON_UP].getHeight(),
        -1,
        -1,
        -1,
        504,
        frmImages[PAUSE_WINDOW_FRM_LITTLE_RED_BUTTON_UP].getData(),
        frmImages[PAUSE_WINDOW_FRM_LITTLE_RED_BUTTON_DOWN].getData(),
        nullptr,
        BUTTON_FLAG_TRANSPARENT);
    if (doneBtn != -1) {
        buttonSetCallbacks(doneBtn, _gsound_red_butt_press, _gsound_red_butt_release);
    }

    windowRefresh(window);

    bool done = false;
    while (!done) {
        sharedFpsLimiter.mark();

        int keyCode = inputGetInput();
        switch (keyCode) {
        case KEY_PLUS:
        case KEY_EQUAL:
            brightnessIncrease();
            break;
        case KEY_MINUS:
        case KEY_UNDERSCORE:
            brightnessDecrease();
            break;
        default:
            if (keyCode != -1 && keyCode != -2) {
                done = true;
            }

            if (_game_user_wants_to_quit != 0) {
                done = true;
            }
        }

        renderPresent();
        sharedFpsLimiter.throttle();
    }

    if (!a1) {
        tileWindowRefresh();
    }

    windowDestroy(window);
    messageListFree(&gPreferencesMessageList);

    if (!a1) {
        if (gameMouseWasVisible) {
            gameMouseObjectsShow();
        }

        if (gOptionsWindowIsoWasEnabled) {
            isoEnable();
        }

        colorCycleEnable();

        gameMouseSetCursor(MOUSE_CURSOR_ARROW);
    }

    fontSetCurrent(gOptionsWindowOldFont);

    return 0;
}

// 0x490748
static void _ShadeScreen(bool a1)
{
    if (a1) {
        mouseHideCursor();
    } else {
        mouseHideCursor();
        tileWindowRefresh();

        int windowWidth = windowGetWidth(gIsoWindow);
        int windowHeight = windowGetHeight(gIsoWindow);
        unsigned char* windowBuffer = windowGetBuffer(gIsoWindow);
        grayscalePaletteApply(windowBuffer, windowWidth, windowHeight, windowWidth);

        windowRefresh(gIsoWindow);
    }

    mouseShowCursor();
}

// init_options_menu
// 0x4928B8
int _init_options_menu()
{
    preferencesInit();

    grayscalePaletteUpdate(0, 255);

    return 0;
}

} // namespace fallout
