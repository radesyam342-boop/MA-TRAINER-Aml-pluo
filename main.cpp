// MA-Trainer AML (32-bit, GTA SA 2.00). Original CLEO trainer: M. Akmarullah
#include <mod/amlmod.h>
#include <mod/logger.h>
#include <stdint.h>
#include <time.h>

MYMOD(net.matrainer.aml, MATrainerAML, 0.1, MAkmarullah_port)

struct CRect { float left, top, right, bottom; };
struct CRGBA { uint8_t r, g, b, a; };

// Game functions
static void (*DrawRect)(const CRect&, const CRGBA&);
static void (*PrintString)(float, float, uint16_t*);
static void (*FontScale)(float);
static void (*FontColor)(CRGBA);
static void (*FontStyle)(uint8_t);
static void (*FontAlign)(uint8_t);
static void (*FontWrap)(float);
static void (*FontProp)(uint8_t);
static void (*FontBack)(uint8_t, uint8_t);
static void (*FontFlush)();
static void* (*FindPlayerPed)(int);
static void (*SetWanted)(void*, int);
static void (*Weapons1)();
static void (*Weapons2)();
static void (*Weapons3)();
static void (*MoneyCheat)();
static void (*SetClock)(uint8_t, uint8_t, uint8_t);
static void (*ForceWeather)(short);
static void (*ReleaseWeather)();
static int* RsGlobal; // [1] = width, [2] = height

enum Act { NONE, HEAL, ARMOUR, GOD, MONEY, W_CLEAR, W_UP, W_MAX, GUN1, GUN2, GUN3,
           T_MORNING, T_NOON, T_EVENING, T_NIGHT, WE_SUN, WE_CLOUD, WE_RAIN, WE_FOG, WE_AUTO };
struct Item { const char* text; Act act; };
struct Tab { const char* name; Item items[5]; int count; };

static const Tab tabs[] = {
    {"Player",  {{"Full health",HEAL},{"Full armour",ARMOUR},{"God mode",GOD},{"Money + heal",MONEY}}, 4},
    {"Wanted",  {{"Clear wanted",W_CLEAR},{"3 stars",W_UP},{"6 stars",W_MAX}}, 3},
    {"Weapons", {{"Weapon set 1",GUN1},{"Weapon set 2",GUN2},{"Weapon set 3",GUN3}}, 3},
    {"Time",    {{"Morning",T_MORNING},{"Noon",T_NOON},{"Evening",T_EVENING},{"Night",T_NIGHT}}, 4},
    {"Weather", {{"Sunny",WE_SUN},{"Cloudy",WE_CLOUD},{"Rainy",WE_RAIN},{"Foggy",WE_FOG},{"Auto",WE_AUTO}}, 5},
};
static const int TABS = 5;

static bool menuOpen = false, godMode = false;
static int curTab = 0, pending = NONE, grabbed = -1;
static long lastDraw = 0;

static long NowMs()
{
    timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

// Layout (all sizes follow screen height)
static float H() { return (float)RsGlobal[2]; }
static CRect Box(float x, float y, float w, float h) { CRect r = {x, y, x + w, y + h}; return r; }
static CRect OpenBtn() { return Box(H()*0.02f, H()*0.33f, H()*0.11f, H()*0.08f); }
static CRect TabBtn(int i) { return Box(H()*0.15f + i*H()*0.19f, H()*0.18f, H()*0.185f, H()*0.08f); }
static CRect ItemBtn(int i) { return Box(H()*0.15f, H()*0.27f + i*H()*0.09f, H()*0.50f, H()*0.085f); }
static bool Hit(const CRect& r, int x, int y) { return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom; }

static void Button(const CRect& r, const char* s, bool on)
{
    CRGBA bg = on ? CRGBA{200,120,0,230} : CRGBA{0,0,0,190};
    DrawRect(r, bg);
    uint16_t t[64]; int i = 0;
    for(; s[i] && i < 63; ++i) t[i] = (uint8_t)s[i];
    t[i] = 0;
    FontScale(H() / 600.0f); // text size
    FontColor(CRGBA{255,255,255,255});
    FontStyle(1); FontAlign(1); FontProp(1); FontBack(0, 0);
    FontWrap((float)RsGlobal[1]);
    PrintString(r.left + H()*0.012f, r.top + H()*0.022f, t);
    FontFlush();
}

static void RunAction(uint8_t* ped, int a)
{
    float* health = (float*)(ped + 0x544);
    float* maxHealth = (float*)(ped + 0x548);
    float* armour = (float*)(ped + 0x54C);
    switch(a)
    {
        case HEAL: *health = *maxHealth; break;
        case ARMOUR: *armour = 100.0f; break;
        case GOD: godMode = !godMode; break;
        case MONEY: if(MoneyCheat) MoneyCheat(); break;
        case W_CLEAR: if(SetWanted) SetWanted(ped, 0); break;
        case W_UP: if(SetWanted) SetWanted(ped, 3); break;
        case W_MAX: if(SetWanted) SetWanted(ped, 6); break;
        case GUN1: if(Weapons1) Weapons1(); break;
        case GUN2: if(Weapons2) Weapons2(); break;
        case GUN3: if(Weapons3) Weapons3(); break;
        case T_MORNING: if(SetClock) SetClock(7, 0, 0); break;
        case T_NOON: if(SetClock) SetClock(12, 0, 0); break;
        case T_EVENING: if(SetClock) SetClock(19, 0, 0); break;
        case T_NIGHT: if(SetClock) SetClock(0, 0, 0); break;
        case WE_SUN: if(ForceWeather) ForceWeather(1); break;
        case WE_CLOUD: if(ForceWeather) ForceWeather(4); break;
        case WE_RAIN: if(ForceWeather) ForceWeather(8); break;
        case WE_FOG: if(ForceWeather) ForceWeather(9); break;
        case WE_AUTO: if(ReleaseWeather) ReleaseWeather(); break;
    }
}

DECL_HOOKv(HudDraw)
{
    HudDraw();
    lastDraw = NowMs();

    uint8_t* ped = (uint8_t*)FindPlayerPed(-1);
    if(ped)
    {
        if(pending != NONE) RunAction(ped, pending);
        if(godMode) *(float*)(ped + 0x544) = *(float*)(ped + 0x548);
    }
    pending = NONE;

    Button(OpenBtn(), menuOpen ? "X" : "MA", false);
    if(!menuOpen) return;
    for(int i = 0; i < TABS; ++i) Button(TabBtn(i), tabs[i].name, i == curTab);
    for(int i = 0; i < tabs[curTab].count; ++i)
    {
        const Item& it = tabs[curTab].items[i];
        Button(ItemBtn(i), it.text, it.act == GOD && godMode);
    }
}

// type: 1 = release, 2 = press, 3 = move
DECL_HOOKv(TouchEvent, int type, int finger, int x, int y)
{
    if(finger == grabbed && type != 2)
    {
        if(type == 1) grabbed = -1;
        return; // the game must not see touches on our menu
    }
    if(type == 2 && NowMs() - lastDraw < 300) // only while the HUD is visible
    {
        bool used = false;
        if(Hit(OpenBtn(), x, y)) { menuOpen = !menuOpen; used = true; }
        else if(menuOpen)
        {
            for(int i = 0; i < TABS; ++i)
                if(Hit(TabBtn(i), x, y)) { curTab = i; used = true; }
            for(int i = 0; !used && i < tabs[curTab].count; ++i)
                if(Hit(ItemBtn(i), x, y)) { pending = tabs[curTab].items[i].act; used = true; }
        }
        if(used) { grabbed = finger; return; }
    }
    TouchEvent(type, finger, x, y);
}

ON_MOD_LOAD()
{
    logger->SetTag("MATrainer");
    void* game = aml->GetLibHandle("libGTASA.so");
    if(!game) { logger->Error("libGTASA.so not found"); return; }

    bool ok = true;
    #define SYM(var, name, needed) \
        *(void**)(&var) = (void*)aml->GetSym(game, name); \
        if(!var) { logger->Error("Missing: %s", name); if(needed) ok = false; }

    SYM(RsGlobal, "RsGlobal", true)
    SYM(DrawRect, "_ZN9CSprite2d8DrawRectERK5CRectRK5CRGBA", true)
    SYM(PrintString, "_ZN5CFont11PrintStringEffPt", true)
    SYM(FontScale, "_ZN5CFont8SetScaleEf", true)
    SYM(FontColor, "_ZN5CFont8SetColorE5CRGBA", true)
    SYM(FontStyle, "_ZN5CFont12SetFontStyleEh", true)
    SYM(FontAlign, "_ZN5CFont14SetOrientationEh", true)
    SYM(FontWrap, "_ZN5CFont8SetWrapxEf", true)
    SYM(FontProp, "_ZN5CFont15SetProportionalEh", true)
    SYM(FontBack, "_ZN5CFont13SetBackgroundEhh", true)
    SYM(FontFlush, "_ZN5CFont16RenderFontBufferEv", true)
    SYM(FindPlayerPed, "_Z13FindPlayerPedi", true)
    SYM(SetWanted, "_ZN10CPlayerPed16CheatWantedLevelEi", false)
    SYM(Weapons1, "_ZN6CCheat12WeaponCheat1Ev", false)
    SYM(Weapons2, "_ZN6CCheat12WeaponCheat2Ev", false)
    SYM(Weapons3, "_ZN6CCheat12WeaponCheat3Ev", false)
    SYM(MoneyCheat, "_ZN6CCheat22MoneyArmourHealthCheatEv", false)
    SYM(SetClock, "_ZN6CClock12SetGameClockEhhh", false)
    SYM(ForceWeather, "_ZN8CWeather15ForceWeatherNowEs", false)
    SYM(ReleaseWeather, "_ZN8CWeather14ReleaseWeatherEv", false)

    void* hud = (void*)aml->GetSym(game, "_ZN4CHud4DrawEv");
    void* touch = (void*)aml->GetSym(game, "_Z14AND_TouchEventiiii");
    if(!ok || !hud || !touch) { logger->Error("Unsupported game version"); return; }

    HOOK(HudDraw, hud);
    HOOK(TouchEvent, touch);
    logger->Info("MA-Trainer loaded");
}
