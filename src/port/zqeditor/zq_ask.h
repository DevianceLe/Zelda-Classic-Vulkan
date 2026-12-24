// A small Dear ImGui window that asks: a text, check boxes and numbers, and buttons (zq_ask.cpp). For
// the windows of 2.55 and 3.0 that are no more than that (Tools > Fix Tools, File > Import and Export).

#ifndef ZQ_ASK_H
#define ZQ_ASK_H

#include <stddef.h>
#include <string>
#include <vector>

struct ZqAskCheck
{
    const char *label;
    bool on;
    const char *tip = NULL;                 // shown under the mouse
};

struct ZqAskNum
{
    const char *label;
    int value, lo, hi;
    bool hex;
};

struct ZqAskReal
{
    const char *label;
    double value, lo, hi;
};

struct ZqAskKey                             // a line of a table: a key and what it does
{
    const char *key, *what;
};

struct ZqAsk
{
    std::string title, text, help;
    std::vector<std::string> buttons;       // the last one: nothing is done (Esc, the window's X)
    std::vector<ZqAskCheck> checks;         // (more than ten stand in two columns)
    std::vector<ZqAskNum> nums;
    std::vector<ZqAskReal> reals;
    std::vector<ZqAskKey> keys;             // (more than twenty stand in two columns)
    std::string copy_name, copy_text;       // a button that puts this text in the clipboard ("": none)
    bool copied;
    bool open, focus;                       // (the window's own)
    int answer;                             // -1: not yet

    ZqAsk() : copied(false), open(false), focus(false), answer(-1) {}
};

// The button pressed (the last: nothing is to be done); the checks and numbers as set then.
int zq_ask(ZqAsk &a);
// A text and OK.
void zq_tell(const std::string &title, const std::string &text);
// A text, a table of keys and OK.
void zq_tell_keys(const std::string &title, const std::string &text, const ZqAskKey *keys, int count);

#endif
