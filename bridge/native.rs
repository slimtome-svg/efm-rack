// Build both native dependencies into one archive so the plug-in links one Rust runtime.
include!("src/lib.rs");
pub use wasmtime_c_api::*;
