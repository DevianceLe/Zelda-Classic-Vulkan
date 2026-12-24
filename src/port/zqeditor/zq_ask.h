// A small Dear ImGui window that asks: a text, check boxes and numbers, and buttons (zq_ask.cpp). For
// the windows of 2.55 and 3.0 that are no more than that (Tools > Fix Tools, File > Import and Export).

#ifndef ZQ_ASK_H
#define ZQ_ASK_H

#include <string>
#include <vector>

struct ZqAskCheck
{
    const char *label;
    bool on;
};

struct ZqAskNum
{
    const char *label;
    int value, lo, hi;
    bool hex;
};

struct ZqAsk
{
    std::string title, text, help;
    std::vector<std::string> buttons;       // the last one: nothing is done (Esc, the window's X)
    std::vector<ZqAskCheck> checks;
    std::vector<ZqAskNum> nums;
    bool open, focus;                       // (the window's own)
    int answer;                             // -1: not yet

    ZqAsk() : open(false), focus(false), answer(-1) {}
};

// The button pressed (the last: nothing is to be done); the checks and numbers as set then.
int zq_ask(ZqAsk &a);
// A text and OK.
void zq_tell(const std::string &title, const std::string &text);

#endif
