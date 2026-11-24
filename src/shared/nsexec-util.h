/* SPDX-License-Identifier: LGPL-2.1-or-later */
#pragma once

#include <signal.h>

#include "forward.h"
#include "namespace-util.h"

int nsexec_open_checked(unsigned flags);
int nsexec_get_nsfd(int nsexec_fd, unsigned long clone_flag);
int nsexec_share_nsfd(int nsexec_fd, int ns_fd);
int nsexec_share_host_ns(int nsexec_fd, NamespaceType type);

int nsexec_move_mount(
                int mnt_fd,
                int mntns_fd,
                const char *where,
                bool follow_symlinks);

int nsexec_clone_mount(
                int from_dfd,
                const char *from_path,
                int mntns_fd,
                const char *where,
                bool follow_symlinks);

int nsexec_mount_in_mntns(
                int error_log_level,
                int nsexec_fd,
                int mntns_fd,
                const char *what,
                const char *where,
                const char *type,
                unsigned long flags,
                const char *options,
                bool follow_symlinks);

int nsexec_clone_into(
                int nsexec_fd,
                uint64_t extra_flags,
                int cgroup_fd,
                PidRef *ret_pidref);

int nsexec_wait(int nsexec_fd, siginfo_t *ret_si, int options);
int nsexec_send_signal(int nsexec_fd, int sig);
