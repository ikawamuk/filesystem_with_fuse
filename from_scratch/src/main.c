#include <linux/fuse.h>
#include <sys/mount.h>
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <stdint.h>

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
	if (responce->responce_size == 0)
		return (0);
	ssize_t	wr_bytes = write(fuse_fd, responce->write_buf, responce->responce_size);
	if (wr_bytes < 0) {
		perror("write");
		return (-1);
	}
	return (0);
}

void	export_in_header(struct fuse_in_header *in_header, const struct fuse_read_buf *request) {
	memcpy(in_header, request, sizeof(struct fuse_in_header));
}

void	load_init_in(struct fuse_init_in *init_in, const char *payload) {
	memcpy(init_in, payload, sizeof(struct fuse_init_in));
}

void	set_init_output_to_buf(struct fuse_write_buf *responce, struct fuse_out_header *out_header, struct fuse_init_out *init_out) {
	memcpy(responce->write_buf,                       out_header, sizeof(struct fuse_out_header));
	memcpy(responce->write_buf + sizeof(*out_header), init_out, sizeof(struct fuse_init_out));
	responce->responce_size = sizeof(struct fuse_out_header) + sizeof(struct fuse_init_out);
}

void	set_error_output(struct fuse_write_buf *responce, const struct fuse_in_header *in_header, int err) {
	struct fuse_out_header	out_header;
	out_header.error = -err;
	out_header.unique = in_header->unique;
	out_header.len = sizeof(struct fuse_out_header);

	memcpy(responce->write_buf, &out_header, sizeof(struct fuse_out_header));
	responce->responce_size = sizeof(out_header);
}

/*
	struct fuse_init_out {
		uint32_t	major;                 // 1. 使用するFUSEプロトコルのメジャーバージョン
		uint32_t	minor;                 // 2. 使用するFUSEプロトコルのマイナーバージョン
		uint32_t	max_readahead;         // 3. 先読みするデータの上限
		uint32_t	flags;                 // 4. 有効にする拡張機能
		uint16_t	max_background;        // 5. 未完了のバックグラウンドリクエストの上限
		uint16_t	congestion_threshold;  // 6. 混雑状態と判断するリクエスト数
		uint32_t	max_write;             // 7. 1回のWRITEリクエストに含めるデータの上限
		uint32_t	time_gran;             // 8. タイムスタンプの時間分解能
		uint16_t	max_pages;             // 9. 1リクエストで扱うメモリページ数の上限
		uint16_t	map_alignment;         // 10. DAXのマッピングにおけるアラインメント
		uint32_t	unused[8];             // - 将来の拡張用の予約領域
	};
*/

// 1,2
const uint32_t MYFS_VERSION = FUSE_KERNEL_VERSION;
const uint32_t MYFS_MINOR_VERSION = FUSE_KERNEL_MINOR_VERSION;
int	negotiate_version(struct fuse_init_out *init_out, const struct fuse_init_in *init_in) {
	if (init_in->major != MYFS_VERSION) {
		// 一旦一致してるやつだけ
		return (-1);
	}
	init_out->major = init_in->major;
	init_out->minor = init_in->minor < MYFS_MINOR_VERSION ? init_in->minor : MYFS_MINOR_VERSION;
	return (0);
}

void	negociate_capabilities(struct fuse_init_out *init_out, const struct fuse_init_in *init_in) {
	const uint32_t	supported_flags = 0;
	init_out->flags = init_in->flags & supported_flags;
}

void	configure_parameters(struct fuse_init_out *init_out, const struct fuse_init_in *init_in) {
	init_out->max_readahead = 0;
	init_out->max_background = 16;
	init_out->congestion_threshold = 12;
	init_out->max_write = 4096;
	init_out->time_gran = 1;
	init_out->max_pages = 0;
	init_out->map_alignment = 0;
}

void	set_init_out_header(struct fuse_out_header *out_header, const struct fuse_in_header *in_header) {
	out_header->error = 0;
	out_header->len = sizeof(struct fuse_out_header) + sizeof(struct fuse_init_out);
	out_header->unique = in_header->unique;
}

int	handle_init(struct fuse_write_buf *responce, const struct fuse_in_header *in_header, const char *payload) {
	struct fuse_init_in	init_in = {0};
	load_init_in(&init_in, payload);

	struct fuse_out_header	out_header = {0};
	struct fuse_init_out	init_out = {0};

	// 1, 2
	if (negotiate_version(&init_out, &init_in) < 0) {
		set_error_output(responce, in_header, EPROTO);
		return (-1);
	}
	// 4
	negociate_capabilities(&init_out, &init_in);
	// 3, 5, 6, 7, 8 ,9 10
	configure_parameters(&init_out, &init_in);

	set_init_out_header(&out_header, in_header);

	set_init_output_to_buf(responce, &out_header, &init_out);
	return (0);
}

void	load_getattr_in(struct fuse_getattr_in *getattr_in, const char *payload) {
	memcpy(getattr_in, payload, sizeof(struct fuse_getattr_in));
}

void	set_getattr_out_header(struct fuse_out_header *out_header, const struct fuse_in_header *in_header) {
	out_header->error = 0;
	out_header->len = sizeof(struct fuse_out_header) + sizeof(struct fuse_attr_out);
	out_header->unique = in_header->unique;
}

void	set_getattr_output_to_buf(struct fuse_write_buf *responce, struct fuse_out_header *out_header, struct fuse_attr_out *getattr_out) {
	memcpy(responce->write_buf,                       out_header, sizeof(struct fuse_out_header));
	memcpy(responce->write_buf + sizeof(*out_header), getattr_out, sizeof(struct fuse_attr_out));
	responce->responce_size = sizeof(struct fuse_out_header) + sizeof(struct fuse_attr_out);
}

/*
	struct fuse_attr_out {
		uint64_t	attr_valid;       // 1. 属性キャッシュの有効期間（秒）
		uint32_t	attr_valid_nsec;  // 2. 属性キャッシュの有効期間（ナノ秒部分）
		uint32_t	dummy;            // 3. パディング
		struct fuse_attr attr;        // 4. ファイルの属性情報
	};

	struct fuse_attr {
		uint64_t	ino;        // 1. 
		uint64_t	size;       // 2. 
		uint64_t	blocks;     // 3. 
		uint64_t	atime;      // 4. 
		uint64_t	mtime;      // 5. 
		uint64_t	ctime;      // 6. 
		uint32_t	atimensec;  // 7. 
		uint32_t	mtimensec;  // 8. 
		uint32_t	ctimensec;  // 9. 
		uint32_t	mode;       // 10. 
		uint32_t	nlink;      // 11. 
		uint32_t	uid;        // 12. 
		uint32_t	gid;        // 13. 
		uint32_t	rdev;       // 14. 
		uint32_t	blksize;    // 15. 
		uint32_t	flags;      // 16. 
	};
*/

void	configure_cache_timeout(struct fuse_attr_out *getattr_out) {
	getattr_out->attr_valid = 0;
	getattr_out->attr_valid_nsec = 0;
}

// 1, 10, 11, 12, 13, 15
void	build_root_attr(struct fuse_attr *attr) {
	memset(attr, 0, sizeof(*attr));
	attr->ino = FUSE_ROOT_ID;
	attr->mode = S_IFDIR | 0755;
	attr->nlink = 2;
	attr->uid = getuid();
	attr->gid = getgid();
	attr->blksize = 4096;
}

void	build_fake_file_attr(struct fuse_attr *attr) {
	memset(attr, 0, sizeof(*attr));
	attr->ino = 42;
	attr->mode = S_IFREG | 0444;
	attr->nlink = 1;
	attr->size = 42;
	attr->uid = getuid();
	attr->gid = getgid();
	attr->blksize = 4096;
}

int	handle_getattr(struct fuse_write_buf *responce, const struct fuse_in_header *in_header, const char *payload) {
	struct fuse_getattr_in	getattr_in = {0};
	load_getattr_in(&getattr_in, payload);

	struct fuse_out_header	out_header = {0};
	struct fuse_attr_out	getattr_out = {0};

	// 1, 2,
	configure_cache_timeout(&getattr_out);
	// 3. 不要
	// 4
	if (in_header->nodeid == FUSE_ROOT_ID)
		build_root_attr(&getattr_out.attr);
	else
		build_fake_file_attr(&getattr_out.attr);

	set_getattr_out_header(&out_header, in_header);
	set_getattr_output_to_buf(responce, &out_header, &getattr_out);
	return (0);
}
void	set_lookup_out_header(struct fuse_out_header *out_header, const struct fuse_in_header *in_header) {
	out_header->error = 0;
	out_header->len = sizeof(struct fuse_out_header) + sizeof(struct fuse_entry_out);
	out_header->unique = in_header->unique;
}

void	set_lookup_output_to_buf(struct fuse_write_buf *responce, struct fuse_out_header *out_header, struct fuse_entry_out *lookup_out) {
	memcpy(responce->write_buf,                       out_header, sizeof(struct fuse_out_header));
	memcpy(responce->write_buf + sizeof(*out_header), lookup_out, sizeof(struct fuse_entry_out));
	responce->responce_size = sizeof(struct fuse_out_header) + sizeof(struct fuse_entry_out);
}

/*
	struct fuse_entry_out {
		uint64_t nodeid;           // 1. 対象のnodeid
		uint64_t generation;       // 2. inodeの世代番号
		uint64_t entry_valid;      // 3. 名前解決キャッシュの有効期間（秒）
		uint64_t attr_valid;       // 4. 属性キャッシュの有効期間（秒）
		uint32_t entry_valid_nsec; // 5. 3のナノ秒部分
		uint32_t attr_valid_nsec;  // 6. 4のナノ秒部分
		struct fuse_attr attr;     // 7. ファイルの属性情報
	};
*/
int	handle_lookup(struct fuse_write_buf *responce, const struct fuse_in_header *in_header, const char *payload) {
	size_t	payload_size = in_header->len - sizeof(*in_header);
	if (memchr(payload, '\0', payload_size) == NULL) {
		set_error_output(responce, in_header, EPROTO);
		return (0);
	}

	char	*file_name;
	memcpy(file_name, payload, payload_size);

	struct fuse_out_header	out_header = {0};
	struct fuse_entry_out	lookup_out = {0};

	if (in_header->nodeid != FUSE_ROOT_ID || strcmp(file_name, "hello.txt") != 0) {
		set_error_output(responce, in_header, ENOENT);
		return (0);
	}

	lookup_out.nodeid = 2;
	lookup_out.generation = 1;
	build_fake_file_attr(&lookup_out.attr);

	set_lookup_out_header(&out_header, in_header);
	set_lookup_output_to_buf(responce, &out_header, &lookup_out);
	return (0);
}


int	process_request(struct fuse_write_buf *responce, const struct fuse_read_buf *request) {
	struct fuse_in_header	in_header = {0};
	export_in_header(&in_header, request);

	if (request->request_size != in_header.len) {
		set_error_output(responce, &in_header, ENOSYS);
		return (0);
	}

	int (*handler)(struct fuse_write_buf *, const struct fuse_in_header*, const char *);
	switch (in_header.opcode) {
		case FUSE_INIT:
			handler = handle_init;
			break ;
		case FUSE_GETATTR:
			handler = handle_getattr;
			break ;
		case FUSE_LOOKUP:
			handler = handle_lookup;
			break ;
		default:
			dprintf(2, "myfs: unsupported opcode: %u\n", in_header.opcode);
			set_error_output(responce, &in_header, ENOSYS);
			return (0);
	}
	if (handler(responce, &in_header, request->read_buf + sizeof(struct fuse_in_header)) < 0)
		return (-1);
	return (0);
}

int	process_kernel_request(int fuse_fd) {
	struct fuse_read_buf	request = {0};
	struct fuse_write_buf	responce = {0};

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
