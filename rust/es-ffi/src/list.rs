//! Lists of numbers and structures of C++.

/// A list of C++, borrowed for the time of the call.
#[repr(C)]
pub struct List<T> {
    items: *const T,
    count: usize,
}

impl<T> List<T> {
    /// # Safety
    /// The list has `count` items, valid during `'a`.
    pub unsafe fn get<'a>(&self) -> &'a [T] {
        if self.count == 0 {
            return &[];
        }
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(self.items, self.count) }
    }
}
