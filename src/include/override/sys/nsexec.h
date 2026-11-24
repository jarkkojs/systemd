/* SPDX-License-Identifier: LGPL-2.1-or-later */
#pragma once

#include <linux/nsexec.h>     /* IWYU pragma: export */

int nsexec_open_shim(unsigned flags);
#define nsexec_open nsexec_open_shim
