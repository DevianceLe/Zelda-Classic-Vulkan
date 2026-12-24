// A Dear ImGui drawing as a picture file (zq_imgui_picture.cpp): what a window draws, without a window and
// at any size, for "Save as PNG".

#ifndef ZQ_IMGUI_PICTURE_H
#define ZQ_IMGUI_PICTURE_H

#include <string>
#include <vector>

struct ImDrawList;

// The list's shapes and texts, drawn into a picture w x h pixels in size over 'background' (all colours as ImGui's:
// red in the low byte). On the UI thread, in a frame.
void zq_draw_list_picture(const ImDrawList &list, int w, int h, unsigned background, std::vector<unsigned> &out);

// Writes it (alpha is left out). False: why says what went wrong.
bool zq_save_png(const std::string &path, int w, int h, const std::vector<unsigned> &px, std::string &why);

#endif
