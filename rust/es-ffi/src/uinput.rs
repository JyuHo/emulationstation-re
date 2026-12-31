//! The virtual keyboard that sends the state shortcuts.

use es_utils::uinput::{self, Step};

/// `EsUinputStep` of `es_rust.h`.
#[repr(C)]
pub struct UinputStep {
    code: i32,
    value: i32,
    delay_us: u32,
}

impl From<Step> for UinputStep {
    fn from(step: Step) -> Self {
        UinputStep {
            code: step.code,
            value: step.value,
            delay_us: step.delay_us,
        }
    }
}

/// Writes the keys that the virtual keyboard declares, up to `capacity`. Returns how many there are.
///
/// # Safety
/// `out` points to `capacity` numbers.
#[no_mangle]
pub unsafe extern "C" fn es_uinput_key_bits(out: *mut i32, capacity: usize) -> usize {
    let keys = uinput::key_bits();
    let count = keys.len().min(capacity);
    if count > 0 {
        // SAFETY: guaranteed by the caller
        unsafe { std::ptr::copy_nonoverlapping(keys.as_ptr(), out, count) };
    }
    keys.len()
}

/// Gives the events that press and release a key with an optional modifier.
///
/// # Safety
/// `out` points to `capacity` steps.
#[no_mangle]
pub unsafe extern "C" fn es_uinput_press_steps(
    code: i32,
    modifier: i32,
    out: *mut UinputStep,
    capacity: usize,
) -> usize {
    let steps = uinput::press_steps(code, modifier);
    let count = steps.len().min(capacity);
    for (place, step) in steps.into_iter().take(count).enumerate() {
        // SAFETY: guaranteed by the caller
        unsafe { out.add(place).write(step.into()) };
    }
    count
}
