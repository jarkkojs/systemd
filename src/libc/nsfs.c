/* SPDX-License-Identifier: LGPL-2.1-or-later */

#include <linux/nsfs.h>

#include "libc-shim.h"

#ifdef __NR_userns_set_idmap
DEFINE_SYSCALL_SHIM(userns_set_idmap, int,
                    int, fd,
                    const struct userns_idmap *, map,
                    size_t, size,
                    unsigned, flags)
#else
DEFINE_LIBC_ERRNO_SHIM(userns_set_idmap, int,
                       int, fd,
                       const struct userns_idmap *, map,
                       size_t, size,
                       unsigned, flags)
#endif
