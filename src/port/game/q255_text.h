// The codes in the text of 2.55's and 3.0's strings for ZQuest's string editor (q255_basic.cpp): the text as those versions
// show it, "\TextColor\2\5\ " and a line break for the Newline code, found with the reader's own rules.

#ifndef Q255_TEXT_H
#define Q255_TEXT_H

#include <stddef.h>
#include <string>
#include <vector>

struct Q255TextCode
{
    size_t start, length;               // in the text
    int code;                           // 0: no such code
    std::vector<std::string> args;      // as written
    bool valid;                         // no: it stays in the message as it is written
    std::string why;                    // and that is why
};

void q255_text_codes(const std::string &text, std::vector<Q255TextCode> &out);
// The same text with every code's name in place of its number.
std::string q255_text_named(const std::string &text);
// To and from the form of string versions before 11 (2.53's bytes). False: more than max bytes, or bytes that are no code.
bool q255_text_to_binary(const std::string &text, size_t max, std::string &out);
bool q255_binary_to_text(const std::string &bytes, std::string &out);

#endif
