/* SPDX-License-Identifier: LGPL-2.1-or-later */

#include <linux/nsfs.h>
#include <sched.h>
#include <sys/mount.h>
#include <sys/nsexec.h>
#include <sys/wait.h>
#include <unistd.h>

#include "alloc-util.h"
#include "env-util.h"
#include "errno-util.h"
#include "fd-util.h"
#include "namespace-util.h"
#include "nsexec-util.h"
#include "pidref.h"
#include "process-util.h"
#include "tests.h"
#include "user-util.h"

TEST(nsexec_experimental_gate) {
        _cleanup_free_ char *saved_exp = NULL;
        const char *e = getenv("SYSTEMD_EXPERIMENTAL");
        if (e)
                ASSERT_NOT_NULL(saved_exp = strdup(e));

        ASSERT_OK_ERRNO(setenv("SYSTEMD_EXPERIMENTAL", "0", /* replace= */ 1));
        ASSERT_ERROR(nsexec_open_checked(NSEXEC_AUTOKILL), ENOSYS);

        (void) set_unset_env("SYSTEMD_EXPERIMENTAL", saved_exp, /* overwrite= */ true);
}

TEST(nsexec_lifecycle) {
        _cleanup_free_ char *saved_exp = NULL;
        const char *e = getenv("SYSTEMD_EXPERIMENTAL");
        if (e)
                ASSERT_NOT_NULL(saved_exp = strdup(e));

        ASSERT_OK_ERRNO(setenv("SYSTEMD_EXPERIMENTAL", "1", /* replace= */ 1));

        _cleanup_close_ int nsexec_fd = nsexec_open_checked(NSEXEC_AUTOKILL);
        if (ERRNO_IS_NEG_NOT_SUPPORTED(nsexec_fd) || ERRNO_IS_NEG_PRIVILEGE(nsexec_fd)) {
                (void) set_unset_env("SYSTEMD_EXPERIMENTAL", saved_exp, /* overwrite= */ true);
                return (void) log_tests_skipped_errno(nsexec_fd, "nsexec_open() is not available on this kernel");
        }
        ASSERT_OK(nsexec_fd);

        _cleanup_close_ int userns_fd = ASSERT_OK(nsexec_get_nsfd(nsexec_fd, CLONE_NEWUSER));
        ASSERT_OK(userns_set_idmap_extents(
                        userns_fd,
                        &(const struct userns_idmap_extent) { .first = 0, .lower_first = getuid(), .count = 1 }, 1,
                        &(const struct userns_idmap_extent) { .first = 0, .lower_first = getgid(), .count = 1 }, 1,
                        /* projid_extents= */ NULL,
                        /* n_projid_extents= */ 0,
                        /* setgroups_deny= */ true));

        _cleanup_close_ int mntns_fd = ASSERT_OK(nsexec_get_nsfd(nsexec_fd, CLONE_NEWNS));

        _cleanup_free_ char *root_opts = NULL;
        ASSERT_OK(asprintf(&root_opts, "mode=0755,uid=" UID_FMT ",gid=" GID_FMT, getuid(), getgid()));
        ASSERT_OK(nsexec_mount_in_mntns(
                        LOG_ERR,
                        nsexec_fd,
                        mntns_fd,
                        "tmpfs",
                        "/",
                        "tmpfs",
                        MS_NOSUID|MS_NODEV,
                        root_opts,
                        /* follow_symlinks= */ false));

        _cleanup_(pidref_done) PidRef child = PIDREF_NULL;
        int r = ASSERT_OK(nsexec_clone_into(nsexec_fd, /* extra_flags= */ 0, /* cgroup_fd= */ -EBADF, &child));
        if (r == 0) {
                (void) maybe_setgroups(/* size= */ 0, /* list= */ NULL);
                ASSERT_OK(reset_uid_gid());
                ASSERT_EQ(getpid_cached(), 1);
                _exit(42);
        }

        siginfo_t si = {};
        ASSERT_OK(nsexec_wait(nsexec_fd, &si, WEXITED));
        ASSERT_EQ(si.si_code, CLD_EXITED);
        ASSERT_EQ(si.si_status, 42);

        ASSERT_OK(pidref_wait_for_terminate(&child, /* ret_si= */ NULL));

        (void) set_unset_env("SYSTEMD_EXPERIMENTAL", saved_exp, /* overwrite= */ true);
}

DEFINE_TEST_MAIN(LOG_DEBUG);
