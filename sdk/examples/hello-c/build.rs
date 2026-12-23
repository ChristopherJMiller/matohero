//! Compiles hello.c into a plugin library (libhello_c.so, or hello_c.dll for Windows targets) with the
//! target's C compiler: $CC_<target>, then $CC, then cc. The dev shell sets CC_i686_unknown_linux_gnu
//! and CC_i686_pc_windows_gnu.
use std::env;
use std::path::PathBuf;
use std::process::Command;

fn main() {
    let target = env::var("TARGET").unwrap();
    let dir = PathBuf::from(env::var("CARGO_MANIFEST_DIR").unwrap());
    let out = PathBuf::from(env::var("OUT_DIR").unwrap());
    let cc_var = format!("CC_{}", target.replace('-', "_"));
    let cc = env::var(&cc_var)
        .or_else(|_| env::var("CC"))
        .unwrap_or_else(|_| "cc".into());
    let windows = target.contains("windows");
    let lib = out.join(if windows { "hello_c.dll" } else { "libhello_c.so" });
    let mut cmd = Command::new(&cc);
    cmd.args(["-std=c99", "-O2", "-Wall", "-Wextra", "-Werror", "-pedantic", "-shared"]);
    if windows {
        cmd.args(["-static-libgcc", "-Wl,--no-insert-timestamp"]);
    } else {
        cmd.args(["-fPIC", "-fvisibility=hidden"]);
    }
    cmd.arg("-I")
        .arg(dir.join("../../include"))
        .arg(dir.join("hello.c"))
        .arg("-o")
        .arg(&lib);
    let status = cmd.status().unwrap_or_else(|e| panic!("running {cc}: {e}"));
    assert!(status.success(), "{cc} failed on hello.c");
    println!("cargo:rustc-env=BH_HELLO_C={}", lib.display());
    println!("cargo:rerun-if-changed=hello.c");
    println!("cargo:rerun-if-changed=../../include/bh_plugin.h");
    println!("cargo:rerun-if-env-changed={cc_var}");
    println!("cargo:rerun-if-env-changed=CC");
}
