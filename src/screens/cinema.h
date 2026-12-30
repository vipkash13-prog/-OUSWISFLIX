/* OUSWISFLIX: Private Cinema (screens/cinema.c) */
#ifndef SB_CINEMA_H
#define SB_CINEMA_H
#include <stddef.h>
#include "core/app.h"
typedef struct { char type[16]; int mood; } CinemaParams;   /* type: the page it was opened from ("movie" / "series"); mood: straight into Watch mood */
extern Screen cinemaScreen;
void cinema_open(const char *type);         /* from the Genres menu's card */
void cinema_dev_open(const char *spec);     /* development and the emulator's test: SB_OPEN="cinema" or "cinema:mood" */
void cinema_art(char *out, size_t cap);     /* the backdrop of For you's first pick ("" none): the lobby's and the card's art */
#endif
