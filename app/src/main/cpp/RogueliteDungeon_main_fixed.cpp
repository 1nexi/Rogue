#define _CRT_SECURE_NO_WARNINGS  // Разрешает стандартные sprintf в MSVC без предупреждения C4996
#include <SDL.h>
#include <SDL_ttf.h>
#include <cstdint>
#include <thread>
using WORD = uint16_t;
static constexpr int VK_LEFT=37, VK_UP=38, VK_RIGHT=39, VK_DOWN=40, VK_SPACE=32, VK_RETURN=13, VK_ESCAPE=27;
static SDL_Window* gWindow=nullptr; static SDL_Renderer* gRenderer=nullptr; static TTF_Font* gFont=nullptr;
static bool gRunning=true, gTouch=false; static float gTouchX=0, gTouchY=0;
static const int CELL_W=10, CELL_H=20;
#include <vector>
#include <string>
#include <random>
#include <chrono>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <utility>
using namespace std;

// ======================= КОНСТАНТЫ =======================
const int SCR_W = 120, SCR_H = 40;
const int PLAY_X0 = 2, PLAY_Y0 = 2, PLAY_W = SCR_W-4, PLAY_H = SCR_H-11;
const WORD COL_DEF=7, COL_PLAYER=11, COL_ENEMY=12, COL_BOSS=13, COL_ITEM=14,
           COL_WALL=8, COL_HP=10, COL_PROJ=14, COL_MENU=15, COL_GOLD=14;

char screenChar[SCR_H][SCR_W];
WORD screenAttr[SCR_H][SCR_W];
mt19937 rng((unsigned)chrono::steady_clock::now().time_since_epoch().count());
int randInt(int lo, int hi) { return uniform_int_distribution<int>(lo, hi)(rng); }
bool keyState[256], prevKeyState[256], physicalKeyState[256];

void updateKeys() {
    for (int i=0;i<256;i++) { prevKeyState[i]=keyState[i]; keyState[i]=physicalKeyState[i]; }
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type==SDL_QUIT) gRunning=false;
        if (e.type==SDL_KEYDOWN || e.type==SDL_KEYUP) {
            int k=0; SDL_Keycode c=e.key.keysym.sym;
            if (c>=SDLK_a && c<=SDLK_z) k=(int)('A'+(c-SDLK_a));
            else if(c==SDLK_LEFT) k=VK_LEFT; else if(c==SDLK_UP) k=VK_UP;
            else if(c==SDLK_RIGHT) k=VK_RIGHT; else if(c==SDLK_DOWN) k=VK_DOWN;
            else if(c==SDLK_SPACE) k=VK_SPACE; else if(c==SDLK_RETURN) k=VK_RETURN; else if(c==SDLK_ESCAPE) k=VK_ESCAPE;
            if(k>=0 && k<256) physicalKeyState[k]=(e.type==SDL_KEYDOWN);
        }
        if(e.type==SDL_FINGERDOWN || e.type==SDL_FINGERMOTION) { gTouch=true; gTouchX=e.tfinger.x; gTouchY=e.tfinger.y; }
        if(e.type==SDL_FINGERUP) gTouch=false;
        if(e.type==SDL_MOUSEBUTTONDOWN) { gTouch=true; gTouchX=(float)e.button.x/1200.0f; gTouchY=(float)e.button.y/800.0f; }
        if(e.type==SDL_MOUSEMOTION && (e.motion.state&SDL_BUTTON_LMASK)) { gTouch=true; gTouchX=(float)e.motion.x/1200.0f; gTouchY=(float)e.motion.y/800.0f; }
        if(e.type==SDL_MOUSEBUTTONUP) gTouch=false;
    }
    if(gTouch) {
        float x=gTouchX, y=gTouchY;
        if(x<0.43f && y>0.58f) { float dx=x-0.21f, dy=y-0.79f; if(fabs(dx)+fabs(dy)>0.035f) { if(fabs(dx)>fabs(dy)) keyState[dx<0?'A':'D']=true; else keyState[dy<0?'W':'S']=true; } }
        else if(x>0.76f && y>0.70f) keyState['J']=true;
        else if(x>0.76f && y>0.43f) keyState['Q']=true;
        else if(x>0.48f && x<0.72f && y>0.75f) keyState['E']=true;
        else if(x>0.90f && y<0.18f) keyState['P']=true;
    }
    if(!gRunning) keyState[VK_ESCAPE]=true;
}
bool keyHeld(int vk)    { return vk >= 0 && vk < 256 && keyState[vk]; }
bool keyPressed(int vk) { return vk >= 0 && vk < 256 && keyState[vk] && !prevKeyState[vk]; }

// ======================= КОНСОЛЬ =======================
bool setupConsole() {
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengles2");
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return false;
    }

    if (TTF_Init() != 0) {
        SDL_Log("TTF_Init failed: %s", TTF_GetError());
        SDL_Quit();
        return false;
    }

    gWindow = SDL_CreateWindow(
        "Roguelite Dungeon",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        1200, 800,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE
    );
    if (!gWindow) {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        TTF_Quit();
        SDL_Quit();
        return false;
    }

    // Software renderer is a safe fallback on devices where accelerated
    // renderer creation is unavailable.
    gRenderer = SDL_CreateRenderer(
        gWindow, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC
    );
    if (!gRenderer) {
        SDL_Log("Accelerated renderer failed: %s", SDL_GetError());
        gRenderer = SDL_CreateRenderer(gWindow, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!gRenderer) {
        SDL_Log("SDL_CreateRenderer failed: %s", SDL_GetError());
        SDL_DestroyWindow(gWindow);
        gWindow = nullptr;
        TTF_Quit();
        SDL_Quit();
        return false;
    }

    SDL_RenderSetLogicalSize(gRenderer, 1200, 800);
    SDL_SetRenderDrawBlendMode(gRenderer, SDL_BLENDMODE_BLEND);

    gFont = TTF_OpenFont("assets/fonts/DejaVuSansMono.ttf", 16);
    if (!gFont) {
        SDL_Log("Bundled font unavailable: %s", TTF_GetError());
        gFont = TTF_OpenFont("/system/fonts/Roboto-Regular.ttf", 16);
    }
    if (!gFont) {
        SDL_Log("System font unavailable: %s", TTF_GetError());
        // Do not abort: the game can still run, although text will not render.
    }

    return true;
}

void shutdownConsole() {
    if (gFont) { TTF_CloseFont(gFont); gFont = nullptr; }
    if (gRenderer) { SDL_DestroyRenderer(gRenderer); gRenderer = nullptr; }
    if (gWindow) { SDL_DestroyWindow(gWindow); gWindow = nullptr; }
    TTF_Quit();
    SDL_Quit();
}
void clearScreen() {
    for (int y = 0; y < SCR_H; y++) for (int x = 0; x < SCR_W; x++) {
        screenChar[y][x] = ' '; screenAttr[y][x] = COL_DEF;
    }
}
void put(int x, int y, char c, WORD a = COL_DEF) {
    if (x >= 0 && x < SCR_W && y >= 0 && y < SCR_H) {
        screenChar[y][x] = c; screenAttr[y][x] = a;
    }
}
void putStr(int x, int y, const string& s, WORD a = COL_DEF) {
    for (int i = 0; i < (int)s.size(); i++) put(x+i, y, s[i], a);
}
void putCentered(int cx, int y, const string& s, WORD a = COL_DEF) {
    putStr(cx - (int)s.size()/2, y, s, a);
}
void blit() {
    static const SDL_Color palette[16]={{0,0,0,255},{0,0,170,255},{0,170,0,255},{0,170,170,255},{170,0,0,255},{170,0,170,255},{170,85,0,255},{170,170,170,255},{85,85,85,255},{85,85,255,255},{85,255,85,255},{85,255,255,255},{255,85,85,255},{255,85,255,255},{255,255,85,255},{255,255,255,255}};
    SDL_SetRenderDrawColor(gRenderer,0,0,0,255); SDL_RenderClear(gRenderer);
    if(gFont) for(int y=0;y<SCR_H;y++) for(int x=0;x<SCR_W;x++) if(screenChar[y][x]!=' ') {
        SDL_Color c=palette[screenAttr[y][x]&15]; char str[2]={screenChar[y][x],0};
        SDL_Surface* surf=TTF_RenderText_Solid(gFont,str,c); if(surf){ SDL_Texture* tex=SDL_CreateTextureFromSurface(gRenderer,surf); SDL_Rect dst={x*CELL_W,y*CELL_H,CELL_W,CELL_H}; SDL_RenderCopy(gRenderer,tex,nullptr,&dst); SDL_DestroyTexture(tex); SDL_FreeSurface(surf); }
    }
    // Touch HUD overlay (visual guide)
    SDL_SetRenderDrawBlendMode(gRenderer,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(gRenderer,80,90,130,90); SDL_Rect pad={30,600,270,170}; SDL_RenderFillRect(gRenderer,&pad);
    SDL_SetRenderDrawColor(gRenderer,170,70,55,120); SDL_Rect atk={920,610,120,120}; SDL_RenderFillRect(gRenderer,&atk);
    SDL_SetRenderDrawColor(gRenderer,45,95,170,120); SDL_Rect skill={1060,610,110,110}; SDL_RenderFillRect(gRenderer,&skill);
    SDL_SetRenderDrawColor(gRenderer,255,255,255,255); SDL_RenderPresent(gRenderer);
}
// ======================= СПРАЙТЫ =======================
struct Sprite { vector<string> lines; int ax, ay; };
Sprite makeSprite(vector<string> lines) {
    int w = 0; for (auto& l : lines) w = max(w, (int)l.size());
    return {lines, w/2, (int)lines.size()/2};
}
Sprite SPR_ARCHER, SPR_BARBARIAN, SPR_ASSASSIN, SPR_NECROMANCER;
Sprite SPR_GOBLIN, SPR_SLIME, SPR_BAT, SPR_SKELETON, SPR_ORC, SPR_MINIBOSS;
Sprite SPR_ANACONDA, SPR_BOSS_ORC, SPR_DRAGON, SPR_LICH, SPR_CREATOR;
Sprite SPR_CHEST, SPR_SHOP, SPR_MINION;

void initSprites() {
    SPR_ARCHER      = makeSprite({" o ", "/|>", "/ \\"});
    SPR_BARBARIAN   = makeSprite({" O ", "/|\\", "/ \\"});
    SPR_ASSASSIN    = makeSprite({" * ", "<|>", "/ \\"});
    SPR_NECROMANCER = makeSprite({" @ ", "/|\\", "/ \\"});
    SPR_GOBLIN   = makeSprite({" g ", "/|\\", "/ \\"});
    SPR_SLIME    = makeSprite({" ~ ", "/~\\", "\\~/"});
    SPR_BAT      = makeSprite({"\\b/", "(|)", "/ \\"});
    SPR_SKELETON = makeSprite({" s ", "/|\\", "|||"});
    SPR_ORC      = makeSprite({"[o]", "/|\\", "/ \\"});
    SPR_MINIBOSS = makeSprite({"/M\\", "[X]", "/|\\"});
    SPR_ANACONDA = makeSprite({
        "             /^----^\\",
        "    ________/  .  .  \\___",
        " __/   _      ___       \\____",
        "/   __/ \\____/   \\___         \\________",
        "\\__/               \\__________________\\______"
    });
    SPR_BOSS_ORC = makeSprite({
        "             .-========-.       ______",
        "            /  _    _    \\     /######\\",
        "           |  (o)  (o)   |    |########|",
        "           |      __     |     \\######/",
        "           |   .-====-.  |        ||",
        "       ____|  \\_/  \\__/  |____    ||",
        "      /     \\    ||     /     \\   ||",
        "     /  /|   '.__||__.'   |\\  \\  ||",
        "    |  | |   /|######|\\   | |  | ||",
        "    |  | |  / |######| \\  | |  | ||",
        "     \\  \\     |__||__|      /  /  \\/"
    });
    SPR_DRAGON   = makeSprite({
        "        /^\\                 /^\\",
        "       /   \\____     ____/   \\",
        "       /  /\\    \\___/    /\\  \\",
        "     /__/  \\     V     /  \\__\\",
        "        \\   \\  (o o)  /   /",
        "    _____\\___\\__^__/___/_____",
        "   /   _     /  |  \\     _   \\",
        "  /___/ \\___/   |   \\___/ \\___\\",
        "       /  /\\  / \\  /\\  \\",
        "      /__/  \\/   \\/  \\__\\"
    });
    SPR_LICH     = makeSprite({
        "             ______________",
        "        ____/______________\\____",
        "       /____/              \\____\\",
        "              .--.",
        "             /  _    _  \\",
        "            |  (x)  (x)  |",
        "            |     __     |",
        "       _____|  .-'  '-.  |_____",
        "      /  ___/\\  \\____/  /\\___  \\",
        "  ___/__/   \\ \\___||___/ /   \\__\\___",
        " <____      \\   /####\\   /      ____>",
        "      \\______\\_/######\\_/______/",
        "   ---o       /  /  \\  \\       o---",
        "       \\____/__/    \\__\\____/"
    });
    SPR_CREATOR  = makeSprite({
        "          __/\\__                         __/\\__",
        "       __/  /\\  \\__                   __/  /\\  \\__",
        "    __/   _/  \\_   \\__             __/   _/  \\_   \\__",
        "   /_____/      \\_____\\___________/_____/      \\_____\\",
        "       \\          .-----------------.          /",
        "        \\        /                   \\        /",
        "         \\      |       .-------.     |      /",
        "          \\     |      /  .---.  \\    |     /",
        "           \\    |     |  /  @  \\  |   |    /",
        "            \\   |     |  \\     /  |   |   /",
        "             \\  |      \\  '---'  /    |  /",
        "              \\  \\       '-----'     /  /",
        "               \\  '-----------------'  /",
        "                \\_____________________/",
        "                  /  /           \\  \\",
        "                 /__/             \\__\\"
    });
    SPR_CHEST    = makeSprite({"+--+", "|$ |", "+--+"});
    SPR_SHOP     = makeSprite({"+--+", "|$$|", "+--+"});
    SPR_MINION   = makeSprite({" * ", "/|\\", "/ \\"});
}
void drawSprite(const Sprite& s, float tx, float ty, WORD attr) {
    int px = PLAY_X0 + (int)round(tx) - s.ax;
    int py = PLAY_Y0 + (int)round(ty) - s.ay;
    for (int i = 0; i < (int)s.lines.size(); i++)
        for (int j = 0; j < (int)s.lines[i].size(); j++)
            if (s.lines[i][j] != ' ') put(px+j, py+i, s.lines[i][j], attr);
}

// ---- Спрайт карты (рисуем вручную) ----
void drawCardSprite(int cx, int cy, char symbol, WORD color) {
    int x = cx - 1, y = cy - 1;
    put(x, y, '+', color); put(x+1, y, '-', color); put(x+2, y, '+', color);
    put(x, y+1, '|', color); put(x+1, y+1, symbol, color); put(x+2, y+1, '|', color);
    put(x, y+2, '+', color); put(x+1, y+2, '-', color); put(x+2, y+2, '+', color);
}

// ======================= ТИПЫ =======================
enum PlayerClass { CLS_ARCHER=0, CLS_BARBARIAN, CLS_ASSASSIN, CLS_NECROMANCER };
const int ENEMY_GOBLIN=0, ENEMY_SLIME=1, ENEMY_BAT=2, ENEMY_SKELETON=3, ENEMY_ORC=4, ENEMY_MINIBOSS=10, ENEMY_ELITE=11;
const int BOSS_ANACONDA=20, BOSS_ORC=21, BOSS_DRAGON=22, BOSS_LICH=23, BOSS_CREATOR=24;
enum RoomType { ROOM_MONSTER, ROOM_TREASURE, ROOM_SHOP, ROOM_MINIBOSS, ROOM_BOSS };

// ---- Пассивные предметы (7 старых + 3 новых minion-апгрейда) ----
enum PassiveId {
    P_CRIT=0, P_VAMPIRIC, P_BOOTS, P_COIN, P_THORNS, P_RAPID, P_SHIELD,
    P_MINION_DMG, P_MINION_SPD, P_MINION_CNT,
    P_COUNT
};
struct PassiveDef { PassiveId id; const char* name; const char* desc; int price; };
PassiveDef PASSIVES[P_COUNT] = {
    {P_CRIT,       "Crit Ring",       "+10% crit chance",   55},
    {P_VAMPIRIC,   "Vampiric Amulet", "+1 HP per kill",     65},
    {P_BOOTS,      "Swift Boots",     "+20% speed",         45},
    {P_COIN,       "Lucky Coin",      "+25% gold",          35},
    {P_THORNS,     "Thorns",          "+1 thorns dmg",      55},
    {P_RAPID,      "Rapid Fire",      "-15% attack CD",     70},
    {P_SHIELD,     "Aegis Shield",    "+1 charge; blocks 50% damage", 80},
    {P_MINION_DMG, "Minion Power",    "+1 minion damage",   55},
    {P_MINION_SPD, "Minion Haste",    "-20% minion CD",     55},
    {P_MINION_CNT, "Minion Mastery",  "+2 minions on summon",70},
};
bool isMinionPassive(int idx) {
    return idx == P_MINION_DMG || idx == P_MINION_SPD || idx == P_MINION_CNT;
}

// ---- Карты (перманентные бусты) ----
enum CardId {
    CARD_HP=0, CARD_DMG, CARD_ASPD, CARD_CRIT, CARD_SPEED, CARD_GOLD, CARD_SHIELD,
    CARD_COUNT
};
struct CardDef { const char* name; const char* desc; char symbol; WORD color; int price; };
CardDef CARDS[CARD_COUNT] = {
    {"Vitality",  "+3 Max HP",       'H', 10, 50},
    {"Strength",  "+1 Damage",       'S', 12, 60},
    {"Swiftness", "-10% Attack CD",  'A', 11, 55},
    {"Precision", "+5% Crit",        'C', 14, 55},
    {"Agility",   "+15% Move Speed", 'M', 11, 45},
    {"Fortune",   "+20% Gold",       'G', 14, 50},
    {"Warding",   "+1 Shield Charge (50% block)",'W', 11, 65},
};

struct Player {
    float x, y;
    int hp, maxHp;
    int cls;
    float attackCD = 0, invulnTime = 0;
    float lastDx = 0, lastDy = -1;
    int permDamage = 0, gold = 0, kills = 0, cardsTaken = 0;
    float abilityCD = 0;
    float chargeTimer = 0; bool charging = false;
    float rageTime = 0;
    float rollInvuln = 0;
    // Пассивки
    float critChance = 0, lifesteal = 0, moveSpeedMul = 1.0f, goldMul = 1.0f;
    int thorns = 0;
    float attackCDMul = 1.0f;
    float shieldCD = 0, shieldTimer = 0;
    int shieldMaxCharges = 0, shieldCharges = 0;
    // Миньон-апгрейды (v1.1)
    int minionBonusDmg = 0;
    float minionSpdMul = 1.0f;
    int minionBonusCount = 0;
    int passivesTaken = 0;
};

struct Enemy {
    float x, y; int hp, maxHp, type;
    int phase = 1; bool alive = true, canSplit = true, hasSummoned = false;
    int state = 0;
    float stateTimer = 0, attackCD = 0, specialCD = 0;
    float strafeTimer = 0, strafeDir = 1, wavePhase = 0, hitFlash = 0;
    float teleportCD = 3, speed = 2;
};
const int ST_IDLE=0, ST_WINDUP=2, ST_RECOVER=4, ST_SPECIAL=6;

struct Projectile {
    float x, y, vx, vy; int damage; char ch; WORD attr;
    bool fromPlayer; float life; bool alive = true;
};
struct Minion { float x, y, attackCD = 0, life = 20; };
struct Item { float x, y; int type; bool alive = true; };
// Разрушаемые укрытия: блокируют выстрелы и движение игрока.
struct Cover { float x, y; int hp = 8; bool alive = true; };

Player player;
vector<Enemy> enemies, pendingSpawns;
vector<Projectile> projectiles;
vector<Minion> minions;
vector<Item> items;
vector<Cover> covers;
RoomType currentRoom;
int currentFloor = 1;

// v1.2: уровни сложности
enum Difficulty { DIFF_ADVENTURER=0, DIFF_SURVIVOR, DIFF_NIGHTMARE, DIFF_HELL };
int currentDifficulty = DIFF_ADVENTURER;
const char* DIFFICULTY_NAMES[] = {
    "Adventurer", "Survivor", "Nightmare", "Hell"
};
float enemyHpMultiplier() {
    const float v[] = {1.0f, 1.5f, 2.5f, 5.0f};
    return v[currentDifficulty];
}
float bossHpMultiplier() {
    const float v[] = {1.0f, 3.0f, 5.0f, 7.0f};
    return v[currentDifficulty];
}
float enemyDamageMultiplier() {
    const float v[] = {1.0f, 1.5f, 2.5f, 4.0f};
    return v[currentDifficulty];
}
float shopPriceMultiplier() {
    const float v[] = {1.0f, 1.5f, 2.5f, 2.5f};
    return v[currentDifficulty];
}
float difficultyGoldMultiplier() {
    const float v[] = {1.0f, 1.5f, 1.75f, 3.0f};
    return v[currentDifficulty];
}
int scaledPrice(int base) {
    return max(1, (int)round(base * shopPriceMultiplier()));
}
bool gameOver = false;
string statusMsg;
float statusMsgTimer = 0;

void killEnemy(Enemy& e);
void damagePlayer(int dmg, Enemy* attacker = nullptr);
void damageEnemy(Enemy& e, int dmg);

// ======================= ПАССИВЫ и КАРТЫ =======================
void applyPassive(PassiveId id) {
    ++player.passivesTaken;
    switch (id) {
        case P_CRIT:     player.critChance = min(0.50f, player.critChance + 0.10f); break;
        case P_VAMPIRIC: if (player.lifesteal < 3.0f) player.lifesteal += 1.0f; break;
        case P_BOOTS:    player.moveSpeedMul += 0.20f; break;
        case P_COIN:     player.goldMul += 0.25f; break;
        case P_THORNS:   player.thorns += 1; break;
        case P_RAPID:    player.attackCDMul *= 0.85f; break;
        case P_SHIELD:
            if (player.shieldMaxCharges == 0) { player.shieldCD = 10.0f; player.shieldCharges = 1; }
            player.shieldMaxCharges += 1; break;
        case P_MINION_DMG: player.minionBonusDmg += 1; break;
        case P_MINION_SPD: player.minionSpdMul *= 0.80f; break;
        case P_MINION_CNT: player.minionBonusCount += 2; break;
        default: break;
    }
}
void applyCard(CardId id) {
    player.cardsTaken++;
    switch (id) {
        case CARD_HP:     player.maxHp += 3; player.hp = min(player.maxHp, player.hp + 3); break;
        case CARD_DMG:    player.permDamage += 1; break;
        case CARD_ASPD:   player.attackCDMul *= 0.90f; break;
        case CARD_CRIT:   player.critChance = min(0.75f, player.critChance + 0.05f); break;
        case CARD_SPEED:  player.moveSpeedMul += 0.15f; break;
        case CARD_GOLD:   player.goldMul += 0.20f; break;
        case CARD_SHIELD:
            if (player.shieldMaxCharges == 0) { player.shieldCD = 10.0f; player.shieldCharges = 1; }
            player.shieldMaxCharges += 1; break;
        default: break;
    }
}
int countPassives() {
    // Считаем именно приобретённые пассивные предметы, а не выводим
    // их количество из характеристик, на которые также влияют карты.
    return player.passivesTaken;
}

// ======================= ИНИЦИАЛИЗАЦИЯ =======================
void initPlayer(int cls) {
    player = Player(); player.cls = cls;
    if (cls == CLS_ARCHER)         { player.hp = 7;  player.maxHp = 7;  }
    else if (cls == CLS_BARBARIAN) { player.hp = 15; player.maxHp = 15; }
    else if (cls == CLS_ASSASSIN)  { player.hp = 10; player.maxHp = 10; }
    else                            { player.hp = 12; player.maxHp = 12; }
}
Sprite getPlayerSprite() {
    switch (player.cls) {
        case CLS_ARCHER: return SPR_ARCHER;
        case CLS_BARBARIAN: return SPR_BARBARIAN;
        case CLS_ASSASSIN: return SPR_ASSASSIN;
        default: return SPR_NECROMANCER;
    }
}
Sprite getEnemySprite(int t) {
    switch (t) {
        case ENEMY_GOBLIN: return SPR_GOBLIN;
        case ENEMY_SLIME: return SPR_SLIME;
        case ENEMY_BAT: return SPR_BAT;
        case ENEMY_SKELETON: return SPR_SKELETON;
        case ENEMY_ORC: return SPR_ORC;
        case ENEMY_MINIBOSS: case ENEMY_ELITE: return SPR_MINIBOSS;
        case BOSS_ANACONDA: return SPR_ANACONDA;
        case BOSS_ORC: return SPR_BOSS_ORC;
        case BOSS_DRAGON: return SPR_DRAGON;
        case BOSS_LICH: return SPR_LICH;
        case BOSS_CREATOR: return SPR_CREATOR;
    }
    return SPR_GOBLIN;
}
WORD getEnemyColor(int t) { return t >= 20 ? COL_BOSS : COL_ENEMY; }

// ======================= СОЗДАНИЕ ВРАГОВ =======================
Enemy makeEnemy(int type, float x, float y) {
    Enemy e; e.x = x; e.y = y; e.type = type;
    switch (type) {
        case ENEMY_GOBLIN:   e.hp = e.maxHp = 3;  e.speed = 2.5f; break;
        case ENEMY_SLIME:    e.hp = e.maxHp = 4;  e.speed = 1.5f; break;
        case ENEMY_BAT:      e.hp = e.maxHp = 2;  e.speed = 4.0f; break;
        case ENEMY_SKELETON: e.hp = e.maxHp = 5;  e.speed = 2.0f; break;
        case ENEMY_ORC:      e.hp = e.maxHp = 8;  e.speed = 1.5f; break;
        case ENEMY_MINIBOSS: e.hp = e.maxHp = 20; e.speed = 2.0f; break;
        case ENEMY_ELITE:    e.hp = e.maxHp = 28; e.speed = 2.7f; break;
        case BOSS_ANACONDA:  e.hp = e.maxHp = 40; e.speed = 3.0f; break;
        case BOSS_ORC:       e.hp = e.maxHp = 60; e.speed = 1.5f; break;
        case BOSS_DRAGON:    e.hp = e.maxHp = 45; e.speed = 3.5f; break;
        case BOSS_LICH:      e.hp = e.maxHp = 35; e.speed = 2.0f; break;
        case BOSS_CREATOR:   e.hp = e.maxHp = 100;e.speed = 2.5f; break;
    }
    const float hpMul = (type >= BOSS_ANACONDA) ? bossHpMultiplier() : enemyHpMultiplier();
    e.maxHp = max(1, (int)round(e.maxHp * hpMul));
    e.hp = e.maxHp;
    e.strafeTimer = (float)randInt(10, 30) * 0.1f;
    if (type == ENEMY_ORC) e.specialCD = 3.0f + randInt(0, 20) * 0.1f;
    if (type == ENEMY_MINIBOSS || type == ENEMY_ELITE) e.specialCD = 4.0f;
    return e;
}
pair<float,float> findSpawnPos() {
    for (int i = 0; i < 50; i++) {
        float x = (float)randInt(3, PLAY_W-4), y = (float)randInt(3, PLAY_H-4);
        float d = sqrt((x-player.x)*(x-player.x)+(y-player.y)*(y-player.y));
        if (d > 6.0f) return {x, y};
    }
    return {(float)randInt(3, PLAY_W-4), (float)randInt(3, PLAY_H-4)};
}
void queueSpawn(int type, float x, float y, bool canSplit) {
    Enemy e = makeEnemy(type, x, y); e.canSplit = canSplit; pendingSpawns.push_back(e);
}
void processPendingSpawns() {
    for (auto& e : pendingSpawns) enemies.push_back(e);
    pendingSpawns.clear();
}
float getEnemyHitbox(const Enemy& e) {
    switch (e.type) {
        case ENEMY_ORC: return 1.5f; case ENEMY_MINIBOSS: return 1.8f;
        case BOSS_ANACONDA: return 2.0f; case BOSS_CREATOR: return 2.0f;
        case BOSS_ORC: case BOSS_DRAGON: case BOSS_LICH: return 1.5f;
        default: return 1.2f;
    }
}

// ======================= СМЕРТЬ ВРАГА =======================
int getGoldDrop(int t) {
    int base = 0;
    switch (t) {
        case ENEMY_GOBLIN: case ENEMY_SLIME: case ENEMY_BAT: base = randInt(1, 2); break;
        case ENEMY_SKELETON: base = randInt(2, 4); break;
        case ENEMY_ORC:      base = randInt(3, 5); break;
        case ENEMY_MINIBOSS: base = randInt(15, 25); break;
        case ENEMY_ELITE:    base = randInt(20, 32); break;
        case BOSS_ANACONDA: case BOSS_ORC: case BOSS_DRAGON: case BOSS_LICH:
            base = randInt(40, 60); break;
        case BOSS_CREATOR: base = randInt(80, 120); break;
    }
    return (int)round(base * player.goldMul * difficultyGoldMultiplier());
}
void killEnemy(Enemy& e) {
    if (!e.alive) return;
    e.alive = false;
    int g = getGoldDrop(e.type);
    player.gold += g; player.kills++;
    if (player.lifesteal > 0) player.hp = min(player.maxHp, player.hp + (int)player.lifesteal);
    if (e.type == ENEMY_SLIME && e.canSplit) {
        for (int i = 0; i < 2; i++) {
            Enemy s = makeEnemy(ENEMY_SLIME, e.x + (i==0?-1.5f:1.5f), e.y);
            s.hp = s.maxHp = 1; s.speed = 3.0f; s.canSplit = false;
            pendingSpawns.push_back(s);
        }
        statusMsg = "Slime splits!"; statusMsgTimer = 1.0f;
    } else {
        statusMsg = "+" + to_string(g) + "g"; statusMsgTimer = 0.4f;
    }
}
void damageEnemy(Enemy& e, int dmg) {
    if (!e.alive) return;
    e.hp -= dmg; e.hitFlash = 0.2f;
    if ((e.type == ENEMY_ORC || e.type == ENEMY_MINIBOSS || e.type == ENEMY_ELITE) &&
        (e.state == ST_WINDUP || e.state == ST_SPECIAL)) {
        e.state = ST_RECOVER; e.stateTimer = 0.5f;
    }
    if (e.hp <= 0) killEnemy(e);
}

// ======================= БОЙ =======================
float getDisplayDamage() {
    float base = 1.0f + player.permDamage;
    if (player.cls == CLS_ARCHER)         base *= 3;
    else if (player.cls == CLS_BARBARIAN) base *= 6;
    else if (player.cls == CLS_ASSASSIN)  base *= 2;
    else                                   base *= 3;
    if (player.rageTime > 0) base *= 2;
    return base;
}
int getMinionDamage() { return 3 + player.minionBonusDmg; }  // v1.1: 3 dmg base
float getMinionCD()   { return 1.2f * player.minionSpdMul; }

void damagePlayer(int dmg, Enemy* attacker) {
    dmg = max(1, (int)round(dmg * enemyDamageMultiplier()));
    if (player.rollInvuln > 0 || player.invulnTime > 0) return;

    // v1.2.2: one shield charge is consumed on a hit and blocks only 50% of damage.
    bool shieldUsed = player.shieldCharges > 0;
    if (shieldUsed) {
        player.shieldCharges--;
        dmg = max(1, (int)round(dmg * 0.5f));
    }

    player.hp -= dmg;
    player.invulnTime = 0.5f;
    statusMsg = shieldUsed
        ? "Shield broke! -" + to_string(dmg)
        : "Hit! -" + to_string(dmg);
    statusMsgTimer = 0.6f;

    if (attacker && player.thorns > 0 && attacker->alive) damageEnemy(*attacker, player.thorns);
    if (player.hp <= 0) { player.hp = 0; gameOver = true; }
}
void playerAttack(float power) {
    if (player.attackCD > 0) return;
    float dmg = getDisplayDamage() * power;
    bool crit = (player.critChance > 0 && randInt(0, 99) < (int)(player.critChance * 100));
    if (crit) { dmg *= 2; statusMsg = "CRIT!"; statusMsgTimer = 0.4f; }
    float dx = player.lastDx, dy = player.lastDy;
    if (dx == 0 && dy == 0) dy = -1;
    if (player.cls == CLS_ARCHER) {
        Projectile p = {player.x, player.y, dx*22, dy*22, (int)dmg, '|', COL_PROJ, true, 2.0f, true};
        projectiles.push_back(p); player.attackCD = 0.30f * player.attackCDMul;
    } else if (player.cls == CLS_BARBARIAN) {
        for (auto& e : enemies) if (e.alive) {
            float d = sqrt((e.x-player.x)*(e.x-player.x)+(e.y-player.y)*(e.y-player.y));
            if (d < 3.0f) damageEnemy(e, (int)dmg);
        }
        player.attackCD = 0.55f * player.attackCDMul;
    } else if (player.cls == CLS_ASSASSIN) {
        for (int i = -1; i <= 1; i++) {
            Projectile p = {player.x, player.y, dx*26+i*dy*6, dy*26-i*dx*6,
                            (int)dmg, '-', COL_PROJ, true, 1.5f, true};
            projectiles.push_back(p);
        }
        player.attackCD = 0.20f * player.attackCDMul;
    } else {
        Projectile p = {player.x, player.y, dx*18, dy*18, (int)dmg, '*', COL_PROJ, true, 2.0f, true};
        projectiles.push_back(p); player.attackCD = 0.40f * player.attackCDMul;
    }
}

// ======================= СПОСОБНОСТИ КЛАССОВ =======================
void doChargedShot(float power) {
    if (player.cls != CLS_ARCHER || power < 1.2f) return;
    float dmg = getDisplayDamage() * power;
    bool crit = (player.critChance > 0 && randInt(0, 99) < (int)(player.critChance * 100));
    if (crit) { dmg *= 2; statusMsg = "CRIT!"; statusMsgTimer = 0.4f; }
    float dx = player.lastDx, dy = player.lastDy;
    if (dx == 0 && dy == 0) dy = -1;
    Projectile p = {player.x, player.y, dx*32, dy*32, (int)dmg, '|', 15, true, 2.5f, true};
    projectiles.push_back(p);
    player.abilityCD = 1.0f;
    statusMsg = "Charged shot!"; statusMsgTimer = 0.5f;
}
void doRage() {
    if (player.cls != CLS_BARBARIAN || player.abilityCD > 0) return;
    player.rageTime = 5.0f; player.abilityCD = 15.0f;
    statusMsg = "RAGE! +100% damage!"; statusMsgTimer = 0.6f;
}
void doRoll() {
    if (player.cls != CLS_ASSASSIN || player.abilityCD > 0) return;
    float dx = player.lastDx, dy = player.lastDy;
    float len = sqrt(dx*dx + dy*dy);
    if (len > 0) { dx /= len; dy /= len; }
    // v1.2.1: длинный рывок ассасина на 30 тайлов
    player.x = max(0.0f, min((float)(PLAY_W-1), player.x + dx*30.0f));
    player.y = max(0.0f, min((float)(PLAY_H-1), player.y + dy*30.0f));
    player.abilityCD = 3.0f; player.rollInvuln = 0.4f;
    statusMsg = "Roll!"; statusMsgTimer = 0.4f;
}
void doSummon() {
    if (player.cls != CLS_NECROMANCER || player.abilityCD > 0) return;
    int count = 5 + player.minionBonusCount;  // v1.1: апгрейд количества
    for (int i = 0; i < count; i++) {
        Minion m;
        m.x = max(0.0f, min((float)(PLAY_W-1), player.x + (float)randInt(-2, 2)));
        m.y = max(0.0f, min((float)(PLAY_H-1), player.y + (float)randInt(-2, 2)));
        minions.push_back(m);
    }
    player.abilityCD = 25.0f;
    statusMsg = to_string(count) + " undead summoned!"; statusMsgTimer = 0.5f;
}

// ======================= AI ВРАГОВ (без изменений) =======================
void aiGoblin(Enemy& e, float dt, float dist, float nx, float ny) {
    e.strafeTimer -= dt;
    if (e.state == ST_WINDUP) {
        if (e.stateTimer <= 0) { if (dist < 2.2f) damagePlayer(1, &e); e.state = ST_RECOVER; e.stateTimer = 0.35f; }
        return;
    }
    if (e.state == ST_RECOVER) {
        e.x -= nx * e.speed * 0.7f * dt; e.y -= ny * e.speed * 0.7f * dt;
        if (e.stateTimer <= 0) e.state = ST_IDLE;
        return;
    }
    if (dist > 1.6f) { e.x += nx * e.speed * dt; e.y += ny * e.speed * dt; }
    if (e.strafeTimer <= 0 && dist < 6.0f) {
        e.x += -ny * e.strafeDir * e.speed * 2.4f * dt;
        e.y += nx * e.strafeDir * e.speed * 2.4f * dt;
        e.strafeTimer = 1.2f + randInt(0, 15) * 0.05f; e.strafeDir = -e.strafeDir;
    }
    if (dist < 2.0f && e.attackCD <= 0) { e.state = ST_WINDUP; e.stateTimer = 0.35f; e.attackCD = 1.5f; }
}
void aiSlime(Enemy& e, float dt, float dist, float nx, float ny) {
    if (e.state == ST_WINDUP) {
        if (e.stateTimer <= 0) {
            e.x += nx * 2.5f; e.y += ny * 2.5f;
            float dx = player.x - e.x, dy = player.y - e.y;
            if (sqrt(dx*dx + dy*dy) < 2.2f) damagePlayer(2, &e);
            e.state = ST_RECOVER; e.stateTimer = 0.4f; e.attackCD = 1.8f;
        }
        return;
    }
    if (e.state == ST_RECOVER) { if (e.stateTimer <= 0) e.state = ST_IDLE; return; }
    if (dist > 1.5f) { e.x += nx * e.speed * dt; e.y += ny * e.speed * dt; }
    if (dist < 5.0f && dist > 1.8f && e.attackCD <= 0) { e.state = ST_WINDUP; e.stateTimer = 0.5f; }
    if (dist < 1.5f && e.attackCD <= 0) { damagePlayer(1, &e); e.attackCD = 1.5f; }
}
void aiBat(Enemy& e, float dt, float dist, float nx, float ny) {
    e.wavePhase += dt * 10.0f; float wave = sin(e.wavePhase);
    if (e.state == ST_SPECIAL) {
        e.x += (nx - ny * wave * 0.5f) * e.speed * 1.4f * dt;
        e.y += (ny + nx * wave * 0.5f) * e.speed * 1.4f * dt;
        if (dist < 1.5f) { damagePlayer(1, &e); e.state = ST_IDLE; e.attackCD = 2.0f; e.x -= nx * 3.0f; e.y -= ny * 3.0f; }
        if (e.stateTimer <= 0) { e.state = ST_IDLE; e.attackCD = 1.5f; }
        return;
    }
    if (dist > 6.0f) { e.x += nx * e.speed * dt; e.y += ny * e.speed * dt; }
    else if (dist < 3.5f) { e.x -= nx * e.speed * 0.8f * dt; e.y -= ny * e.speed * 0.8f * dt; }
    else {
        e.x += -ny * e.speed * 0.9f * dt + nx * wave * 0.3f * dt;
        e.y += nx * e.speed * 0.9f * dt + ny * wave * 0.3f * dt;
    }
    if (e.attackCD <= 0 && dist < 7.0f && dist > 2.5f) { e.state = ST_SPECIAL; e.stateTimer = 1.5f; }
}
void aiSkeleton(Enemy& e, float dt, float dist, float nx, float ny) {
    // Скелет держит дистанцию и может обстреливать игрока почти через всю комнату.
    e.strafeTimer -= dt;
    if (dist < 3.0f) { e.x -= nx * e.speed * 1.2f * dt; e.y -= ny * e.speed * 1.2f * dt; }
    else if (dist > 14.0f) { e.x += nx * e.speed * dt; e.y += ny * e.speed * dt; }
    else {
        if (e.strafeTimer <= 0) { e.strafeDir = -e.strafeDir; e.strafeTimer = 1.0f + randInt(0, 10) * 0.1f; }
        e.x += -ny * e.strafeDir * e.speed * 0.6f * dt;
        e.y += nx * e.strafeDir * e.speed * 0.6f * dt;
    }
    if (e.state == ST_WINDUP) {
        if (e.stateTimer <= 0) {
            if (dist < 16.0f && dist > 2.0f) {
                Projectile p = {e.x, e.y, nx*18, ny*18, 1, 'o', COL_ENEMY, false, 2.5f, true};
                projectiles.push_back(p);
            }
            e.state = ST_RECOVER; e.stateTimer = 0.3f; e.attackCD = 1.5f;
        }
        return;
    }
    if (e.state == ST_RECOVER) { if (e.stateTimer <= 0) e.state = ST_IDLE; return; }
    if (dist < 16.0f && dist > 2.5f && e.attackCD <= 0) { e.state = ST_WINDUP; e.stateTimer = 0.35f; }
    if (dist < 1.5f && e.attackCD <= 0) { damagePlayer(2, &e); e.attackCD = 1.0f; }
}
void aiOrc(Enemy& e, float dt, float dist, float nx, float ny) {
    if (e.state == ST_WINDUP) {
        if (e.stateTimer <= 0) {
            if (dist < 2.5f) { damagePlayer(4, &e); e.state = ST_RECOVER; e.stateTimer = 0.7f; }
            else if (dist < 8.0f) { e.state = ST_SPECIAL; e.stateTimer = 0.8f; }
            else e.state = ST_IDLE;
        }
        return;
    }
    if (e.state == ST_SPECIAL) {
        e.x += nx * e.speed * 3.0f * dt; e.y += ny * e.speed * 3.0f * dt;
        if (dist < 2.0f) { damagePlayer(3, &e); e.state = ST_RECOVER; e.stateTimer = 0.6f; }
        if (e.stateTimer <= 0) { e.state = ST_RECOVER; e.stateTimer = 0.5f; }
        return;
    }
    if (e.state == ST_RECOVER) { if (e.stateTimer <= 0) e.state = ST_IDLE; return; }
    if (dist > 2.0f) { e.x += nx * e.speed * dt; e.y += ny * e.speed * dt; }
    if (dist < 2.5f && e.attackCD <= 0) { e.state = ST_WINDUP; e.stateTimer = 0.7f; e.attackCD = 2.5f; }
    else if (dist > 3.5f && dist < 7.0f && e.specialCD <= 0) {
        e.state = ST_WINDUP; e.stateTimer = 0.6f; e.specialCD = 5.0f;
    }
}
void aiMiniboss(Enemy& e, float dt, float dist, float nx, float ny) {
    if (!e.hasSummoned && e.hp < e.maxHp / 2) {
        e.hasSummoned = true;
        for (int i = 0; i < 2; i++) {
            pair<float, float> spawnPos = findSpawnPos();
            queueSpawn(ENEMY_GOBLIN, spawnPos.first, spawnPos.second, true);
        }
        statusMsg = "Miniboss summons reinforcements!"; statusMsgTimer = 1.5f;
    }
    if (e.state == ST_WINDUP) {
        if (e.stateTimer <= 0) { if (dist < 2.5f) damagePlayer(4, &e); e.state = ST_RECOVER; e.stateTimer = 0.5f; }
        return;
    }
    if (e.state == ST_RECOVER) { if (e.stateTimer <= 0) e.state = ST_IDLE; return; }
    if (dist > 1.8f) { e.x += nx * e.speed * dt; e.y += ny * e.speed * dt; }
    if (dist < 2.2f && e.attackCD <= 0) { e.state = ST_WINDUP; e.stateTimer = 0.5f; e.attackCD = 1.5f; }
    if (e.specialCD <= 0 && dist < 8.0f && dist > 2.0f) {
        for (int i = 0; i < 8; i++) {
            float a = i * 3.14159f * 2.0f / 8.0f;
            Projectile p = {e.x, e.y, (float)cos(a)*10, (float)sin(a)*10, 2, 'o', COL_ENEMY, false, 2.0f, true};
            projectiles.push_back(p);
        }
        e.specialCD = 6.0f; statusMsg = "Shockwave!"; statusMsgTimer = 1.0f;
    }
}
void bossProjectile(float x, float y, float vx, float vy, int damage, char ch='o', WORD color=COL_ENEMY, float life=3.0f) {
    Projectile p = {x, y, vx, vy, damage, ch, color, false, life, true};
    projectiles.push_back(p);
}
void bossAttack(Enemy& e, int attack, float nx, float ny, float dist) {
    // У каждого босса пять разных приёмов. Направление берётся от босса к игроку.
    const float px = -ny, py = nx;
    switch (e.type) {
    case BOSS_ANACONDA:
        switch (attack) {
        case 0: // Укус
            if (dist < 5.5f) damagePlayer(3, &e);
            break;
        case 1: // Рывок
            e.x += nx * 5.0f; e.y += ny * 5.0f;
            if (dist < 3.0f) damagePlayer(3, &e);
            break;
        case 2: // Ядовитый плевок
            bossProjectile(e.x,e.y,nx*10,ny*10,2,'*',10);
            bossProjectile(e.x,e.y,(nx+px*.25f)*10,(ny+py*.25f)*10,2,'*',10);
            bossProjectile(e.x,e.y,(nx-px*.25f)*10,(ny-py*.25f)*10,2,'*',10);
            break;
        case 3: // Хлыст хвостом — боковая пара
            bossProjectile(e.x,e.y,px*12,py*12,2,'~',12);
            bossProjectile(e.x,e.y,-px*12,-py*12,2,'~',12);
            break;
        case 4: // Кольцо яда
            for(int i=0;i<8;i++){ float a=i*6.2831853f/8; bossProjectile(e.x,e.y,cos(a)*8,sin(a)*8,2,'o',10); }
            break;
        }
        break;
    case BOSS_ORC:
        switch (attack) {
        case 0: if(dist<4.0f) damagePlayer(5,&e); break; // Удар дубинкой
        case 1: // Таран
            e.x += nx*6.0f; e.y += ny*6.0f;
            if(dist<4.5f) damagePlayer(4,&e);
            break;
        case 2: // Удар по земле
            for(int i=0;i<8;i++){float a=i*6.2831853f/8; bossProjectile(e.x,e.y,cos(a)*9,sin(a)*9,2,'#',8);}
            break;
        case 3: // Три тяжёлых камня
            for(int i=-1;i<=1;i++) bossProjectile(e.x,e.y,(nx+i*px*.3f)*11,(ny+i*py*.3f)*11,3,'O',8);
            break;
        case 4: // Широкий замах
            if(dist<6.0f) damagePlayer(4,&e);
            bossProjectile(e.x,e.y,px*10,py*10,2,'-',14);
            bossProjectile(e.x,e.y,-px*10,-py*10,2,'-',14);
            break;
        }
        break;
    case BOSS_DRAGON:
        switch (attack) {
        case 0: bossProjectile(e.x,e.y,nx*13,ny*13,3,'*',12); break; // Огненный шар
        case 1: // Огненный веер
            for(int i=-2;i<=2;i++) bossProjectile(e.x,e.y,(nx+i*px*.25f)*11,(ny+i*py*.25f)*11,2,'*',12);
            break;
        case 2: // Взрыв вокруг
            for(int i=0;i<10;i++){float a=i*6.2831853f/10; bossProjectile(e.x,e.y,cos(a)*9,sin(a)*9,2,'o',12);}
            break;
        case 3: // Воздушный таран
            e.x += nx*5.0f; e.y += ny*5.0f; if(dist<4.5f) damagePlayer(4,&e);
            break;
        case 4: // Двойной снаряд
            bossProjectile(e.x,e.y,(nx+px*.18f)*16,(ny+py*.18f)*16,3,'>',12);
            bossProjectile(e.x,e.y,(nx-px*.18f)*16,(ny-py*.18f)*16,3,'<',12);
            break;
        }
        break;
    case BOSS_LICH:
        switch (attack) {
        case 0: bossProjectile(e.x,e.y,nx*11,ny*11,2,'*',13); break;
        case 1: // Пять костяных пуль
            for(int i=-2;i<=2;i++) bossProjectile(e.x,e.y,(nx+i*px*.22f)*12,(ny+i*py*.22f)*12,2,'o',7);
            break;
        case 2: // Крест
            bossProjectile(e.x,e.y,10,0,2,'+',13); bossProjectile(e.x,e.y,-10,0,2,'+',13);
            bossProjectile(e.x,e.y,0,10,2,'+',13); bossProjectile(e.x,e.y,0,-10,2,'+',13);
            break;
        case 3: // Телепорт и выстрел
            e.x=max(4.0f,min((float)(PLAY_W-5),player.x+randInt(-8,8)));
            e.y=max(4.0f,min((float)(PLAY_H-5),player.y+randInt(-5,5)));
            bossProjectile(e.x,e.y,nx*15,ny*15,3,'!',13);
            break;
        case 4: // Самонаводящийся веер
            for(int i=-1;i<=1;i++) bossProjectile(e.x,e.y,(nx+i*px*.35f)*9,(ny+i*py*.35f)*9,3,';',10);
            break;
        }
        break;
    case BOSS_CREATOR:
        switch (attack) {
        case 0: // Луч
            bossProjectile(e.x,e.y,nx*18,ny*18,4,'=',15,2.0f);
            break;
        case 1: // Тройной залп
            for(int i=-1;i<=1;i++) bossProjectile(e.x,e.y,(nx+i*px*.3f)*13,(ny+i*py*.3f)*13,3,'*',13);
            break;
        case 2: // Звёздный круг
            for(int i=0;i<12;i++){float a=i*6.2831853f/12; bossProjectile(e.x,e.y,cos(a)*8,sin(a)*8,2,'+',14);}
            break;
        case 3: // Скачок к игроку
            e.x=max(3.0f,min((float)(PLAY_W-4),player.x-nx*5.0f));
            e.y=max(3.0f,min((float)(PLAY_H-4),player.y-ny*5.0f));
            if(dist<7.0f) damagePlayer(4,&e);
            break;
        case 4: // Вращающиеся диагонали
            for(int i=0;i<8;i++){float a=i*6.2831853f/8+0.3927f; bossProjectile(e.x,e.y,cos(a)*10,sin(a)*10,3,'x',15);}
            break;
        }
        break;
    }
}
void updateBoss(Enemy& e, float dt, float dist) {
    e.attackCD -= dt;
    e.teleportCD -= dt;
    float dx=player.x-e.x, dy=player.y-e.y;
    float nx=dx/max(dist,0.1f), ny=dy/max(dist,0.1f);
    if(e.type==BOSS_DRAGON) {
        if(dist<8.0f){e.x-=nx*e.speed*dt;e.y-=ny*e.speed*dt;}
        else if(dist>12.0f){e.x+=nx*e.speed*dt;e.y+=ny*e.speed*dt;}
    } else if(e.type==BOSS_LICH) {
        if(dist<5.0f){e.x-=nx*e.speed*.7f*dt;e.y-=ny*e.speed*.7f*dt;}
        else if(dist>9.0f){e.x+=nx*e.speed*.5f*dt;e.y+=ny*e.speed*.5f*dt;}
        if(e.teleportCD<=0){e.x=(float)randInt(5,PLAY_W-5);e.y=(float)randInt(5,PLAY_H-5);e.teleportCD=7.0f;}
    } else if(e.type==BOSS_CREATOR) {
        if(e.hp<e.maxHp/2 && e.phase==1){e.phase=2;statusMsg="THE CREATOR: PHASE 2!";statusMsgTimer=2.0f;}
        if(e.phase==1){e.x+=nx*e.speed*dt;e.y+=ny*e.speed*dt;}
        else {
            if(dist<9.0f){e.x-=nx*e.speed*dt;e.y-=ny*e.speed*dt;}
            if(e.teleportCD<=0){e.x=(float)randInt(5,PLAY_W-5);e.y=(float)randInt(5,PLAY_H-5);e.teleportCD=5.0f;}
        }
    } else {
        e.x+=nx*e.speed*dt;e.y+=ny*e.speed*dt;
    }
    if(e.attackCD<=0) {
        int attack=randInt(0,4);
        bossAttack(e,attack,nx,ny,dist);
        e.attackCD=(e.type==BOSS_CREATOR && e.phase==2)?0.85f:1.45f;
    }
    e.x=max(1.0f,min((float)(PLAY_W-2),e.x));
    e.y=max(2.0f,min((float)(PLAY_H-2),e.y));
}
void updateEnemy(Enemy& e, float dt) {
    float dx = player.x - e.x, dy = player.y - e.y;
    float dist = sqrt(dx*dx + dy*dy);
    float nx = dist > 0.1f ? dx / dist : 0, ny = dist > 0.1f ? dy / dist : 0;
    if (e.type >= 20) { updateBoss(e, dt, dist); return; }
    e.stateTimer -= dt; e.attackCD -= dt; e.specialCD -= dt;
    switch (e.type) {
        case ENEMY_GOBLIN:   aiGoblin(e, dt, dist, nx, ny); break;
        case ENEMY_SLIME:    aiSlime(e, dt, dist, nx, ny); break;
        case ENEMY_BAT:      aiBat(e, dt, dist, nx, ny); break;
        case ENEMY_SKELETON: aiSkeleton(e, dt, dist, nx, ny); break;
        case ENEMY_ORC:      aiOrc(e, dt, dist, nx, ny); break;
        case ENEMY_MINIBOSS: case ENEMY_ELITE: aiMiniboss(e, dt, dist, nx, ny); break;
    }
    e.x = max(0.0f, min((float)(PLAY_W-1), e.x));
    e.y = max(0.0f, min((float)(PLAY_H-1), e.y));
}

// ======================= ОБНОВЛЕНИЕ =======================
void updateProjectiles(float dt) {
    for (auto& p : projectiles) {
        if (!p.alive) continue;
        p.x += p.vx * dt; p.y += p.vy * dt; p.life -= dt;
        if (p.life <= 0 || p.x < 0 || p.x >= PLAY_W || p.y < 0 || p.y >= PLAY_H) { p.alive = false; continue; }
        if (p.fromPlayer) {
            bool hitCover=false;
            for(auto& c:covers) if(c.alive && fabs(p.x-c.x)<1.6f && fabs(p.y-c.y)<1.2f) {
                c.hp -= max(1,p.damage);
                if(c.hp<=0) { c.alive=false; statusMsg="Cover destroyed!"; statusMsgTimer=0.6f; }
                p.alive=false; hitCover=true; break;
            }
            if(hitCover) continue;
            for (auto& e : enemies) if (e.alive) {
                float hb = getEnemyHitbox(e);
                if (fabs(p.x - e.x) < hb && fabs(p.y - e.y) < hb) { damageEnemy(e, p.damage); p.alive = false; break; }
            }
        } else {
            if (fabs(p.x - player.x) < 1.2f && fabs(p.y - player.y) < 1.2f) {
                damagePlayer(p.damage, nullptr); p.alive = false;
            }
        }
    }
    projectiles.erase(remove_if(projectiles.begin(), projectiles.end(),
        [](const Projectile& p){ return !p.alive; }), projectiles.end());
}
void updateMinions(float dt) {
    int mdmg = getMinionDamage();   // v1.1: 3 + bonus
    float mcd = getMinionCD();       // v1.1: 1.2 * speed mul
    for (auto& m : minions) {
        m.life -= dt; m.attackCD -= dt;
        float bestDist = 99999; Enemy* target = nullptr;
        for (auto& e : enemies) if (e.alive) {
            float d = sqrt((e.x-m.x)*(e.x-m.x)+(e.y-m.y)*(e.y-m.y));
            if (d < bestDist) { bestDist = d; target = &e; }
        }
        if (target) {
            if (bestDist > 1.5f) {
                float dx = target->x - m.x, dy = target->y - m.y;
                m.x += dx / bestDist * 5.0f * dt;
                m.y += dy / bestDist * 5.0f * dt;
            } else if (m.attackCD <= 0) {
                damageEnemy(*target, mdmg);
                m.attackCD = mcd;
            }
        }
    }
    minions.erase(remove_if(minions.begin(), minions.end(),
        [](const Minion& m){ return m.life <= 0; }), minions.end());
}
void updateEnemies(float dt) {
    for (auto& e : enemies) if (e.alive) { e.hitFlash -= dt; updateEnemy(e, dt); }
    enemies.erase(remove_if(enemies.begin(), enemies.end(),
        [](const Enemy& e){ return !e.alive; }), enemies.end());
}
void updatePlayer(float dt) {
    player.attackCD -= dt; player.abilityCD -= dt;
    player.invulnTime -= dt; player.rollInvuln -= dt; player.rageTime -= dt;
    if (player.attackCD < 0) player.attackCD = 0;
    if (player.abilityCD < 0) player.abilityCD = 0;
    if (player.invulnTime < 0) player.invulnTime = 0;
    if (player.rollInvuln < 0) player.rollInvuln = 0;
    if (player.rageTime < 0) player.rageTime = 0;

    if (player.shieldMaxCharges > 0 && player.shieldCharges < player.shieldMaxCharges) {
        player.shieldTimer += dt;
        if (player.shieldTimer >= player.shieldCD) {
            player.shieldCharges++; player.shieldTimer = 0;
            statusMsg = "Shield ready!"; statusMsgTimer = 0.4f;
        }
    }

    float mx = 0, my = 0;
    if (keyHeld('A') || keyHeld(VK_LEFT)) mx -= 1;
    if (keyHeld('D') || keyHeld(VK_RIGHT)) mx += 1;
    if (keyHeld('W') || keyHeld(VK_UP)) my -= 1;
    if (keyHeld('S') || keyHeld(VK_DOWN)) my += 1;
    float speedMul = player.moveSpeedMul;
    if (player.charging) speedMul *= 0.5f;
    float len = sqrt(mx*mx + my*my);
    if (len > 0) {
        mx /= len; my /= len;
        float nextX=max(0.0f,min((float)(PLAY_W-1),player.x+mx*10.0f*speedMul*dt));
        float nextY=max(0.0f,min((float)(PLAY_H-1),player.y+my*10.0f*speedMul*dt));
        bool blocked=false;
        for(const auto& c:covers) if(c.alive && fabs(nextX-c.x)<1.2f && fabs(nextY-c.y)<1.2f) { blocked=true; break; }
        if(!blocked){player.x=nextX;player.y=nextY;}
        player.lastDx = mx; player.lastDy = my;
    }
    if (keyPressed('J') && !player.charging) playerAttack(1.0f);

    if (player.cls == CLS_ARCHER) {
        // v1.1: зарядка 1.0с (было 2.0с), множитель 1.0 (было 0.5) — макс. урон 2.0x сохранён
        if (keyPressed('Q') && player.abilityCD <= 0) { player.charging = true; player.chargeTimer = 0; }
        if (player.charging) {
            player.chargeTimer += dt;
            if (player.chargeTimer > 1.0f) player.chargeTimer = 1.0f;
            if (!keyHeld('Q')) {
                doChargedShot(1.0f + player.chargeTimer * 1.0f);
                player.charging = false;
            }
        }
    } else if (keyPressed('Q')) {
        switch (player.cls) {
            case CLS_BARBARIAN:   doRage(); break;
            case CLS_ASSASSIN:    doRoll(); break;
            case CLS_NECROMANCER: doSummon(); break;
        }
    }
}

// ======================= ГЕНЕРАЦИЯ =======================
vector<RoomType> generateFloor(int /*floor*/) {
    vector<RoomType> rooms;
    int numMonster = randInt(2, 4);
    for (int i = 0; i < numMonster; i++) rooms.push_back(ROOM_MONSTER);
    rooms.push_back(ROOM_TREASURE); rooms.push_back(ROOM_TREASURE);
    rooms.push_back(ROOM_SHOP);
    if (randInt(0, 2) == 0) rooms.push_back(ROOM_MINIBOSS);
    shuffle(rooms.begin(), rooms.end(), rng);
    rooms.push_back(ROOM_BOSS);
    return rooms;
}
void spawnMonsterRoom(int floor) {
    int count = randInt(3, 5) + (floor - 1) / 2;
    for (int i = 0; i < count; i++) {
        pair<float, float> spawnPos = findSpawnPos();
        float x = spawnPos.first;
        float y = spawnPos.second;
        int t, r = randInt(0, 100);
        if (floor == 1)      t = (r<50)?ENEMY_GOBLIN:(r<80?ENEMY_SLIME:ENEMY_BAT);
        else if (floor == 2) t = (r<30)?ENEMY_GOBLIN:(r<60?ENEMY_SLIME:(r<85?ENEMY_BAT:ENEMY_SKELETON));
        else if (floor == 3) t = (r<25)?ENEMY_SLIME:(r<55?ENEMY_BAT:(r<85?ENEMY_SKELETON:ENEMY_ORC));
        else if (floor == 4) t = (r<30)?ENEMY_SKELETON:(r<70?ENEMY_ORC:ENEMY_SLIME);
        else                 t = (r<40)?ENEMY_ORC:(r<75?ENEMY_SKELETON:ENEMY_BAT);
        if(floor>=2 && randInt(0,99)<(floor>=4?18:10)) t=ENEMY_ELITE;
        enemies.push_back(makeEnemy(t, x, y));
    }
}
void spawnMiniboss(int /*floor*/) {
    pair<float, float> bossSpawnPos = findSpawnPos();
    enemies.push_back(makeEnemy(ENEMY_MINIBOSS, bossSpawnPos.first, bossSpawnPos.second));
    for (int i = 0; i < 2; i++) {
        pair<float, float> minionSpawnPos = findSpawnPos();
        enemies.push_back(makeEnemy(ENEMY_GOBLIN, minionSpawnPos.first, minionSpawnPos.second));
    }
}
void spawnBoss(int floor) {
    int bt = (floor==1)?BOSS_ANACONDA:(floor==2)?BOSS_ORC:(floor==3)?BOSS_DRAGON:
             (floor==4)?BOSS_LICH:BOSS_CREATOR;
    enemies.push_back(makeEnemy(bt, PLAY_W/2.0f, 9.0f));
}
void spawnTreasure(int /*floor*/) {
    for (int i = 0; i < 2; i++) {
        Item it = {(float)randInt(10, PLAY_W-10), (float)randInt(5, PLAY_H-5), 0, true};
        items.push_back(it);
    }
}
void spawnShop(int /*floor*/) {
    Item it = {(float)(PLAY_W/2), (float)(PLAY_H/2-3), 99, true}; items.push_back(it);
}
void spawnRoomCover() {
    covers.clear();
    int count = randInt(2, 4);
    for(int i=0;i<count;i++) {
        float x=(float)randInt(8,PLAY_W-9);
        float y=(float)randInt(6,PLAY_H-7);
        float dx=x-player.x, dy=y-player.y;
        if(sqrt(dx*dx+dy*dy)<7.0f) continue;
        covers.push_back({x,y,8,true});
    }
}

// ======================= МАГАЗИН =======================
void drawBorder(); // объявление нужно до openShopModal()

struct ShopOffer { string name, desc; int price, type, passiveId; };

vector<ShopOffer> buildShopOffers() {
    vector<ShopOffer> pool;
    pool.push_back({"Health Potion", "+5 HP",           20, 0, -1});
    pool.push_back({"Iron Heart",    "+2 max HP",       30, 1, -1});
    pool.push_back({"Whetstone",     "+1 perm damage",  40, 2, -1});
    for (int i = 0; i < P_COUNT; i++) {
        // Minion-апгрейды только для некроманта
        if (isMinionPassive(i) && player.cls != CLS_NECROMANCER) continue;
        pool.push_back({PASSIVES[i].name, PASSIVES[i].desc, PASSIVES[i].price, 3, i});
    }
    for (auto& offer : pool) offer.price = scaledPrice(offer.price);
    shuffle(pool.begin(), pool.end(), rng);
    int n = min(4, (int)pool.size());
    return vector<ShopOffer>(pool.begin(), pool.begin() + n);
}

void openShopModal() {
    auto offers = buildShopOffers();
    // v1.1: 3 случайные карты в магазине (можно купить все 3)
    vector<CardId> cardPool;
    for (int i = 0; i < CARD_COUNT; i++) cardPool.push_back((CardId)i);
    shuffle(cardPool.begin(), cardPool.end(), rng);
    vector<CardId> shopCards;
    for (int i = 0; i < 3 && i < (int)cardPool.size(); i++) shopCards.push_back(cardPool[i]);
    vector<bool> cardBought(shopCards.size(), false);

    int sel = 0;
    int totalSlots = (int)offers.size() + (int)shopCards.size();
    if (totalSlots == 0) return;

    while (true) {
        updateKeys(); clearScreen(); drawBorder();
        char buf[256];
        putStr(SCR_W/2 - 10, 3, "=== SHOP ===", COL_ITEM);
        sprintf(buf, "Gold: %d   HP: %d/%d", player.gold, player.hp, player.maxHp);
        putStr(SCR_W/2 - 20, 5, buf, COL_GOLD);

        // Секция ITEMS
        putStr(SCR_W/2 - 40, 8, "--- ITEMS ---", COL_DEF);
        for (int i = 0; i < (int)offers.size(); i++) {
            WORD c = (i == sel) ? 15 : COL_DEF;
            if (offers[i].type == -1) c = COL_WALL;
            string pfx = (i == sel) ? ">> " : "   ";
            string sold = (offers[i].type == -1) ? "  [SOLD]" : "";
            putStr(SCR_W/2 - 40, 10 + i,
                pfx + offers[i].name + " - " + to_string(offers[i].price) + "g  (" + offers[i].desc + ")" + sold, c);
        }

        // Секция CARDS (3 карты в ряд)
        putStr(SCR_W/2 - 40, 14, "--- CARDS (up to 3 per visit) ---", COL_DEF);
        for (int i = 0; i < (int)shopCards.size(); i++) {
            int slot = (int)offers.size() + i;
            int cx = SCR_W/2 - 25 + i * 25;
            int cy = 18;
            WORD cardColor = (slot == sel) ? 15 : CARDS[shopCards[i]].color;
            if (cardBought[i]) cardColor = COL_WALL;
            drawCardSprite(cx, cy, CARDS[shopCards[i]].symbol, cardColor);
            if (slot == sel) putStr(cx - 1, cy - 3, "vvv", 15);
            WORD txtColor = (slot == sel) ? 15 : COL_DEF;
            putCentered(cx, cy + 3, CARDS[shopCards[i]].name, txtColor);
            putCentered(cx, cy + 4, CARDS[shopCards[i]].desc, txtColor);
            string priceLine = cardBought[i] ? "[SOLD]" : (to_string(scaledPrice(CARDS[shopCards[i]].price)) + "g");
            putCentered(cx, cy + 5, priceLine, cardBought[i] ? COL_WALL : COL_GOLD);
        }

        putStr(SCR_W/2 - 30, 27, "W/S: select   SPACE: buy   ESC: leave", COL_DEF);
        blit();

        if (keyPressed('W') || keyPressed(VK_UP)) sel = (sel + totalSlots - 1) % totalSlots;
        if (keyPressed('S') || keyPressed(VK_DOWN)) sel = (sel + 1) % totalSlots;

        if (keyPressed(VK_SPACE) || keyPressed(VK_RETURN)) {
            if (sel < (int)offers.size()) {
                if (offers[sel].type != -1 && player.gold >= offers[sel].price) {
                    player.gold -= offers[sel].price;
                    if (offers[sel].type == 0) player.hp = min(player.maxHp, player.hp + 5);
                    else if (offers[sel].type == 1) { player.maxHp += 2; player.hp += 2; }
                    else if (offers[sel].type == 2) player.permDamage += 1;
                    else if (offers[sel].type == 3) applyPassive((PassiveId)offers[sel].passiveId);
                    offers[sel].type = -1;
                }
            } else {
                int ci = sel - (int)offers.size();
                if (ci >= 0 && ci < (int)shopCards.size() &&
                    !cardBought[ci] && player.gold >= scaledPrice(CARDS[shopCards[ci]].price)) {
                    player.gold -= scaledPrice(CARDS[shopCards[ci]].price);
                    applyCard(shopCards[ci]);
                    cardBought[ci] = true;
                }
            }
        }
        if (keyPressed(VK_ESCAPE)) break;
        SDL_Delay(30);
    }
}

// ======================= ЭКРАН ВЫБОРА КАРТ =======================
void showCardChoice() {
    vector<CardId> pool;
    for (int i = 0; i < CARD_COUNT; i++) pool.push_back((CardId)i);
    shuffle(pool.begin(), pool.end(), rng);
    vector<CardId> choices;
    for (int i = 0; i < 3 && i < (int)pool.size(); i++) choices.push_back(pool[i]);

    int sel = 0;
    while (true) {
        updateKeys(); clearScreen();
        putStr(SCR_W/2 - 15, 4, "=== FLOOR CLEARED ===", COL_HP);
        char buf[128];
        sprintf(buf, "Gold: %d   HP: %d/%d   Cards: %d", player.gold, player.hp, player.maxHp, player.cardsTaken);
        putStr(SCR_W/2 - 22, 6, buf, COL_GOLD);
        putStr(SCR_W/2 - 18, 10, "Choose a Card (boost):", COL_MENU);

        for (int i = 0; i < (int)choices.size(); i++) {
            int cx = SCR_W/2 - 25 + i * 25;
            int cy = 18;
            WORD cardColor = (i == sel) ? 15 : CARDS[choices[i]].color;
            drawCardSprite(cx, cy, CARDS[choices[i]].symbol, cardColor);
            if (i == sel) putStr(cx - 1, cy - 3, "vvv", 15);
            WORD txtColor = (i == sel) ? 15 : COL_DEF;
            putCentered(cx, cy + 3, CARDS[choices[i]].name, txtColor);
            putCentered(cx, cy + 4, CARDS[choices[i]].desc, txtColor);
        }

        putStr(SCR_W/2 - 20, 30, "A/D: select   SPACE: confirm", COL_DEF);
        blit();

        if (keyPressed('A') || keyPressed(VK_LEFT)) sel = (sel + (int)choices.size() - 1) % (int)choices.size();
        if (keyPressed('D') || keyPressed(VK_RIGHT)) sel = (sel + 1) % (int)choices.size();
        if (keyPressed(VK_SPACE) || keyPressed(VK_RETURN)) {
            applyCard(choices[sel]);
            return;
        }
        SDL_Delay(30);
    }
}

// ======================= ОТРИСОВКА =======================
void drawBorder() {
    for (int x = 1; x < SCR_W-1; x++) { put(x, 1, '=', COL_WALL); put(x, SCR_H-9, '=', COL_WALL); }
    for (int y = 1; y < SCR_H-8; y++) { put(1, y, '|', COL_WALL); put(SCR_W-2, y, '|', COL_WALL); }
    put(1, 1, '+', COL_WALL); put(SCR_W-2, 1, '+', COL_WALL);
    put(1, SCR_H-9, '+', COL_WALL); put(SCR_W-2, SCR_H-9, '+', COL_WALL);
}
void drawStatusBar() {
    int y0 = SCR_H - 8;
    for (int x = 0; x < SCR_W; x++) put(x, y0, '-', COL_DEF);

    string hp = "HP: ";
    for (int i = 0; i < player.maxHp; i++) hp += (i < player.hp) ? "#" : ".";
    hp += " (" + to_string(player.hp) + "/" + to_string(player.maxHp) + ")";
    if (player.shieldMaxCharges > 0)
        hp += " SH:" + to_string(player.shieldCharges) + "/" + to_string(player.shieldMaxCharges);
    putStr(2, y0+1, hp, COL_HP);

    const char* cnames[] = {"Archer","Barbarian","Assassin","Necromancer"};
    char buf[256];
    int safeClass = max(0, min(player.cls, 3));
    sprintf(buf, "%s  DMG:%d  Gold:%d  Kills:%d  Passives:%d  Cards:%d",
        cnames[safeClass], (int)getDisplayDamage(), player.gold, player.kills,
        countPassives(), player.cardsTaken);
    putStr(2, y0+2, buf, COL_PLAYER);

    if (player.cls == CLS_ARCHER) {
        if (player.charging)
            sprintf(buf, "Charged Shot: CHARGING %.1f/1.0  (release Q)", player.chargeTimer);
        else if (player.abilityCD > 0) sprintf(buf, "Charged Shot: CD %.1f", player.abilityCD);
        else sprintf(buf, "Charged Shot: READY  (hold Q, then release)");
    } else if (player.cls == CLS_BARBARIAN) {
        if (player.rageTime > 0) sprintf(buf, "RAGE ACTIVE: %.1fs (x2 dmg)", player.rageTime);
        else if (player.abilityCD > 0) sprintf(buf, "Rage: CD %.1fs", player.abilityCD);
        else sprintf(buf, "Rage: READY  (Q)");
    } else if (player.cls == CLS_ASSASSIN) {
        if (player.abilityCD > 0) sprintf(buf, "Roll: CD %.1fs", player.abilityCD);
        else sprintf(buf, "Roll: READY  (Q)");
    } else {
        sprintf(buf, "Summon: %s  CD:%.1fs  Minions:%d (dmg:%d, cd:%.1fs)",
            player.abilityCD > 0 ? "CD" : "READY", player.abilityCD,
            (int)minions.size(), getMinionDamage(), getMinionCD());
    }
    putStr(2, y0+3, buf, COL_ITEM);

    if (player.critChance > 0 || player.goldMul > 1.0f || player.moveSpeedMul > 1.0f || player.thorns > 0) {
        sprintf(buf, "Crit:%.0f%% Gold:%.0f%% Speed:%.0f%% Thorns:%d CD:%.0f%%",
            player.critChance*100, (player.goldMul-1)*100,
            (player.moveSpeedMul-1)*100, player.thorns, player.attackCDMul*100);
        putStr(2, y0+4, buf, COL_ITEM);
    }
    if (statusMsgTimer > 0) putStr(2, y0+5, statusMsg, COL_ITEM);

    const char* roomNames[] = {"Monster","Treasure","Shop","Miniboss","BOSS"};
    int safeRoom = max(0, min((int)currentRoom, 4));
    sprintf(buf, "Floor %d/5  %s  Room:%s  Enemies:%d", currentFloor, DIFFICULTY_NAMES[currentDifficulty], roomNames[safeRoom], (int)enemies.size());
    putStr(SCR_W - 50, y0+1, buf, COL_ITEM);

    putStr(SCR_W - 65, y0+5, "WASD:move J:attack Q:ability E:shop P:pause [#]cover", COL_DEF);
}
void drawRoomDecor() {
    // Небольшие ASCII-декорации по краям комнаты; не закрывают игровую область.
    for(int x=7;x<PLAY_W-5;x+=17) {
        put(PLAY_X0+x, PLAY_Y0+2, '.', COL_WALL);
        put(PLAY_X0+x+1, PLAY_Y0+2, '`', COL_WALL);
        put(PLAY_X0+x, PLAY_Y0+PLAY_H-3, '.', COL_WALL);
    }
    for(int y=6;y<PLAY_H-5;y+=9) {
        put(PLAY_X0+3, PLAY_Y0+y, ':', COL_WALL);
        put(PLAY_X0+PLAY_W-4, PLAY_Y0+y, ':', COL_WALL);
    }
}
void drawEntities() {
    for(const auto& c:covers) if(c.alive) {
        put(PLAY_X0+(int)c.x-1,PLAY_Y0+(int)c.y,'[',8);
        put(PLAY_X0+(int)c.x,PLAY_Y0+(int)c.y,'#',8);
        put(PLAY_X0+(int)c.x+1,PLAY_Y0+(int)c.y,']',8);
    }
    for (auto& it : items) {
        if (!it.alive) continue;
        if (it.type == 99) {
            drawSprite(SPR_SHOP, it.x, it.y, COL_ITEM);
            float d = sqrt((it.x-player.x)*(it.x-player.x)+(it.y-player.y)*(it.y-player.y));
            if (d < 3.0f) putStr(PLAY_X0 + (int)it.x - 4, PLAY_Y0 + (int)it.y - 3, "[E] Shop", COL_GOLD);
        } else drawSprite(SPR_CHEST, it.x, it.y, COL_ITEM);
    }
    for (auto& e : enemies) if (e.alive) {
        WORD c = e.hitFlash > 0 ? 15 : getEnemyColor(e.type);
        drawSprite(getEnemySprite(e.type), e.x, e.y, c);
        if (e.state == ST_WINDUP) put(PLAY_X0+(int)e.x, PLAY_Y0+(int)e.y-3, '!', 14);
    }
    for (auto& m : minions) drawSprite(SPR_MINION, m.x, m.y, 10);
    drawSprite(getPlayerSprite(), player.x, player.y,
        (player.rollInvuln > 0 || player.invulnTime > 0) ? 15 : COL_PLAYER);
    for (auto& p : projectiles)
        put(PLAY_X0 + (int)round(p.x), PLAY_Y0 + (int)round(p.y), p.ch, p.attr);
}

// ======================= ИГРОВОЙ ЦИКЛ КОМНАТЫ =======================
bool playRoom(RoomType rt, int floor) {
    currentRoom = rt;
    enemies.clear(); projectiles.clear(); minions.clear(); items.clear(); pendingSpawns.clear(); covers.clear();
    gameOver = false;
    player.x = PLAY_W / 2.0f; player.y = PLAY_H - 3.0f;
    player.attackCD = 0; player.abilityCD = 0; player.rollInvuln = 0;
    player.rageTime = 0; player.charging = false; player.chargeTimer = 0;

    switch (rt) {
        case ROOM_MONSTER:  spawnMonsterRoom(floor); spawnRoomCover(); break;
        case ROOM_MINIBOSS: spawnMiniboss(floor); spawnRoomCover(); break;
        case ROOM_BOSS:     spawnBoss(floor); spawnRoomCover(); break;
        case ROOM_TREASURE: spawnTreasure(floor); break;
        case ROOM_SHOP:     spawnShop(floor); break;
    }

    auto last = chrono::steady_clock::now();
    bool cleared = false, shopDone = false;
    bool paused = false;
    float doneDelay = 0;

    while (!cleared && !gameOver) {
        updateKeys();
        if (keyPressed('P')) paused = !paused;
        if (paused) {
            clearScreen();
            putCentered(SCR_W/2, 15, "=== PAUSED ===", COL_MENU);
            putCentered(SCR_W/2, 18, "Press P to resume", COL_DEF);
            putCentered(SCR_W/2, 21, "Game simulation is stopped", COL_DEF);
            blit();
            last = chrono::steady_clock::now();
            SDL_Delay(30);
            continue;
        }
        auto now = chrono::steady_clock::now();
        float dt = chrono::duration<float>(now - last).count();
        last = now;
        if (dt < 0.0f) dt = 0.0f;
        if (dt > 0.1f) dt = 0.1f;

        updatePlayer(dt);
        updateEnemies(dt);
        updateProjectiles(dt);
        updateMinions(dt);
        processPendingSpawns();
        if (statusMsgTimer > 0) statusMsgTimer -= dt;

        for (auto& it : items) {
            if (!it.alive && it.type == 0) continue;
            float d = sqrt((it.x-player.x)*(it.x-player.x)+(it.y-player.y)*(it.y-player.y));
            if (it.type == 99) {
                if (d < 2.5f && keyPressed('E') && !shopDone) { openShopModal(); shopDone = true; }
            } else if (it.type == 0 && d < 1.6f) {
                it.alive = false;
                // v1.1: золото с сундука 10-30
                int g = (int)round(randInt(10, 30) * player.goldMul * difficultyGoldMultiplier());
                player.gold += g;
                string bonus = "";
                if (randInt(0, 99) < 40) {
                    vector<PassiveId> pool;
                    for (int i = 0; i < P_COUNT; i++) {
                        if (isMinionPassive(i) && player.cls != CLS_NECROMANCER) continue;
                        pool.push_back((PassiveId)i);
                    }
                    if (!pool.empty()) {
                        PassiveId pid = pool[randInt(0, (int)pool.size() - 1)];
                        applyPassive(pid);
                        bonus = " + " + string(PASSIVES[pid].name);
                    }
                }
                statusMsg = "+" + to_string(g) + "g" + bonus;
                statusMsgTimer = 1.2f;
            }
        }
        items.erase(remove_if(items.begin(), items.end(),
            [](const Item& i){ return !i.alive; }), items.end());

        if (rt == ROOM_MONSTER || rt == ROOM_MINIBOSS || rt == ROOM_BOSS) {
            if (enemies.empty()) { doneDelay += dt; if (doneDelay > 0.5f) cleared = true; }
        } else if (rt == ROOM_TREASURE) {
            if (items.empty()) { doneDelay += dt; if (doneDelay > 0.3f) cleared = true; }
        } else if (rt == ROOM_SHOP) {
            if (shopDone) cleared = true;
        }

        clearScreen(); drawBorder(); drawRoomDecor(); drawEntities(); drawStatusBar(); blit();
        SDL_Delay(30);
    }
    return !gameOver;
}

// ======================= МЕНЮ =======================
int showDifficultyMenu() {
    int sel=0;
    const char* names[]={"Adventurer (x1.0)","Survivor (x1.5)","Nightmare (x2.5)","Hell (HP x5, DMG x4)"};
    const char* details[]={
        "Current v1.1 balance",
        "Enemy HP/DMG, prices and gold x1.5",
        "Enemy HP/DMG and prices x2.5, gold x1.75",
        "Enemy HP x5, damage x4, prices x2.5, gold x3"
    };
    while(true) {
        updateKeys(); clearScreen();
        putCentered(SCR_W/2,5,"=== SELECT DIFFICULTY ===",COL_MENU);
        for(int i=0;i<4;i++) {
            WORD c=(i==sel)?15:COL_DEF;
            putStr(SCR_W/2-29,10+i*3,(i==sel?"> ":"  ")+string(names[i]),c);
            putStr(SCR_W/2-27,11+i*3,details[i],c);
        }
        putCentered(SCR_W/2,27,"W/S: select   ENTER: confirm",COL_DEF);
        blit();
        if(keyPressed('W')||keyPressed(VK_UP)) sel=(sel+3)%4;
        if(keyPressed('S')||keyPressed(VK_DOWN)) sel=(sel+1)%4;
        if(keyPressed(VK_RETURN)||keyPressed(VK_SPACE)) return sel;
        if(keyPressed(VK_ESCAPE)) return -1;
        SDL_Delay(30);
    }
}
int showCharacterMenu() {
    int sel = 0;
    const char* names[] = {"Archer", "Barbarian", "Assassin", "Necromancer"};
    const char* descs[] = {
        "HP 7  | Q: Charged Shot (hold 1s, release)",
        "HP 15 | Q: Rage (x2 dmg 5s, 15s CD)",
        "HP 10 | Q: Roll (dash + 0.4s invuln, 3s CD)",
        "HP 12 | Q: Summon undead (25s CD)"
    };
    while (true) {
        updateKeys(); clearScreen();
        putStr(SCR_W/2 - 20, 4, "=== ROGUELITE DUNGEON v1.2.1 ===", COL_MENU);
        putStr(SCR_W/2 - 12, 8, "Choose your class:", COL_MENU);
        for (int i = 0; i < 4; i++) {
            WORD c = (i == sel) ? 15 : COL_DEF;
            putStr(SCR_W/2 - 24, 12 + i*2, (i==sel?" > ":"   ") + string(names[i]), c);
            putStr(SCR_W/2 - 24, 13 + i*2, "   " + string(descs[i]), c);
        }
        putStr(SCR_W/2 - 15, 24, "W/S: select   ENTER: confirm   ESC: quit", COL_DEF);
        blit();
        if (keyPressed('W') || keyPressed(VK_UP)) sel = (sel + 3) % 4;
        if (keyPressed('S') || keyPressed(VK_DOWN)) sel = (sel + 1) % 4;
        if (keyPressed(VK_RETURN) || keyPressed(VK_SPACE)) return sel;
        if (keyPressed(VK_ESCAPE)) return -1;
        SDL_Delay(30);
    }
}
void showEndScreen(bool victory) {
    clearScreen();
    char buf[128];
    if (victory) {
        putStr(SCR_W/2 - 10, 12, "=== VICTORY! ===", COL_HP);
        putStr(SCR_W/2 - 18, 14, "You cleared all 5 floors!", COL_HP);
    } else {
        putStr(SCR_W/2 - 10, 12, "=== GAME OVER ===", COL_ENEMY);
        putStr(SCR_W/2 - 20, 14, "You have fallen in the dungeon...", COL_ENEMY);
    }
    sprintf(buf, "Gold: %d  Kills: %d  Passives: %d  Cards: %d",
        player.gold, player.kills, countPassives(), player.cardsTaken);
    putStr(SCR_W/2 - 22, 17, buf, COL_GOLD);
    putStr(SCR_W/2 - 10, 21, "Press SPACE...", COL_DEF);
    blit();
    while (true) {
        updateKeys();
        if (keyPressed(VK_SPACE) || keyPressed(VK_RETURN) || keyPressed(VK_ESCAPE)) break;
        SDL_Delay(30);
    }
}
void showFloorTransition(int floor) {
    clearScreen();
    char buf[64];
    sprintf(buf, "--- FLOOR %d COMPLETE ---", floor);
    putStr(SCR_W/2 - 12, 15, buf, COL_HP);
    sprintf(buf, "Recovering 5 HP... Gold: %d", player.gold);
    putStr(SCR_W/2 - 20, 17, buf, COL_DEF);
    putStr(SCR_W/2 - 20, 19, "Press SPACE...", COL_DEF);
    blit();
    while (true) {
        updateKeys();
        if (keyPressed(VK_SPACE) || keyPressed(VK_RETURN)) break;
        SDL_Delay(30);
    }
}

// ======================= MAIN =======================
int main() {
    if (!setupConsole()) {
        SDL_Log("Game startup failed; SDL could not initialize.");
        return 1;
    }

    initSprites();
    int diff = showDifficultyMenu();
    if (diff < 0) {
        shutdownConsole();
        return 0;
    }
    currentDifficulty = diff;

    int choice = showCharacterMenu();
    if (choice < 0) {
        shutdownConsole();
        return 0;
    }

    initPlayer(choice);
    bool playerWon = true;
    bool gameAborted = false;

    for (int floor = 1; floor <= 5 && !gameAborted; floor++) {
        currentFloor = floor;
        auto rooms = generateFloor(floor);
        for (auto rt : rooms) {
            if (!playRoom(rt, floor)) {
                showEndScreen(false);
                playerWon = false;
                gameAborted = true;
                break;
            }
        }
        if (!gameAborted && floor < 5) {
            player.hp = min(player.maxHp, player.hp + 5);
            showFloorTransition(floor);
            showCardChoice();
        }
    }

    if (!gameAborted) showEndScreen(true);
    shutdownConsole();
    return playerWon ? 0 : 0;
}
