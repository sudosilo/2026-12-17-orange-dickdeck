// GREEN PHONE EDIT
// Browser and test stand-in for the deck. Runs the real launcher.h with pretend hardware.
#include <stdlib.h>
#include "../firmware/dickdeck/launcher.h"
#define EX extern "C" __attribute__((visibility("default"), used))
static px screen[DW * DH];
static const char *const LIST[] = { "Ascend", "Final Victor", "Fairing", "Ore Hauler", "BIRDIXEL", "Pancakes", "Madness", "Fart Man", "Pet Deck",
  "Finger Lifting Champion", "FogWarren", "Rogue Rail", "Brick Breaker", "Trebuchet", "Lob Hill", "1943", "Blue Belt Micro", "Road Sense", "Air Hunt" };
static int bulk = 0, scanAt = 0, stashAt = 0, played = -1; static bool wantCard = true; static uint32_t loadT = 0;
EX int *hostFlags() { return &played; }
int hostLoadBegin(int g) { loadT = nowMs; return (nameHash(games[g].name) & 1) ? 2 : 1; }
int hostLoadStep() { int t = nowMs - loadT; return t > 6000 ? 1000 : t / 6; }
const char *hostError() { return "The file on the card is broken."; }
void hostBoot(int g) { played = g; note("It starts here", "On the real deck the game takes over now.", S_HOME); }
void hostScanBegin() { scanAt = 0; nGames = 0; cardIn = wantCard; }
static void add(const char *n) { Game &g = games[nGames++]; memset(&g, 0, sizeof g); strncpy(g.name, n, 31); g.slot = -1; }
bool hostScanStep() {
  if (!wantCard) { if (!scanAt++) { add("Pet Deck"); add("Brick Breaker"); add("1943"); sortGames(); } return true; }
  int total = COUNT(LIST) + bulk;
  static const char *const A[] = { "Tiny", "Mighty", "Lost", "Soggy", "Royal", "Dusty", "Angry", "Secret", "Wobbly", "Cosmic", "Lazy", "Crusty", "Neon", "Haunted", "Jolly", "Velvet", "Quick", "Unlikely", "Zesty", "Electric" };
  static const char *const B[] = { "Crow", "Agave", "Pajama", "Cabin", "Peanut", "Couch", "Deck", "Nap", "Ribeye", "Cactus", "Burro", "Sunset", "Drone", "Boat", "Pillow", "Truck", "Yeti", "Ice", "Vulture", "Goat" };
  static const char *const C[] = { "Rush", "Quest", "Derby", "Panic", "Patrol", "Bounce", "Dodge", "Tycoon" };
  for (int k = 0; k < 60 && scanAt < total; k++, scanAt++) {
    if (scanAt < COUNT(LIST)) add(LIST[scanAt]);
    else { int i = scanAt - COUNT(LIST); char n[32]; n[0] = 0; cat(n, 32, A[i % 20]); cat(n, 32, " "); cat(n, 32, B[(i / 20) % 20]); cat(n, 32, " "); cat(n, 32, C[(i / 400) % 8]); add(n); }
  }
  if (scanAt >= total) { sortGames(); return true; }
  return false;
}
int hostStashBegin() { stashAt = 0; return 3; }
int hostStashStep() { stashAt += 4; return stashAt > 1000 ? 1000 : stashAt; }
void hostSave() {}
void hostLight(int) {}
EX px *start(int seed, int extra) { bulk = extra; games = (Game *)malloc(sizeof(Game) * 3300); launcherInit(screen, seed, false); autoStuff = false; return screen; }
EX void frame(int ms, int down, int x, int y) { launcherFrame(ms, down, x, y); }
EX void card(int in) { if ((in != 0) == wantCard) return; wantCard = in; if (!in) launcherCardGone(); else go(S_CUSTOMS); }
EX void jump(int s) { wiping = false; setScene(s); }
EX int where() { return scene; }
EX void name(char *s) { int i = 0; for (; s[i] && i < 12; i++) owner[i] = nameCh(s[i]); owner[i] = 0; if (!i) strcpy(owner, "DICK"); }
