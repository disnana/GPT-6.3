// User-scoped protection for small GODBREAK profiles. It detects edits made
// outside the game, but is not proof of origin against the account owner.
use std::io::{self, ErrorKind};

#[cfg(windows)]
const MAGIC: &[u8; 4] = b"GBW2";
#[cfg(not(windows))]
const MAGIC: &[u8; 4] = b"GBD2";

const MAX_CLEAR: usize = 4096;
const MAX_FILE: usize = 16384;

fn invalid() -> io::Error {
    io::Error::new(ErrorKind::InvalidData, "Invalid GODBREAK profile envelope")
}

pub fn seal(clear: &[u8]) -> io::Result<Vec<u8>> {
    if clear.is_empty() || clear.len() > MAX_CLEAR {
        return Err(invalid());
    }
    let payload = platform::protect(clear)?;
    if payload.is_empty() || payload.len() > MAX_FILE - 8 {
        return Err(invalid());
    }
    let mut file = Vec::with_capacity(payload.len() + 8);
    file.extend_from_slice(MAGIC);
    file.extend_from_slice(&(payload.len() as u32).to_le_bytes());
    file.extend_from_slice(&payload);
    Ok(file)
}

pub fn open(sealed: &[u8]) -> io::Result<Vec<u8>> {
    if !(9..=MAX_FILE).contains(&sealed.len())
        || !sealed.starts_with(MAGIC)
        || sealed[4..8] != ((sealed.len() - 8) as u32).to_le_bytes()
    {
        return Err(invalid());
    }
    let clear = platform::unprotect(&sealed[8..])?;
    if clear.is_empty() || clear.len() > MAX_CLEAR {
        return Err(invalid());
    }
    Ok(clear)
}

#[cfg(windows)]
mod platform {
    use super::*;
    use std::{ffi::c_void, ptr, slice};

    #[repr(C)]
    struct Blob {
        len: u32,
        data: *mut u8,
    }

    #[link(name = "crypt32")]
    extern "system" {
        fn CryptProtectData(
            input: *const Blob,
            description: *const u16,
            entropy: *const Blob,
            reserved: *mut c_void,
            prompt: *const c_void,
            flags: u32,
            output: *mut Blob,
        ) -> i32;
        fn CryptUnprotectData(
            input: *const Blob,
            description: *mut *mut u16,
            entropy: *const Blob,
            reserved: *mut c_void,
            prompt: *const c_void,
            flags: u32,
            output: *mut Blob,
        ) -> i32;
    }

    #[link(name = "kernel32")]
    extern "system" {
        fn LocalFree(ptr: *mut c_void) -> *mut c_void;
    }

    pub(super) fn protect(data: &[u8]) -> io::Result<Vec<u8>> {
        transform(data, true)
    }

    pub(super) fn unprotect(data: &[u8]) -> io::Result<Vec<u8>> {
        transform(data, false)
    }

    fn transform(data: &[u8], encrypt: bool) -> io::Result<Vec<u8>> {
        const UI_FORBIDDEN: u32 = 1;
        // Domain separator, not a secret. DPAPI manages the per-user keys.
        const PURPOSE: &[u8] = b"GODBREAK/profile/GBW2";
        let input = Blob {
            len: data.len() as u32,
            data: data.as_ptr().cast_mut(),
        };
        let entropy = Blob {
            len: PURPOSE.len() as u32,
            data: PURPOSE.as_ptr().cast_mut(),
        };
        let mut output = Blob {
            len: 0,
            data: ptr::null_mut(),
        };
        // Both input buffers are bounded, read-only and live for the call.
        // DPAPI allocates the output, which we must release with LocalFree.
        let ok = unsafe {
            if encrypt {
                CryptProtectData(
                    &input,
                    ptr::null(),
                    &entropy,
                    ptr::null_mut(),
                    ptr::null(),
                    UI_FORBIDDEN,
                    &mut output,
                )
            } else {
                CryptUnprotectData(
                    &input,
                    ptr::null_mut(),
                    &entropy,
                    ptr::null_mut(),
                    ptr::null(),
                    UI_FORBIDDEN,
                    &mut output,
                )
            }
        };
        if ok == 0 {
            return Err(io::Error::last_os_error());
        }
        if output.data.is_null() {
            return Err(invalid());
        }
        let n = output.len as usize;
        let result = if n == 0 || n > MAX_FILE {
            Err(invalid())
        } else {
            // The successful call guarantees n initialized bytes.
            Ok(unsafe { slice::from_raw_parts(output.data, n) }.to_vec())
        };
        unsafe {
            LocalFree(output.data.cast());
        }
        result
    }
}

#[cfg(not(windows))]
mod platform {
    use super::*;
    // Development builds only. This detects accidental corruption, provides
    // no authentication, and cannot write a Windows-compatible envelope.
    fn checksum(data: &[u8]) -> [u8; 4] {
        data.iter()
            .fold(0x811c9dc5u32, |h, b| {
                (h ^ *b as u32).wrapping_mul(0x01000193)
            })
            .to_le_bytes()
    }

    pub(super) fn protect(data: &[u8]) -> io::Result<Vec<u8>> {
        let mut out = data.to_vec();
        out.extend_from_slice(&checksum(data));
        Ok(out)
    }

    pub(super) fn unprotect(data: &[u8]) -> io::Result<Vec<u8>> {
        if data.len() <= 4 {
            return Err(invalid());
        }
        let (clear, check) = data.split_at(data.len() - 4);
        if checksum(clear) != check {
            return Err(invalid());
        }
        Ok(clear.to_vec())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn profile_round_trip_and_damage() {
        let bytes = b"GODBREAK\x00\x01\xff\n";
        let sealed = seal(bytes).unwrap();
        assert_eq!(open(&sealed).unwrap(), bytes);
        for pos in [0, 4, sealed.len() - 1] {
            let mut bad = sealed.clone();
            bad[pos] ^= 0x40;
            assert!(open(&bad).is_err());
        }
        let mut foreign = sealed.clone();
        foreign[2] = if cfg!(windows) { b'D' } else { b'W' };
        assert!(open(&foreign).is_err());
        assert!(open(&sealed[..sealed.len() - 1]).is_err());
        let mut extra = sealed;
        extra.push(0);
        assert!(open(&extra).is_err());
    }

    #[test]
    fn profile_bounds() {
        assert!(seal(&[]).is_err());
        assert!(seal(&[0; MAX_CLEAR + 1]).is_err());
        let largest = vec![123; MAX_CLEAR];
        assert_eq!(open(&seal(&largest).unwrap()).unwrap(), largest);
        for n in 0..=8 {
            assert!(open(&[0; 8][..n]).is_err());
        }
        assert!(open(&vec![0; MAX_FILE + 1]).is_err());
    }
}
