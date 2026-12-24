// Upstream's own sources, as they are (see dbg30_data.h).

#include "dbg30_data.h"

namespace dbg30
{
#include "components/zasm/debug_data.cpp"
#include "components/zasm/eval.cpp"
#include "components/zasm/table.cpp"

int ref_register_of(int reg)
{
	const std::optional<int> r = get_register_ref_dependency(reg);
	return r ? *r : 0;
}
}
