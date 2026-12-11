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

struct fuse_read_buf {
	char	read_buf[FUSE_MIN_READ_BUFFER];
	size_t	request_size;
};

int	fuse_read(struct fuse_read_buf *request, int fuse_fd) {
	ssize_t	rd_bytes = read(fuse_fd, request->read_buf, sizeof(request->read_buf));
	if (rd_bytes < 0) {
		perror("read");
		return (-1);
	}
	request->request_size = (size_t)rd_bytes;
	return (0);
}

struct fuse_write_buf {
	char	write_buf[8192];
	size_t	responce_size;
};

int	fuse_write(struct fuse_write_buf *responce, int fuse_fd) {
	ssize_t	wr_bytes = write(fuse_fd, responce->write_buf, sizeof(responce->write_buf));
	if (wr_bytes < 0) {
		perror("write");
		return (-1);
	}
	return (0);
}

void	export_in_header(struct fuse_in_header *in_header, const struct fuse_read_buf *request) {
	memcpy(in_header, request, sizeof(struct fuse_in_header));
	return (0);
}

int	handle_init(struct fuse_write_buf *responce, struct fuse_in_header *in_header, char *payload) {
	// WIP
	return (0);
}

int	process_request(struct fuse_write_buf *responce, const struct fuse_read_buf *request) {
	struct fuse_in_header	in_header;
	export_in_header(&in_header, request);
	int (*handler)(struct fuse_write_buf *, struct fuse_in_header*, char *);
	switch (in_header.opcode) {
		case FUSE_INIT:
			handler = handle_init;
	}
	if (handler(responce, &in_header, request->read_buf + sizeof(struct fuse_in_header)) < 0)
		return (-1);
	return (0);
}

int	process_kernel_request(int fuse_fd) {
	struct fuse_read_buf	request;
	struct fuse_write_buf	responce;

	if (fuse_read(&request, fuse_fd) < 0)
		return (-1);

	if (process_request(&responce, &request) < 0)
		return (0);

	if (fuse_write(&responce, fuse_fd) < 0)
		return (-1);
	return (0);
}

int	fs_loop(int fuse_fd) {
	while (1) {
		if (process_kernel_request(fuse_fd) < 0)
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
