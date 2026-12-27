/* OUSWISFLIX: which catalogs get a place on Home when the addons have more than it holds (core/homeroom.c) */
#ifndef OX_HOMEROOM_H
#define OX_HOMEROOM_H
/* n catalogs in the addons' order: addon[i] the addon's number (in order, one addon's together), hidden[i] the person hid
   it in Arrange rows. room: the places. pick[i] set 1 for those that get one. Returns how many got none.
   - the shown ones first, the hidden ones only in the places left (a hidden row never keeps a shown one out)
   - more shown than places: each addon its share, the cut from the addons with the most (their last catalogs), so a
     new addon or one late in the list still has its catalogs on Home */
int home_room(const int *addon, const int *hidden, int n, int room, char *pick);
#endif
