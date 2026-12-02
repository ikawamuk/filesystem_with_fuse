use fuser::{
    Filesystem,
    Request,
    INodeNo,
    FileHandle,
    ReplyAttr,
    FileAttr,
    FileType,
    Errno,
};
use std::time::{Duration, UNIX_EPOCH};
pub struct MyFs;

impl Filesystem for MyFs {

fn getattr (
    &self,
    req: &Request,
    ino: INodeNo,
    _fh: Option<FileHandle>,
    reply: ReplyAttr
) {
    let attr = FileAttr {
        ino: INodeNo::ROOT,
        size: 0,
        blocks: 0,
        atime: UNIX_EPOCH,
        mtime: UNIX_EPOCH,
        ctime: UNIX_EPOCH,
        crtime: UNIX_EPOCH,
        kind: FileType::Directory,
        perm: 0o755,
        nlink: 2,
        uid: req.uid().unwrap_or(0),
        gid: req.gid().unwrap_or(0),
        rdev: 0,
        blksize: 4096,
        flags: 0,
    };
    if ino != INodeNo::ROOT {
        reply.error(Errno::ENOENT);
        return;
    }
    reply.attr(&Duration::ZERO, &attr);
}

}

