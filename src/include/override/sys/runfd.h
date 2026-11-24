/* SPDX-License-Identifier: LGPL-2.1-or-later */
#pragma once

#include <linux/runfd.h>     /* IWYU pragma: export */

int runfd_shim(unsigned flags);
/* Leave the struct clone_args.runfd member name alone. */
#define runfd(flags) runfd_shim(flags)
