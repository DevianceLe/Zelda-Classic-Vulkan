// The names ZQuest 2.55 and 3.0 give colors in the tile editor and beside the combo preview. A color that has
// no name of its own gets the nearest one's, with a question mark more the farther off that is.
//
// Written for the port (behavior from upstream ZQuest Classic 2.55/3.0, GPL; no jwin or Allegro code).

#ifndef ZQ_COLOR_NAMES_H
#define ZQ_COLOR_NAMES_H

#include <string>

// Color `index` of the palette that is shown; "(Trans)" is added to a see-through one.
std::string zq_color_name(int index, bool eight_bit);
// The colors of a tile's 256 pixels, a line each with their number, the most used first. offset: its CSet's.
std::string zq_pixels_color_names(const unsigned char *pixels, int offset, bool eight_bit);
// The same for a combo, all its frames together.
std::string zq_combo_color_names(int combo, int cset);

#endif
