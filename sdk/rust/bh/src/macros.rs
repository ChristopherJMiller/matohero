//! `export_plugin!` and `plugin_entry!`.

/// Exports a plugin: the one symbol a plugin library has, `bh_plugin_entry`.
///
/// ```ignore
/// bh::export_plugin!(Hello, id = "hello");
/// ```
///
/// `id` must be `[a-z0-9_-]+` and equal the manifest's id; the version is the crate's
/// (`CARGO_PKG_VERSION`). The init and shutdown it generates catch panics, check the host's ABI version
/// and keep the plugin's state.
#[macro_export]
macro_rules! export_plugin {
    ($ty:ty, id = $id:literal $(,)?) => {
        $crate::plugin_entry!(fn __bh_plugin_entry, $ty, id = $id);

        /// The plugin's entry point (bh_plugin.h).
        #[unsafe(no_mangle)]
        pub extern "C" fn bh_plugin_entry() -> *const $crate::sys::bh_plugin_desc {
            __bh_plugin_entry()
        }
    };
}

/// Defines a plugin's entry function under another name, without exporting it. `export_plugin!` uses
/// it; tests use it to load several plugins into one process.
///
/// ```ignore
/// bh::plugin_entry!(pub fn hello_entry, Hello, id = "hello");
/// ```
#[macro_export]
macro_rules! plugin_entry {
    ($vis:vis fn $name:ident, $ty:ty, id = $id:literal $(,)?) => {
        $vis extern "C" fn $name() -> *const $crate::sys::bh_plugin_desc {
            const _: () = ::core::assert!($crate::__rt::valid_id($id), "a plugin id is [a-z0-9_-]+");
            static SLOT: $crate::__rt::Slot = $crate::__rt::Slot::new();
            unsafe extern "C" fn init(host: *mut $crate::sys::bh_host, core: *const $crate::sys::bh_core) -> i32 {
                // SAFETY: the host calls init with its own host and core pointers.
                unsafe { $crate::__rt::init::<$ty>(&SLOT, $id, host, core) }
            }
            unsafe extern "C" fn shutdown(host: *mut $crate::sys::bh_host) {
                // SAFETY: the host calls shutdown once, after init succeeded.
                unsafe { $crate::__rt::shutdown::<$ty>(&SLOT, host) }
            }
            static DESC: $crate::__rt::Desc = $crate::__rt::Desc::new(
                ::core::concat!($id, "\0"),
                ::core::concat!(::core::env!("CARGO_PKG_VERSION"), "\0"),
                init,
                shutdown,
            );
            DESC.as_ptr()
        }
    };
}
