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

int	get_header(struct fuse_in_header *in_header, const char *rd_buf, size_t rd_size) {
	if (rd_size < sizeof(in_header))
		return (-1);
	memcpy(&in_header, rd_buf, sizeof(in_header));
	if (in_header->len != rd_size)
		return (-1);
	return (0);
}

int	handle_fuse_init(struct fuse_out_header *out_header) {
	struct fuse_init_out out = {0};


}

int	dispatch(struct fuse_out_header *out_header, const struct fuse_in_header *in_header) {
	switch (in_header->opcode)
	{
		case FUSE_INIT:
			memcpy(wr_buf, &out_header, sizeof(out_header));
			memcpy(wr_buf + sizeof(out_header), &out, sizeof(out));
			break;
		case FUSE_FORGET:
		case FUSE_BATCH_FORGET:
			out_header->len = 0;
			break;
		default:
			out_header->error = -ENOSYS;
			break;
	}
	return (0);
}

int	process_request(char *wr_buf, size_t wr_size, const char *rd_buf, size_t rd_size) {
	struct fuse_in_header in_header;
	struct fuse_out_header out_header;

	if (get_header(&in_header, rd_buf, rd_size) < 0)
		return (-1);

	printf("len: %u\n", in_header.len);
	printf("opcode: %u\n", in_header.opcode);

	if (dispatch(&out_header, &in_header) < 0)
		return (-1);

	if (wr_size < sizeof(out_header))
		return (-1);
	memcpy(wr_buf, &out_header, sizeof(out_header));
	return (0);
}

int	fs_loop(int fuse_fd) {
	while (1) {
		char	rd_buf[FUSE_MIN_READ_BUFFER];
		ssize_t rdbytes = read(fuse_fd, rd_buf, sizeof(rd_buf));
		if (rdbytes < 0) {
			perror("read");
			return (-1);
		}
		char	wr_buf[8192];
		ssize_t wr_size = sizeof(wr_buf);
		if (process_request(wr_buf, wr_size, rd_buf, rdbytes) < 0) {
			dprintf(2, "Error: failed to process request\n");
			return (-1);
		}
		ssize_t n = write(fuse_fd, wr_buf, wr_size);
		if (n < 0) {
			perror("write");
			return (-1);
		}
		if ((size_t)n != wr_size)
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
