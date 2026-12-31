//! JNI bridge for RelightPrep.java <-> librelight.so

use relight::{decode_png_rgb, process_atlas_to_wrl, RecipeParams};
use std::ffi::CStr;
use std::fs;
use std::os::raw::{c_char, c_int};
use std::path::Path;

#[no_mangle]
pub extern "C" fn relight_core_version() -> c_int {
    1
}

#[no_mangle]
pub extern "C" fn relight_prep_atlas(
    atlas_path: *const c_char,
    _recipes_dir: *const c_char,
    out_dir: *const c_char,
) -> c_int {
    if atlas_path.is_null() || out_dir.is_null() {
        return -1;
    }
    let atlas_str = unsafe { CStr::from_ptr(atlas_path) }.to_str().unwrap_or("");
    let out_str = unsafe { CStr::from_ptr(out_dir) }.to_str().unwrap_or("");
    if atlas_str.is_empty() || out_str.is_empty() {
        return -2;
    }

    let png_bytes = match fs::read(atlas_str) {
        Ok(b) => b,
        Err(_) => return -3,
    };
    let (rgb, w, h) = match decode_png_rgb(&png_bytes) {
        Ok(v) => v,
        Err(_) => return -4,
    };

    let wrl_bytes = process_atlas_to_wrl(&rgb, w, h, &[], RecipeParams::default(), 1);
    let stem = Path::new(atlas_str)
        .file_stem()
        .and_then(|s| s.to_str())
        .unwrap_or("atlas");
    let tmp_path = Path::new(out_str).join(format!("{}.wrl.tmp", stem));
    let final_path = Path::new(out_str).join(format!("{}.wrl", stem));

    if fs::write(&tmp_path, &wrl_bytes).is_err() {
        return -5;
    }
    if fs::rename(&tmp_path, &final_path).is_err() {
        return -6;
    }
    0
}
