//! Nothing here: `build.rs` compiles `hello.c` into a plugin library for the target being built, and
//! `tests/load.rs` loads it into the mock host. The library's path is `env!("BH_HELLO_C")`.
