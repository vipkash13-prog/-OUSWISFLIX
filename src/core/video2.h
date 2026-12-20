/* OUSWISFLIX: a second, light player for Live TV's two channels at once (screens/dualview.c). Android TV has it
   (VideoPlane2.java, platform/androidtv/video2_atv.c); elsewhere the weak stand-ins in dualview.c say there is none. */
#ifndef SB_VIDEO2_H
#define SB_VIDEO2_H
#include "core/video.h"
int  video2_available(void);           /* 1 where this TV has a second player */
void video2_load(const char *url);     /* a live stream: loads and plays, its sound off until video2_sound(1) */
void video2_stop(void);                /* released whole (its decoder and its connection go at once) */
void video2_sound(int on);             /* the one heard or not */
void video2_place(float x, float y, float w, float h); /* layout units; w or h 0: hidden */
void video2_pump(void);                /* reads its state: once a frame while it is on */
VidState video2_state(void);
int  video2_first(void);               /* its first picture is shown */
int  video2_height(void);
const char *video2_error(void);
void video_main_audio(int on);         /* the main picture's sound on or off (off: its sound track not even taken) */
#endif
