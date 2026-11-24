/* SPDX-License-Identifier: LGPL-2.1-or-later */

#include <sys/nsexec.h>

#include "libc-shim.h"

#ifdef __NR_nsexec_open
DEFINE_SYSCALL_SHIM(nsexec_open, int,
                    unsigned, flags)
#else
DEFINE_LIBC_ERRNO_SHIM(nsexec_open, int,
                       unsigned, flags)
#endif
