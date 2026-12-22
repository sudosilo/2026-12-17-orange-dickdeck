// The memory card. File calls in the menu go to the page's pretend card.
#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <dirent.h>
#include <sys/stat.h>
#include <stdio.h>
#include <unistd.h>
enum { SD_BEGIN, SD_EXISTS, SD_OPEN, SD_READ, SD_WRITE, SD_CLOSE, SD_STAT, SD_LIST, SD_REMOVE, SD_RENAME, SD_MKDIR, SD_REWIND };
struct SDFS {
  bool begin(int, SPIClass &, uint32_t, const char *, int, bool) { return hal_sd(SD_BEGIN, "", "", nullptr, 0) > 0; }
  void end() {}
  bool exists(const char *p) { return hal_sd(SD_EXISTS, p, "", nullptr, 0) > 0; }
};
extern SDFS SD;
struct dd_FILE { int fd; };
struct dd_DIR { std::string path; int at; };
struct dd_dirent { int d_type; char d_name[256]; };
struct dd_stat { uint32_t st_size; };
inline dd_FILE *dd_fopen(const char *p, const char *m) { int f = hal_sd(SD_OPEN, p, m, nullptr, 0); return f < 0 ? nullptr : new dd_FILE{ f }; }
inline int dd_fclose(dd_FILE *f) { int r = hal_sd(SD_CLOSE, "", "", nullptr, f->fd); delete f; return r; }
inline size_t dd_fread(void *d, size_t s, size_t n, dd_FILE *f) { char b[12]; snprintf(b, sizeof b, "%d", f->fd); return hal_sd(SD_READ, b, "", d, s * n) / s; }
inline size_t dd_fwrite(const void *d, size_t s, size_t n, dd_FILE *f) { char b[12]; snprintf(b, sizeof b, "%d", f->fd); return hal_sd(SD_WRITE, b, "", (void *)d, s * n) / s; }
inline void dd_rewind(dd_FILE *f) { hal_sd(SD_REWIND, "", "", nullptr, f->fd); }
inline int dd_stat(const char *p, struct dd_stat *s) { int n = hal_sd(SD_STAT, p, "", nullptr, 0); if (n < 0) return -1; s->st_size = n; return 0; }
inline dd_DIR *dd_opendir(const char *p) { return hal_sd(SD_LIST, p, "", nullptr, -1) < 0 ? nullptr : new dd_DIR{ p, 0 }; }
inline void dd_closedir(dd_DIR *d) { delete d; }
inline dd_dirent *dd_readdir(dd_DIR *d) { static dd_dirent e; int t = hal_sd(SD_LIST, d->path.c_str(), "", e.d_name, d->at++); if (t <= 0) return nullptr; e.d_type = t == 2 ? DT_DIR : DT_REG; return &e; }
inline int dd_remove(const char *p) { return hal_sd(SD_REMOVE, p, "", nullptr, 0); }
inline int dd_rename(const char *a, const char *b) { return hal_sd(SD_RENAME, a, b, nullptr, 0); }
inline int dd_mkdir(const char *p, int) { return hal_sd(SD_MKDIR, p, "", nullptr, 0); }
#include <Preferences.h>
#define FILE dd_FILE
#define DIR dd_DIR
#define dirent dd_dirent
#define stat dd_stat
#define fopen dd_fopen
#define fclose dd_fclose
#define fread dd_fread
#define fwrite dd_fwrite
#define rewind dd_rewind
#define opendir dd_opendir
#define closedir dd_closedir
#define readdir dd_readdir
#define remove dd_remove
#define rename dd_rename
#define mkdir dd_mkdir
