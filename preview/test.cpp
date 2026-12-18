#include <stdio.h>
#include "preview.cpp"
static int T = 1000; static void shot(const char *n) { char f[80]; snprintf(f, 80, "/tmp/%s.ppm", n); FILE *o = fopen(f, "wb"); fprintf(o, "P6 172 320 255\n"); for (px p : screen) { fputc((p >> 11) * 255 / 31, o); fputc(((p >> 5) & 63) * 255 / 63, o); fputc((p & 31) * 255 / 31, o); } fclose(o); }
static void run(int ms) { for (int e = T + ms; T < e; T += 33) frame(T, 0, 0, 0); }
static void tap(int x, int y) { frame(T += 33, 1, x, y); frame(T += 33, 1, x, y); frame(T += 33, 0, 0, 0); }
static void swipe(int dx) { for (int i = 0; i <= 5; i++) frame(T += 33, 1, 86 + dx * i / 5, 120); frame(T += 33, 0, 0, 0); }
int main() {
  start(7, 2400);
  char n[40]; for (int i = 0; i < 26; i++) { run(400); sprintf(n, "a%02d", i); shot(n); }
  run(1500); shot("a30"); run(700); shot("a31"); run(300); shot("a32"); while (where() != S_HOME) run(100); run(900); shot("b0_home"); swipe(-60); run(60); shot("b1_swipe"); run(900); shot("b2_home");
  for (int i = 0; i < 6; i++) frame(T += 120, 1, 86, 120); frame(T += 33, 0, 0, 0); run(200); shot("b3_fav");
  tap(119, 292); run(700); shot("b4_spin"); run(1800); shot("b5_chosen");
  tap(23, 292); run(250); shot("c0_wipe"); run(500); shot("c1_az"); tap(86, 70); run(300); shot("c2_az2"); tap(40, 80); run(700); shot("c3"); 
  while (where() == S_AZ) { tap(40, 80); run(700); } shot("c4_list"); tap(86, 70); run(800); shot("d0_load"); run(900); shot("d1_load"); run(2500); shot("d2_load"); while (where() == S_LOAD) run(200); run(500); shot("d3_boot"); tap(86, 200); run(800);
  tap(55, 292); run(800); shot("e0_fav"); tap(20, 20); run(800); tap(151, 292); run(800); shot("f0_sys"); jump(S_NATION); run(3000); shot("f1_nation"); jump(S_STASH); run(2500); shot("f2_stash"); jump(S_SKWIG); run(6000); shot("g0_skwig"); card(0); run(800); shot("h0_gone"); tap(86, 200); run(3500); shot("h1_customs"); run(1500); shot("h2_home"); return 0; }
