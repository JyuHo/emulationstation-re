//! The pictures on the screen: when they are read again, and the memory that they take.

use crate::pictures::{Area, LimitData, Pixels};
use es_utils::textures;

#[no_mangle]
pub extern "C" fn es_texture_bytes(size: Pixels, has_smaller_copies: bool) -> usize {
    textures::bytes(size.get(), has_smaller_copies)
}

#[no_mangle]
pub extern "C" fn es_texture_takes_limit(own: Area, limit: LimitData, new: LimitData) -> bool {
    textures::is_larger_limit(own.get(), limit.get(), new.get())
}

#[no_mangle]
pub extern "C" fn es_texture_has_enough_pixels(size: Pixels, own: Area, limit: LimitData) -> bool {
    textures::has_enough_pixels(size.get(), own.get(), limit.get())
}

#[no_mangle]
pub extern "C" fn es_texture_uses_limit(limit: LimitData, screen: Pixels) -> bool {
    textures::is_limit_used(limit.get(), screen.get())
}

#[no_mangle]
pub extern "C" fn es_texture_grow_drawing(size: Area, asked: Area, next: &mut Area) -> bool {
    let mut size_next = next.get();
    let grows = textures::grow_drawing(size.get(), asked.get(), &mut size_next);
    *next = size_next.into();
    grows
}

#[no_mangle]
pub extern "C" fn es_texture_grow_picture(
    size: Pixels,
    own: Area,
    asked: Area,
    screen: Pixels,
    limit: &mut LimitData,
) -> bool {
    let mut new = limit.get();
    let grows = textures::grow_picture(size.get(), own.get(), asked.get(), screen.get(), &mut new);
    *limit = new.into();
    grows
}
