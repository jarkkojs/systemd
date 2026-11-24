/* SPDX-License-Identifier: LGPL-2.1-or-later */

#include <linux/nsfs.h>
#include <sched.h>
#include <sys/mount.h>
#include <sys/runfd.h>
#include <sys/wait.h>
#include <unistd.h>

#include "alloc-util.h"
#include "env-util.h"
#include "errno-util.h"
#include "fd-util.h"
#include "namespace-util.h"
#include "runfd-util.h"
#include "pidref.h"
#include "process-util.h"
#include "tests.h"
#include "user-util.h"

TEST(runfd_experimental_gate) {
        _cleanup_free_ char *saved_exp = NULL;
        const char *e = getenv("SYSTEMD_EXPERIMENTAL");
        if (e)
                ASSERT_NOT_NULL(saved_exp = strdup(e));

        ASSERT_OK_ERRNO(setenv("SYSTEMD_EXPERIMENTAL", "0", /* replace= */ 1));
        ASSERT_ERROR(runfd_open_checked(RUNFD_AUTOKILL), ENOSYS);

        (void) set_unset_env("SYSTEMD_EXPERIMENTAL", saved_exp, /* overwrite= */ true);
}

TEST(runfd_lifecycle) {
        _cleanup_free_ char *saved_exp = NULL;
        const char *e = getenv("SYSTEMD_EXPERIMENTAL");
        if (e)
                ASSERT_NOT_NULL(saved_exp = strdup(e));

        ASSERT_OK_ERRNO(setenv("SYSTEMD_EXPERIMENTAL", "1", /* replace= */ 1));

        _cleanup_close_ int runfd_fd = runfd_open_checked(RUNFD_AUTOKILL);
        if (ERRNO_IS_NEG_NOT_SUPPORTED(runfd_fd) || ERRNO_IS_NEG_PRIVILEGE(runfd_fd)) {
                (void) set_unset_env("SYSTEMD_EXPERIMENTAL", saved_exp, /* overwrite= */ true);
                return (void) log_tests_skipped_errno(runfd_fd, "runfd() is not available on this kernel");
        }
        ASSERT_OK(runfd_fd);

        _cleanup_close_ int userns_fd = ASSERT_OK(runfd_get_nsfd(runfd_fd, CLONE_NEWUSER));
        ASSERT_OK(userns_set_idmap_extents(
                        userns_fd,
                        &(const struct userns_idmap_extent) { .first = 0, .lower_first = getuid(), .count = 1 }, 1,
                        &(const struct userns_idmap_extent) { .first = 0, .lower_first = getgid(), .count = 1 }, 1,
                        /* projid_extents= */ NULL,
                        /* n_projid_extents= */ 0,
                        /* setgroups_deny= */ true));

        _cleanup_close_ int mntns_fd = ASSERT_OK(runfd_get_nsfd(runfd_fd, CLONE_NEWNS));

        _cleanup_free_ char *root_opts = NULL;
        ASSERT_OK(asprintf(&root_opts, "mode=0755,uid=" UID_FMT ",gid=" GID_FMT, getuid(), getgid()));
        ASSERT_OK(runfd_mount_in_mntns(
                        LOG_ERR,
                        runfd_fd,
                        mntns_fd,
                        "tmpfs",
                        "/",
                        "tmpfs",
                        MS_NOSUID|MS_NODEV,
                        root_opts,
                        /* follow_symlinks= */ false));

        _cleanup_(pidref_done) PidRef child = PIDREF_NULL;
        int r = ASSERT_OK(runfd_clone_into(runfd_fd, /* extra_flags= */ 0, /* cgroup_fd= */ -EBADF, &child));
        if (r == 0) {
                (void) maybe_setgroups(/* size= */ 0, /* list= */ NULL);
                ASSERT_OK(reset_uid_gid());
                ASSERT_EQ(getpid_cached(), 1);
                _exit(42);
        }

        siginfo_t si = {};
        ASSERT_OK(runfd_wait(runfd_fd, &si, WEXITED));
        ASSERT_EQ(si.si_code, CLD_EXITED);
        ASSERT_EQ(si.si_status, 42);

        ASSERT_OK(pidref_wait_for_terminate(&child, /* ret_si= */ NULL));

        (void) set_unset_env("SYSTEMD_EXPERIMENTAL", saved_exp, /* overwrite= */ true);
}

DEFINE_TEST_MAIN(LOG_DEBUG);
