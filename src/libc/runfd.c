/* SPDX-License-Identifier: LGPL-2.1-or-later */

#include <sys/runfd.h>

#include "libc-shim.h"

#ifdef __NR_runfd
DEFINE_SYSCALL_SHIM(runfd, int,
                    unsigned, flags)
#else
DEFINE_LIBC_ERRNO_SHIM(runfd, int,
                       unsigned, flags)
#endif
