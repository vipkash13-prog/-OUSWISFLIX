/* OUSWISFLIX: the app all in Arabic, where the words come from outside it (an addon's catalog names and types, a
   server's error): in Arabic only; in every other language the words go through as they came */
#ifndef SB_ARWORDS_H
#define SB_ARWORDS_H
#include <stddef.h>
/* an addon's catalog name or type ("Popular Movies", "Top Series", "Catalogs") in Arabic, word by word: the words it
   knows translated (the names it doesn't know, "Cinemeta", kept as they are, after them); NULL when it knows none */
const char *ar_cat_words(const char *in, char *out, size_t cap);
/* a quality badge in Arabic: "SD" "عادية", "HD" "عالية"; 4K, 1080p, 720p as they are */
const char *ar_res(const char *r);
/* an error in English from an addon, a server or the player, in Arabic: a clear Arabic line by what it says (a
   timeout, a wrong key, not found, a busy or broken server, no connection, a file this TV can't play); a message that
   is not an error, or not English alone, as it is */
const char *ar_err(const char *msg);
/* an episode's short mark: "S2 E4" ("S2 · E4", "S2:E4" by its sep), "E7" with no season (se < 0); in Arabic "م2 ح4", "ح7" */
void ar_se(char *out, size_t cap, int se, int ep, const char *sep);
#endif
