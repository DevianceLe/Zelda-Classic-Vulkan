// title_halloween.h - the Halloween backdrop of the ZQuest Classic title screen (see title_halloween.cpp).

#ifndef ZC_TITLE_HALLOWEEN_H
#define ZC_TITLE_HALLOWEEN_H

struct BITMAP;
struct RGB;

enum { TITLE_SCENE_COLOURS = 10 };      // palette entries it takes, from 'first' on

class TitleScene;

// NULL for the plain blue: the look is [zeldadx] title_screen (seasonal: Halloween on October 31st).
TitleScene *title_scene_create(int w, int h, int first);
void title_scene_free(TitleScene *scene);
// A frame on: its colours go into 'pal'. While the logo is still coming in there is no lightning.
void title_scene_update(TitleScene *scene, RGB *pal, bool intro);
void title_scene_draw(const TitleScene *scene, BITMAP *dest);

#endif
