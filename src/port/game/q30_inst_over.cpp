// q30_inst_over.h: the values set for scripts' exported variables, by number and by place.
#include "precompiled.h"
#include "zdefs.h"
#include "q30_inst_over.h"

#include <vector>

static std::vector<std::map<int, long> > g_values;
static std::map<std::pair<int, int>, long> g_places;

void q30_inst_clear()
{
    g_values.clear();
    g_places.clear();
}

long q30_inst_add(const std::map<int, long> &values)
{
    if(values.empty())
        return 0;

    g_values.push_back(values);
    return (long)g_values.size();
}

const std::map<int, long> *q30_inst_values(long id)
{
    return id > 0 && (size_t)id <= g_values.size() ? &g_values[id - 1] : NULL;
}

void q30_inst_set(int kind, int index, long id)
{
    if(id)
        g_places[std::make_pair(kind, index)] = id;
    else
        g_places.erase(std::make_pair(kind, index));
}

long q30_inst_get(int kind, int index)
{
    std::map<std::pair<int, int>, long>::const_iterator it = g_places.find(std::make_pair(kind, index));
    return it == g_places.end() ? 0 : it->second;
}
