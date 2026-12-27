/* OUSWISFLIX: the welcome steps for a new user, and the card for a Home with no addons (see oxwelcome.c) */
#ifndef SB_OXWELCOME_H
#define SB_OXWELCOME_H
void oxwelcome_tick(void);    /* every frame: the welcome once (a new user), the no-addons card once a launch */
void oxwelcome_open(void);    /* the welcome again, now (Settings › About › Getting started guide) */
int  oxwelcome_is_open(void);
#endif
