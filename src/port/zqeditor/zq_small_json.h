// A small reader for JSON text (what 3.0's ZQuest puts on the clipboard): numbers, booleans, strings, lists and objects.
//
// Written for the port.

#ifndef ZQ_SMALL_JSON_H
#define ZQ_SMALL_JSON_H

#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

struct ZqJson
{
    enum Kind { NOTHING, NUMBER, TEXT, LIST, OBJECT };

    Kind kind;
    double number;                      // also true (1) and false (0)
    std::string text;
    std::vector<std::string> keys;      // an object's, one for each of its parts
    std::vector<ZqJson> parts;

    ZqJson() : kind(NOTHING), number(0) {}

    const ZqJson *get(const char *key) const
    {
        for(size_t i = 0; i < keys.size() && i < parts.size(); ++i)
            if(keys[i] == key)
                return &parts[i];

        return NULL;
    }
};

class ZqJsonReader
{
public:
    explicit ZqJsonReader(const char *s) : p(s) {}

    // The whole text as one value. False: it isn't JSON.
    bool read(ZqJson &out)
    {
        return value(out, 0) && (space(), *p == 0);
    }

private:
    const char *p;

    void space()
    {
        while(*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
            ++p;
    }

    bool word(const char *w)
    {
        const size_t n = strlen(w);

        if(strncmp(p, w, n) != 0)
            return false;

        p += n;
        return true;
    }

    bool string(std::string &s)
    {
        if(*p != '"')
            return false;

        for(++p; *p && *p != '"'; ++p)
        {
            if(*p != '\\')
                s += *p;
            else if(!*++p)
                return false;
            else if(*p == 'u')
            {
                char hex[5] = { 0, 0, 0, 0, 0 };

                for(int q = 0; q < 4; ++q)
                    if(!(hex[q] = *++p))
                        return false;

                const int c = (int)strtol(hex, NULL, 16);
                s += c < 128 ? (char)c : '?';
            }
            else
                s += *p == 'n' ? '\n' : *p == 't' ? '\t' : *p == 'r' ? '\r' : *p == 'b' ? '\b' : *p == 'f' ? '\f' : *p;
        }

        return *p++ == '"';
    }

    bool value(ZqJson &v, int depth)
    {
        space();

        if(depth > 16)
            return false;

        if(*p == '"')
        {
            v.kind = ZqJson::TEXT;
            return string(v.text);
        }

        if(*p == '[' || *p == '{')
        {
            const char end = *p == '[' ? ']' : '}';
            v.kind = end == ']' ? ZqJson::LIST : ZqJson::OBJECT;
            ++p;
            space();

            if(*p == end)
                return ++p, true;

            for(;; ++p)
            {
                if(end == '}')
                {
                    std::string key;
                    space();

                    if(!string(key) || (space(), *p++ != ':'))
                        return false;

                    v.keys.push_back(key);
                }

                v.parts.push_back(ZqJson());

                if(!value(v.parts.back(), depth + 1))
                    return false;

                space();

                if(*p == end)
                    return ++p, true;

                if(*p != ',')
                    return false;
            }
        }

        if(word("null"))
            return true;

        v.kind = ZqJson::NUMBER;

        if(word("true"))
            return v.number = 1, true;

        if(word("false"))
            return true;

        if(*p != '-' && (*p < '0' || *p > '9'))
            return false;

        char *end = NULL;
        v.number = strtod(p, &end);

        if(end == p)
            return false;

        p = end;
        return true;
    }
};

#endif
