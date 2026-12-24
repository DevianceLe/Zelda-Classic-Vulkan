// The string editor of 2.55 and 3.0 quests (zq_string_editor.cpp).

#ifndef ZQ_STRING_EDITOR_H
#define ZQ_STRING_EDITOR_H

// Edits string 'index' (msg_count: a new one, which looks like string 'style_of' when that isn't 0). can_link: offers to
// make it the next string of the one before; link: that was chosen. True when OK was pressed: MsgStrings and the store
// of 2.55/3.0 settings have it then (a new one isn't counted yet).
bool zq_edit_string(int index, int style_of, bool can_link, bool &link);

#endif
