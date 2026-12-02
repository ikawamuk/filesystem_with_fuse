mod fs;

use fuser::{Config, MountOption};
use fs::MyFs;

fn main() -> std::io::Result<()> {
    let mountpoint = std::env::args()
        .nth(1).expect("Usage: myfs <mountpoint>");
    let mut config = Config::default();
    config.mount_options.push(MountOption::FSName("myfs".to_string()));
    fuser::mount(MyFs, mountpoint, &config)
}
