/* OUSWISFLIX: Android TV's second player behind core/video2.h (VideoPlane2.java: the second channel of Live TV's two
   channels at once), and the main picture's sound switch (VideoPlane.audioOff). */
#include <jni.h>
#include <stdio.h>
#include <string.h>
#include "core/video2.h"
#include "platform/androidtv/atv.h"

#define VP 1  /* VideoPlane */
#define V2 2  /* VideoPlane2 */
static struct { long long st, first, w, h, gen; } S;
static char err[160];

void video2_load(const char *url) {
  JNIEnv *e = atv_env(); jmethodID m = atv_method(e, V2, "load", "(Ljava/lang/String;)V"); if (!m) return;
  jstring s = (*e)->NewStringUTF(e, url ? url : ""); (*e)->CallStaticVoidMethod(e, atv_class(e, V2), m, s); atv_check(e); (*e)->DeleteLocalRef(e, s);
  memset(&S, 0, sizeof S); S.st = VID_LOADING; err[0] = 0; }
void video2_stop(void) { JNIEnv *e = atv_env(); jmethodID m = atv_method(e, V2, "stop", "()V"); if (m) { (*e)->CallStaticVoidMethod(e, atv_class(e, V2), m); atv_check(e); } memset(&S, 0, sizeof S); }
void video2_sound(int on) { JNIEnv *e = atv_env(); jmethodID m = atv_method(e, V2, "sound", "(I)V"); if (m) { (*e)->CallStaticVoidMethod(e, atv_class(e, V2), m, (jint)(on != 0)); atv_check(e); } }
void video2_place(float x, float y, float w, float h) {
  static float last[4] = { -1, -1, -1, -1 }; if (last[0] == x && last[1] == y && last[2] == w && last[3] == h) return; last[0] = x; last[1] = y; last[2] = w; last[3] = h;
  JNIEnv *e = atv_env(); jmethodID m = atv_method(e, V2, "place", "(FFFF)V"); if (!m) return;
  (*e)->CallStaticVoidMethod(e, atv_class(e, V2), m, x / 1920.0f, y / 1080.0f, w / 1920.0f, h / 1080.0f); atv_check(e); }
void video2_pump(void) {
  JNIEnv *e = atv_env(); static jmethodID m; if (!m) m = atv_method(e, V2, "poll", "()[J"); if (!m) return;
  jlongArray r = (jlongArray)(*e)->CallStaticObjectMethod(e, atv_class(e, V2), m); if (!atv_check(e) || !r) return;
  jlong a[5] = { 0 }; jsize n = (*e)->GetArrayLength(e, r); if (n > 5) n = 5; (*e)->GetLongArrayRegion(e, r, 0, n, a); (*e)->DeleteLocalRef(e, r);
  int was = (int)S.st; S.st = a[0]; S.first = a[1]; S.w = a[2]; S.h = a[3]; S.gen = a[4];
  if (S.st == VID_ERROR && was != VID_ERROR) { jmethodID t = atv_method(e, V2, "text", "()Ljava/lang/String;"); if (t) { atv_jstr(e, (jstring)(*e)->CallStaticObjectMethod(e, atv_class(e, V2), t), err, sizeof err); atv_check(e); } } }
VidState video2_state(void) { return (VidState)S.st; }
int video2_first(void) { return S.first != 0; }
int video2_height(void) { return (int)S.h; }
const char *video2_error(void) { return err; }
void video_main_audio(int on) { JNIEnv *e = atv_env(); jmethodID m = atv_method(e, VP, "audioOff", "(I)V"); if (m) { (*e)->CallStaticVoidMethod(e, atv_class(e, VP), m, (jint)(on ? 0 : 1)); atv_check(e); } }
int video2_available(void) { return 1; }
