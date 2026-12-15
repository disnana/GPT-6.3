// The primary and the preceding protected generation live beside the game.
#[path = "vault.rs"]
mod vault;

use crate::Profile;
use std::{
    fs::{self, File, OpenOptions},
    io::{self, ErrorKind, Read, Write},
    path::{Path, PathBuf},
    time::SystemTime,
};

const MAIN: &str = "godbreak.sav";
const BACK: &str = "godbreak.bak";

#[derive(PartialEq)]
enum Snapshot {
    Missing,
    Bytes(Vec<u8>),
    Oversize(u64, SystemTime),
    Unreadable,
}

impl Snapshot {
    fn read(path: &Path) -> io::Result<Self> {
        let file = match File::open(path) {
            Err(e) if e.kind() == ErrorKind::NotFound => return Ok(Self::Missing),
            result => result?,
        };
        let meta = file.metadata()?;
        if !meta.is_file() {
            return Err(io::Error::from(ErrorKind::InvalidInput));
        }
        if meta.len() > 16384 {
            return Ok(Self::Oversize(meta.len(), meta.modified()?));
        }
        let mut bytes = Vec::new();
        file.take(16385).read_to_end(&mut bytes)?;
        Ok(Self::Bytes(bytes))
    }
    fn protected(&self) -> Option<Profile> {
        match self {
            Self::Bytes(data) => Profile::parse(&vault::open(data).ok()?),
            _ => None,
        }
    }
}

// Serialize cooperating writers. OS locks are released even on a crash.
fn lock(dir: &Path) -> io::Result<File> {
    let mut opts = OpenOptions::new();
    opts.create(true).write(true).read(true).truncate(false);
    #[cfg(windows)]
    {
        use std::os::windows::fs::OpenOptionsExt;
        opts.share_mode(0);
    }
    let file = opts.open(dir.join("godbreak.lock"))?;
    #[cfg(unix)]
    {
        use std::os::fd::AsRawFd;
        extern "C" {
            fn flock(fd: i32, op: i32) -> i32;
        }
        // LOCK_EX | LOCK_NB
        if unsafe { flock(file.as_raw_fd(), 2 | 4) } != 0 {
            return Err(io::Error::last_os_error());
        }
    }
    Ok(file)
}

fn fresh(dir: &Path, suffix: &str) -> io::Result<(PathBuf, File)> {
    for n in 0..10000 {
        let path = dir.join(format!("godbreak.{}.{}.{}", std::process::id(), n, suffix));
        match File::create_new(&path) {
            Ok(f) => return Ok((path, f)),
            Err(e) if e.kind() == ErrorKind::AlreadyExists => continue,
            Err(e) => return Err(e),
        }
    }
    Err(io::Error::from(ErrorKind::AlreadyExists))
}
fn replace(dir: &Path, name: &str, bytes: &[u8]) -> io::Result<()> {
    let (tmp, mut f) = fresh(dir, "tmp")?;
    let result = (|| {
        f.write_all(bytes)?;
        f.sync_all()?;
        drop(f);
        fs::rename(&tmp, dir.join(name))
    })();
    if result.is_err() {
        let _ = fs::remove_file(tmp);
    }
    result
}
fn archive(dir: &Path, name: &str, suffix: &str) -> io::Result<()> {
    let mut input = File::open(dir.join(name))?;
    let (_, mut out) = fresh(dir, suffix)?;
    io::copy(&mut input, &mut out)?;
    out.sync_all()
}

pub struct Store {
    dir: PathBuf,
    main: Snapshot,
    back: Snapshot,
    legacy: Option<Profile>,
}
impl Store {
    pub fn load(dir: &Path) -> (Self, Option<Profile>, i32) {
        let read = |name: &str| Snapshot::read(&dir.join(name)).unwrap_or(Snapshot::Unreadable);
        let mut store = Self {
            dir: dir.to_owned(),
            main: read(MAIN),
            back: read(BACK),
            legacy: None,
        };
        if let Some(profile) = store.main.protected() {
            return (store, Some(profile), 0);
        }
        if let Some(profile) = store.back.protected() {
            return (store, Some(profile), 2);
        }
        // Accept old text only when no protected-generation backup exists.
        if store.back == Snapshot::Missing {
            match &store.main {
                Snapshot::Missing => return (store, None, 0),
                Snapshot::Bytes(bytes) if bytes.starts_with(b"GB1 ") => {
                    if let Some(p) = Profile::parse(bytes) {
                        store.legacy = Some(p);
                        return (store, Some(p), 1);
                    }
                }
                _ => {}
            }
        }
        (store, None, 3)
    }
    pub fn write(&mut self, profile: &Profile) -> io::Result<()> {
        let clear = profile.encode();
        if Profile::parse(&clear).as_ref() != Some(profile) {
            return Err(io::Error::from(ErrorKind::InvalidData));
        }
        let next = vault::seal(&clear)?;
        let dir = &self.dir;
        let _lock = lock(dir)?;
        if Snapshot::read(&dir.join(MAIN))? != self.main
            || Snapshot::read(&dir.join(BACK))? != self.back
        {
            return Err(io::Error::new(
                ErrorKind::WouldBlock,
                "Save changed outside this session",
            ));
        }
        let good_main = self.main.protected().is_some();
        let good_back = self.back.protected().is_some();
        if !good_main && self.main != Snapshot::Missing {
            archive(
                dir,
                MAIN,
                if self.legacy.is_some() {
                    "legacy"
                } else {
                    "recovery"
                },
            )?;
        }
        if !good_back && self.back != Snapshot::Missing {
            archive(dir, BACK, "recovery")?;
        }
        if good_main || !good_back {
            let backup = match (&self.main, self.legacy) {
                (Snapshot::Bytes(bytes), _) if good_main => bytes.clone(),
                (_, Some(old)) => vault::seal(&old.encode())?,
                _ => next.clone(),
            };
            replace(dir, BACK, &backup)?;
            self.back = Snapshot::Bytes(backup);
        }
        replace(dir, MAIN, &next)?;
        self.main = Snapshot::Bytes(next);
        self.legacy = None;
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    struct Scratch(PathBuf);
    impl Scratch {
        fn new() -> Self {
            static IDX: std::sync::atomic::AtomicUsize = std::sync::atomic::AtomicUsize::new(0);
            let path = std::env::temp_dir().join(format!(
                "godbreak-save-{}-{}-{:?}",
                std::process::id(),
                IDX.fetch_add(1, std::sync::atomic::Ordering::Relaxed),
                SystemTime::now()
                    .duration_since(SystemTime::UNIX_EPOCH)
                    .unwrap()
                    .as_nanos()
            ));
            fs::create_dir(&path).unwrap();
            Self(path)
        }
    }
    impl Drop for Scratch {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }
    #[test]
    fn migrate_then_reject_plain_downgrade() {
        let t = Scratch::new();
        let d = &t.0;
        let before = Profile::default();
        fs::write(d.join(MAIN), before.encode()).unwrap();
        let (mut store, found, status) = Store::load(d);
        assert_eq!((found, status), (Some(before), 1));
        let after = Profile::parse(b"GB1 25 1 0 0 6 7 0 1 3").unwrap();
        store.write(&after).unwrap();
        assert!(fs::read_dir(d)
            .unwrap()
            .flatten()
            .any(|e| e.path().extension().is_some_and(|ext| ext == "legacy")));
        assert_eq!(Store::load(d).1, Some(after));
        fs::write(d.join(MAIN), after.encode()).unwrap();
        let (_, recovered, status) = Store::load(d);
        assert_eq!((recovered, status), (Some(before), 2));
    }
    #[test]
    fn stale_writer_cannot_overwrite() {
        let t = Scratch::new();
        let d = &t.0;
        let (mut a, _, _) = Store::load(d);
        let (mut b, _, _) = Store::load(d);
        a.write(&Profile::default()).unwrap();
        assert!(b.write(&Profile::default()).is_err());
        fs::write(d.join(MAIN), b"changed").unwrap();
        assert!(a.write(&Profile::default()).is_err());
        let (mut recovered, found, status) = Store::load(d);
        assert_eq!((found, status), (Some(Profile::default()), 2));
        recovered.write(&Profile::default()).unwrap();
        assert_eq!(Store::load(d).2, 0);
    }
    #[test]
    fn corrupt_pair_is_archived() {
        let t = Scratch::new();
        let d = &t.0;
        fs::write(d.join(MAIN), vec![0; 20000]).unwrap();
        fs::write(d.join(BACK), b"bad").unwrap();
        let (mut store, p, status) = Store::load(d);
        assert_eq!((p, status), (None, 3));
        store.write(&Profile::default()).unwrap();
        assert_eq!(
            fs::read_dir(d)
                .unwrap()
                .flatten()
                .filter(|e| e.path().extension().is_some_and(|ext| ext == "recovery"))
                .count(),
            2
        );
        assert_eq!(Store::load(d).2, 0);
    }
}
