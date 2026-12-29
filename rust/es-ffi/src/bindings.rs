//! The values that the components of the themes show. The objects that have them stay in C++.

use crate::text::{append_to_vec, sink, Append, Text};
use es_utils::bindings::{Binder, Kind, Objects, Property, Value, Word};
use std::borrow::Cow;
use std::ffi::c_void;
use std::ptr::null_mut;

/// An `IBindable`.
type Object = *mut c_void;

#[repr(u8)]
#[derive(Clone, Copy)]
#[allow(dead_code)] // C++ gives them
pub enum PropertyKind {
    None,
    Text,
    Path,
    Integer,
    Number,
    Bool,
    Object,
}

/// `EsBindingProperty` of `es_rust.h`.
#[repr(C)]
pub struct BoundProperty {
    kind: PropertyKind,
    is_true: bool,
    integer: i32,
    number: f64,
    object: Object,
}

#[repr(C)]
pub struct EsObjects {
    kind: unsafe extern "C" fn(Object, *mut c_void, Append),
    parent: unsafe extern "C" fn(Object) -> Object,
    property: unsafe extern "C" fn(Object, Text, *mut BoundProperty, *mut c_void, Append),
    word: unsafe extern "C" fn(u8, *mut c_void, Append),
    call: unsafe extern "C" fn(*mut c_void, Text, *const Text, usize, *mut c_void, Append) -> bool,
}

/// What C++ writes with an `Append`.
fn written(write: impl FnOnce(*mut c_void)) -> Vec<u8> {
    let mut out: Vec<u8> = Vec::new();
    write((&raw mut out).cast());
    out
}

// SAFETY of the calls: the objects come from C++, that keeps them until the end of the call
impl Objects for EsObjects {
    type Object = Object;

    fn kind(&self, object: Object) -> Vec<u8> {
        // SAFETY: see above
        written(|out| unsafe { (self.kind)(object, out, append_to_vec) })
    }

    fn parent(&self, object: Object) -> Option<Object> {
        // SAFETY: see above
        let parent = unsafe { (self.parent)(object) };
        (!parent.is_null()).then_some(parent)
    }

    fn property(&self, object: Object, name: &[u8]) -> Property<Object> {
        let mut found = BoundProperty {
            kind: PropertyKind::None,
            is_true: false,
            integer: 0,
            number: 0.0,
            object: null_mut(),
        };
        // SAFETY: see above
        let text = written(|out| unsafe {
            (self.property)(object, name.into(), &mut found, out, append_to_vec);
        });
        match found.kind {
            PropertyKind::Text => Property::Text(text),
            PropertyKind::Path => Property::Path(text),
            PropertyKind::Integer => Property::Integer(found.integer),
            PropertyKind::Number => Property::Number(found.number),
            PropertyKind::Bool => Property::Bool(found.is_true),
            PropertyKind::Object if !found.object.is_null() => Property::Object(found.object),
            PropertyKind::Object | PropertyKind::None => Property::None,
        }
    }

    fn word(&self, word: Word) -> Vec<u8> {
        // SAFETY: see above
        written(|out| unsafe { (self.word)(word as u8, out, append_to_vec) })
    }

    fn call(&self, name: &[u8], arguments: &[Cow<[u8]>]) -> Option<Vec<u8>> {
        let arguments: Vec<Text> = arguments.iter().map(|text| (&**text).into()).collect();
        let (items, count) = (arguments.as_ptr(), arguments.len());
        let mut found = false;
        // SAFETY: see above
        let result = written(|out| unsafe {
            found = (self.call)(null_mut(), name.into(), items, count, out, append_to_vec);
        });
        found.then_some(result)
    }
}

/// What the expressions see.
#[repr(C)]
pub struct EsBinder {
    objects: *const EsObjects,
    /// Null if nothing is shown.
    shown: Object,
    global: Object,
    settings: Object,
    fills_blanks: bool,
}

impl EsBinder {
    /// # Safety
    /// The objects are valid during `'a`.
    pub unsafe fn get<'a>(&self) -> Binder<'a, EsObjects> {
        Binder {
            // SAFETY: guaranteed by the caller
            objects: unsafe { &*self.objects },
            shown: (!self.shown.is_null()).then_some(self.shown),
            common: [self.global, self.settings],
            fills_blanks: self.fills_blanks,
        }
    }
}

#[repr(C)]
pub struct Bound {
    integer: i32,
    number: f64,
    is_true: bool,
}

/// The value of `property`: `kind` tells which part of the result has it, and 0 is for a text, that goes to
/// `out`. If the expression is wrong, `error` receives why, and the value comes from its text.
///
/// # Safety
/// All is valid, and the functions accept what goes with them.
#[no_mangle]
pub unsafe extern "C" fn es_binding_value(
    binder: &EsBinder,
    property: Text,
    kind: u8,
    text: Text,
    out: *mut c_void,
    error: *mut c_void,
    append: Append,
) -> Bound {
    let kind = match kind {
        0 => Kind::Text,
        1 => Kind::Integer,
        2 => Kind::Number,
        _ => Kind::Bool,
    };
    // SAFETY: guaranteed by the caller
    let (value, why) = unsafe { binder.get().value(property.get(), kind, text.get()) };
    if let Some(why) = why {
        // SAFETY: guaranteed by the caller
        unsafe { sink(error, append)(&why) };
    }
    let mut bound = Bound {
        integer: 0,
        number: 0.0,
        is_true: false,
    };
    match value {
        // SAFETY: guaranteed by the caller
        Value::Text(text) => unsafe { sink(out, append)(&text) },
        Value::Integer(integer) => bound.integer = integer,
        Value::Number(number) => bound.number = number,
        Value::Bool(is_true) => bound.is_true = is_true,
    }
    bound
}

/// # Safety
/// As `es_binding_value`.
#[no_mangle]
pub unsafe extern "C" fn es_binding_is_enabled(binder: &EsBinder, text: Text) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { binder.get().is_enabled(text.get()) }
}

/// The text of an expression. If it returns false, `out` receives why.
///
/// # Safety
/// As `es_binding_value`.
#[no_mangle]
pub unsafe extern "C" fn es_binding_text(
    binder: &EsBinder,
    text: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (result, mut out) = unsafe { (binder.get().text(text.get()), sink(out, append)) };
    let is_right = result.is_ok();
    out(&result.unwrap_or_else(|error| error));
    is_right
}
