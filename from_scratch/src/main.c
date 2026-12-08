#include <linux/fuse.h>
#include <sys/mount.h>
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>

int	mount_fs(int fuse_fd, const char *mount_point) {
	char 			*fs_name = "myfs";
	char 			*fs_type = "fuse";
	unsigned long	flags = 0; // ホントは MS_NOSUID | MS_NODEV が推奨される
	char			opt_buf[256];

	snprintf(opt_buf, sizeof(opt_buf),
		"fd=%d,rootmode=%o,user_id=%u,group_id=%u",
		fuse_fd, S_IFDIR, getuid(), getgid());
	if (mount(fs_name, mount_point, fs_type, flags, opt_buf) < 0) {
		perror("mount");
		return (-1);
	}
	return (0);
}

int	main(int argc, char *argv[]) {
	if (argc < 2) {
		dprintf(STDERR_FILENO, "Usage: %s <mountpoint>\n", argv[0]);
		return (1);
	}
	int fuse_fd = open("/dev/fuse", O_RDWR);
	if (fuse_fd < 0) {
		perror("open");
		return (-1);
	}
	if (mount_fs(fuse_fd, argv[1]) < 0)
		return (1);
	if (fs_loop(fuse_fd) < 0)
		return (1);
	return (0);
}
