/* OUSWISFLIX: the Arabic auto-dub's voice on Android TV: Dub.java (the TV's own TextToSpeech) */
#include "platform/androidtv/atv.h"
#include "core/dubtts.h"
#include <stdio.h>
#include <string.h>
#define DUB 3 /* atv_class: Dub */
static void callv(const char *name) { JNIEnv *e = atv_env(); jmethodID m = atv_method(e, DUB, name, "(I)V"); if (m) { (*e)->CallStaticVoidMethod(e, atv_class(e, DUB), m, (jint)0); atv_check(e); } }
static int calli(const char *name) { JNIEnv *e = atv_env(); jmethodID m = atv_method(e, DUB, name, "()I"); if (!m) return 0; jint r = (*e)->CallStaticIntMethod(e, atv_class(e, DUB), m); return atv_check(e) ? (int)r : 0; }
void plat_dub_start(void) { callv("start"); }
int plat_dub_state(void) { JNIEnv *e = atv_env(); if (!atv_class(e, DUB)) return DUBTTS_NO_ENGINE; return calli("state"); }
int plat_dub_voices(char *out, int cap) { JNIEnv *e = atv_env(); out[0] = 0; jmethodID m = atv_method(e, DUB, "voices", "()Ljava/lang/String;"); if (!m) return 0;
  jstring s = (jstring)(*e)->CallStaticObjectMethod(e, atv_class(e, DUB), m); if (!atv_check(e)) return 0; atv_jstr(e, s, out, (size_t)cap); return (int)strlen(out); }
void plat_dub_voice(const char *name) { JNIEnv *e = atv_env(); jmethodID m = atv_method(e, DUB, "voice", "(Ljava/lang/String;)V"); if (!m) return;
  jstring s = (*e)->NewStringUTF(e, name); (*e)->CallStaticVoidMethod(e, atv_class(e, DUB), m, s); atv_check(e); (*e)->DeleteLocalRef(e, s); }
void plat_dub_speak(const char *text, float rate) { JNIEnv *e = atv_env(); jmethodID m = atv_method(e, DUB, "speak", "(Ljava/lang/String;F)V"); if (!m) return;
  jstring s = (*e)->NewStringUTF(e, text); (*e)->CallStaticVoidMethod(e, atv_class(e, DUB), m, s, (jfloat)rate); atv_check(e); (*e)->DeleteLocalRef(e, s); }
void plat_dub_stop(void) { callv("stop"); }
int plat_dub_speaking(void) { return calli("speaking"); }
void plat_dub_settings(void) { callv("openSettings"); }
