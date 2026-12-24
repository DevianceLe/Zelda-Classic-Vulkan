// Upstream's debug data and expression evaluator (port/zscript30/components/zasm), in a namespace
// of their own so that nothing in them meets the game's names.

#ifndef ZC_DBG30_DATA_H
#define ZC_DBG30_DATA_H

#include <stdint.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <fmt/format.h>
#include <fmt/ranges.h>
#include <nonstd/expected.h>

namespace dbg30
{
#include "components/zasm/debug_data.h"
#include "components/zasm/eval.h"

const int THIS_REGISTER = 0x1483;       // upstream's CLASS_THISKEY (its header is all macros)

// The register that names the object another register's value is of (npc->HP is of the npc in
// REFNPC); 0: it is of none.
int ref_register_of(int reg);
}

#endif
