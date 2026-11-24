/* SPDX-License-Identifier: LGPL-2.1-or-later */

#include <linux/mount.h>
#include <linux/sched.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/nsexec.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

#include "build.h"
#include "errno-util.h"
#include "fd-util.h"
#include "log.h"
#include "mount-util.h"
#include "nsexec-util.h"
#include "pidfd-util.h"
#include "pidref.h"
#include "process-util.h"
#include "string-util.h"

int nsexec_open_checked(unsigned flags) {
        if (!experimental_enabled())
                return -ENOSYS;

        return RET_NERRNO(nsexec_open(flags));
}

int nsexec_get_nsfd(int nsexec_fd, unsigned long clone_flag) {
        assert(nsexec_fd >= 0);

        return RET_NERRNO(ioctl(nsexec_fd, NSEXEC_GET_NSFD, clone_flag));
}

int nsexec_share_nsfd(int nsexec_fd, int ns_fd) {
        assert(nsexec_fd >= 0);
        assert(ns_fd >= 0);

        return RET_NERRNO(ioctl(nsexec_fd, NSEXEC_SHARE_NSFD, (unsigned long) ns_fd));
}

int nsexec_share_host_ns(int nsexec_fd, NamespaceType type) {
        _cleanup_close_ int ns_fd = -EBADF;

        assert(nsexec_fd >= 0);
        assert(type >= 0 && type < _NAMESPACE_TYPE_MAX);

        ns_fd = namespace_open_by_type(type);
        if (ns_fd == -ENOPKG)
                return 0;
        if (ns_fd < 0)
                return ns_fd;

        return nsexec_share_nsfd(nsexec_fd, ns_fd);
}

static const char *mntns_target_path(const char *where) {
        const char *p;

        assert(where);

        /* MOVE_MOUNT_T_MNTNS requires "/" for the initial root mount and paths without a leading slash for
         * mounts beneath the live mount namespace root. */
        p = skip_leading_chars(where, "/");
        if (isempty(p))
                return "/";

        return p;
}

int nsexec_move_mount(
                int mnt_fd,
                int mntns_fd,
                const char *where,
                bool follow_symlinks) {

        assert(mnt_fd >= 0);
        assert(mntns_fd >= 0);
        assert(where);

        return RET_NERRNO(move_mount(
                        mnt_fd,
                        "",
                        mntns_fd,
                        mntns_target_path(where),
                        MOVE_MOUNT_F_EMPTY_PATH | MOVE_MOUNT_T_MNTNS | (follow_symlinks ? MOVE_MOUNT_T_SYMLINKS : 0)));
}

int nsexec_clone_mount(
                int from_dfd,
                const char *from_path,
                int mntns_fd,
                const char *where,
                bool follow_symlinks) {

        unsigned flags = MOVE_MOUNT_CLONE | MOVE_MOUNT_T_MNTNS;

        assert(from_dfd >= 0 || from_dfd == AT_FDCWD);
        assert(mntns_fd >= 0);
        assert(where);

        if (isempty(from_path))
                flags |= MOVE_MOUNT_F_EMPTY_PATH;
        if (follow_symlinks)
                flags |= MOVE_MOUNT_T_SYMLINKS;

        return RET_NERRNO(move_mount(
                        from_dfd,
                        strempty(from_path),
                        mntns_fd,
                        mntns_target_path(where),
                        flags));
}

int nsexec_mount_in_mntns(
                int error_log_level,
                int nsexec_fd,
                int mntns_fd,
                const char *what,
                const char *where,
                const char *type,
                unsigned long flags,
                const char *options,
                bool follow_symlinks) {

        _cleanup_close_ int mnt_fd = -EBADF;
        int r;

        assert(nsexec_fd >= 0);
        assert(mntns_fd >= 0);
        assert(where);
        assert(type);

        mnt_fd = make_fsmount_full(error_log_level, what, type, flags, options, /* userns_fd= */ -EBADF, nsexec_fd);
        if (mnt_fd < 0)
                return mnt_fd;

        r = nsexec_move_mount(mnt_fd, mntns_fd, where, follow_symlinks);
        if (r < 0)
                return log_full_errno(error_log_level, r, "Failed to attach \"%s\" mount at \"%s\" in nsexec mount namespace: %m", type, where);

        return 0;
}

int nsexec_clone_into(
                int nsexec_fd,
                uint64_t extra_flags,
                int cgroup_fd,
                PidRef *ret_pidref) {

#ifdef __NR_clone3
        int pidfd = -EBADF, r;
        struct clone_args args = {
                .flags = CLONE_INTO_NSEXEC | extra_flags,
                .exit_signal = FLAGS_SET(extra_flags, CLONE_AUTOREAP) ? 0 : SIGCHLD,
                .nsexec = (uint64_t) nsexec_fd,
        };
        long ret;

        assert(nsexec_fd >= 0);
        assert((extra_flags & (CLONE_VM|CLONE_VFORK|CLONE_PIDFD)) == 0);
        assert_cc(sizeof(struct clone_args) == CLONE_ARGS_SIZE_VER3);

        if (ret_pidref) {
                args.flags |= CLONE_PIDFD;
                args.pidfd = PTR_TO_UINT64(&pidfd);
        }

        if (cgroup_fd >= 0) {
                args.flags |= CLONE_INTO_CGROUP;
                args.cgroup = (uint64_t) cgroup_fd;
        }

        ret = syscall(__NR_clone3, &args, sizeof(args));
        if (ret < 0)
                return -errno;

        if (ret == 0) {
                reset_cached_pid();
                return 0;
        }

        if (ret_pidref) {
                r = pidref_set_pidfd_consume(ret_pidref, TAKE_FD(pidfd));
                if (r < 0)
                        return r;
        }

        return 1;
#else
        return -ENOSYS;
#endif
}

int nsexec_wait(int nsexec_fd, siginfo_t *ret_si, int options) {
        siginfo_t si = {};

        assert(nsexec_fd >= 0);

        if (waitid((idtype_t) P_NSEXEC, (id_t) nsexec_fd, &si, options) < 0)
                return -errno;

        if (ret_si)
                *ret_si = si;

        return 0;
}

int nsexec_send_signal(int nsexec_fd, int sig) {
        assert(nsexec_fd >= 0);

        return RET_NERRNO(pidfd_send_signal(nsexec_fd, sig, /* info= */ NULL, /* flags= */ 0));
}
