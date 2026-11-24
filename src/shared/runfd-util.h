/* SPDX-License-Identifier: LGPL-2.1-or-later */
#pragma once

#include <signal.h>

#include "forward.h"
#include "namespace-util.h"

int runfd_open_checked(unsigned flags);
int runfd_get_nsfd(int runfd_fd, unsigned long clone_flag);
int runfd_share_nsfd(int runfd_fd, int ns_fd);
int runfd_share_host_ns(int runfd_fd, NamespaceType type);

int runfd_move_mount(
                int mnt_fd,
                int mntns_fd,
                const char *where,
                bool follow_symlinks);

int runfd_clone_mount(
                int from_dfd,
                const char *from_path,
                int mntns_fd,
                const char *where,
                bool follow_symlinks);

int runfd_mount_in_mntns(
                int error_log_level,
                int runfd_fd,
                int mntns_fd,
                const char *what,
                const char *where,
                const char *type,
                unsigned long flags,
                const char *options,
                bool follow_symlinks);

int runfd_clone_into(
                int runfd_fd,
                uint64_t extra_flags,
                int cgroup_fd,
                PidRef *ret_pidref);

int runfd_wait(int runfd_fd, siginfo_t *ret_si, int options);
int runfd_send_signal(int runfd_fd, int sig);
