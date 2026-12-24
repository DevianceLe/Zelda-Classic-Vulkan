// port/debugger30: upstream's checks are off here, as in its release builds.
#ifndef BASE_CHECK_H_
#define BASE_CHECK_H_
#ifndef DCHECK
#define DCHECK(expr) ((void) 0);
#endif
#endif
