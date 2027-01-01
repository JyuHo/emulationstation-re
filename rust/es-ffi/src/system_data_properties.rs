//! The properties of systems.

use crate::text::{append_to_vec, sink, Append, Text};
use es_utils::system_data_properties::{self, CountNumber, CountText, Flag, Property, ThemeLogo};
use std::ffi::c_void;

const LOGO_NONE: u8 = 0;
const LOGO_PATH: u8 = 2;

const KIND_STRING: u8 = 0;
const KIND_PATH: u8 = 1;
const KIND_INT: u8 = 2;
const KIND_FLOAT: u8 = 3;
const KIND_BOOL: u8 = 4;
const KIND_BINDABLE: u8 = 5;
const KIND_NULL: u8 = 6;

/// `EsSystemPropertiesHost` of `es_rust_system_data_properties.h`.
#[repr(C)]
pub struct Host {
    context: *mut c_void,
    name: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    full_name: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    manufacturer: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    theme_folder: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    release_year: unsafe extern "C" fn(*mut c_void, *mut c_void) -> i32,
    hardware_type: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    launch_command: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    group: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    flag: unsafe extern "C" fn(*mut c_void, *mut c_void, u8) -> bool,
    bool_setting: unsafe extern "C" fn(*mut c_void, *mut c_void, Text) -> bool,
    show_flags: unsafe extern "C" fn(*mut c_void, *mut c_void) -> i32,
    theme_logo: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append) -> u8,
    filter_index: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    filter_filtered: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    filter_label: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    is_collections_bundle: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    root_child_count: unsafe extern "C" fn(*mut c_void, *mut c_void) -> i32,
    group_child_count: unsafe extern "C" fn(*mut c_void, *mut c_void) -> usize,
    game_count_info: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    count_info_number: unsafe extern "C" fn(*mut c_void, *mut c_void, u8) -> i32,
    count_info_play_time: unsafe extern "C" fn(*mut c_void, *mut c_void) -> i64,
    count_info_text: unsafe extern "C" fn(*mut c_void, *mut c_void, u8, *mut c_void, Append),
    to_time: unsafe extern "C" fn(*mut c_void, Text) -> i64,
    format_local_date: unsafe extern "C" fn(*mut c_void, i64, *mut c_void, Append),
    system_bindable: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    random_bindable: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
}

type TextCallback = unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append);
type IndexedTextCallback = unsafe extern "C" fn(*mut c_void, *mut c_void, u8, *mut c_void, Append);

fn collect_text(callback: TextCallback, context: *mut c_void, handle: *mut c_void) -> Vec<u8> {
    let mut out = Vec::new();
    // SAFETY: the callback appends a text to `out` before it returns, and does not keep it.
    unsafe {
        callback(context, handle, (&raw mut out).cast(), append_to_vec);
    }
    out
}

fn collect_indexed_text(
    callback: IndexedTextCallback,
    context: *mut c_void,
    handle: *mut c_void,
    index: u8,
) -> Vec<u8> {
    let mut out = Vec::new();
    // SAFETY: the callback appends a text to `out` before it returns, and does not keep it.
    unsafe {
        callback(context, handle, index, (&raw mut out).cast(), append_to_vec);
    }
    out
}

struct Callbacks<'a> {
    host: &'a Host,
}

// SAFETY of the calls: every callback only uses its handles during the call, copies the text into its
// output during the call, and the text that is passed to it is valid during the call.
impl system_data_properties::Host for Callbacks<'_> {
    type Node = *mut c_void;
    type Bindable = *mut c_void;
    type Filter = *mut c_void;
    type CountInfo = *mut c_void;

    fn name(&self, system: Self::Node) -> Vec<u8> {
        collect_text(self.host.name, self.host.context, system)
    }

    fn full_name(&self, system: Self::Node) -> Vec<u8> {
        collect_text(self.host.full_name, self.host.context, system)
    }

    fn manufacturer(&self, system: Self::Node) -> Vec<u8> {
        collect_text(self.host.manufacturer, self.host.context, system)
    }

    fn theme_folder(&self, system: Self::Node) -> Vec<u8> {
        collect_text(self.host.theme_folder, self.host.context, system)
    }

    fn release_year(&self, system: Self::Node) -> i32 {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.release_year)(self.host.context, system) }
    }

    fn hardware_type(&self, system: Self::Node) -> Vec<u8> {
        collect_text(self.host.hardware_type, self.host.context, system)
    }

    fn launch_command(&self, system: Self::Node) -> Vec<u8> {
        collect_text(self.host.launch_command, self.host.context, system)
    }

    fn group(&self, system: Self::Node) -> Vec<u8> {
        collect_text(self.host.group, self.host.context, system)
    }

    fn flag(&self, system: Self::Node, flag: Flag) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.flag)(self.host.context, system, flag as u8) }
    }

    fn bool_setting(&self, system: Self::Node, name: &[u8]) -> bool {
        // SAFETY: `name` is valid during the call
        unsafe { (self.host.bool_setting)(self.host.context, system, name.into()) }
    }

    fn show_flags(&self, system: Self::Node) -> i32 {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.show_flags)(self.host.context, system) }
    }

    fn theme_logo(&self, system: Self::Node) -> ThemeLogo {
        let mut out = Vec::new();
        // SAFETY: the callback appends a path to `out` before it returns, and does not keep it.
        let state = unsafe {
            (self.host.theme_logo)(
                self.host.context,
                system,
                (&raw mut out).cast(),
                append_to_vec,
            )
        };
        match state {
            x if x == LOGO_NONE => ThemeLogo::NoTheme,
            x if x == LOGO_PATH => ThemeLogo::Path(out),
            _ => ThemeLogo::NoLogo,
        }
    }

    fn filter_index(&self, system: Self::Node) -> Option<Self::Filter> {
        // SAFETY: guaranteed by the host
        let index = unsafe { (self.host.filter_index)(self.host.context, system) };
        Some(index).filter(|index| !index.is_null())
    }

    fn filter_filtered(&self, index: Self::Filter) -> bool {
        // SAFETY: `index` is one of the handles of the host
        unsafe { (self.host.filter_filtered)(self.host.context, index) }
    }

    fn filter_label(&self, index: Self::Filter) -> Vec<u8> {
        collect_text(self.host.filter_label, self.host.context, index)
    }

    fn is_collections_bundle(&self, system: Self::Node) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.is_collections_bundle)(self.host.context, system) }
    }

    fn root_child_count(&self, system: Self::Node) -> i32 {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.root_child_count)(self.host.context, system) }
    }

    fn group_child_count(&self, system: Self::Node) -> usize {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.group_child_count)(self.host.context, system) }
    }

    fn game_count_info(&self, system: Self::Node) -> Option<Self::CountInfo> {
        // SAFETY: guaranteed by the host
        let info = unsafe { (self.host.game_count_info)(self.host.context, system) };
        Some(info).filter(|info| !info.is_null())
    }

    fn count_info_number(&self, info: Self::CountInfo, field: CountNumber) -> i32 {
        // SAFETY: `info` is one of the handles of the host
        unsafe { (self.host.count_info_number)(self.host.context, info, field as u8) }
    }

    fn count_info_play_time(&self, info: Self::CountInfo) -> i64 {
        // SAFETY: `info` is one of the handles of the host
        unsafe { (self.host.count_info_play_time)(self.host.context, info) }
    }

    fn count_info_text(&self, info: Self::CountInfo, field: CountText) -> Vec<u8> {
        collect_indexed_text(
            self.host.count_info_text,
            self.host.context,
            info,
            field as u8,
        )
    }

    fn to_time(&self, text: &[u8]) -> i64 {
        // SAFETY: `text` is valid during the call
        unsafe { (self.host.to_time)(self.host.context, text.into()) }
    }

    fn format_local_date(&self, time: i64) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: `out` is valid during the call, and the callback appends to it
        unsafe {
            (self.host.format_local_date)(
                self.host.context,
                time,
                (&raw mut out).cast(),
                append_to_vec,
            );
        }
        out
    }

    fn system_bindable(&self, system: Self::Node) -> Option<Self::Bindable> {
        // SAFETY: guaranteed by the host
        let bindable = unsafe { (self.host.system_bindable)(self.host.context, system) };
        Some(bindable).filter(|bindable| !bindable.is_null())
    }

    fn random_bindable(&self, system: Self::Node) -> Option<Self::Bindable> {
        // SAFETY: guaranteed by the host
        let bindable = unsafe { (self.host.random_bindable)(self.host.context, system) };
        Some(bindable).filter(|bindable| !bindable.is_null())
    }
}

/// `EsSystemProperty` of `es_rust_system_data_properties.h`.
#[repr(C)]
pub struct SystemProperty {
    kind: u8,
    integer: i32,
    number: f64,
    boolean: bool,
    bindable: *mut c_void,
}

/// The value of a property. Texts and paths are given to `append`.
///
/// # Safety
/// The texts of `host` are valid, `system` is one of its handles, `name` is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_system_property(
    host: &Host,
    system: *mut c_void,
    name: Text,
    out: *mut c_void,
    append: Append,
) -> SystemProperty {
    // SAFETY: the text of `name` is valid during the call.
    let name = unsafe { name.get() };
    let callbacks = Callbacks { host };
    let value = system_data_properties::property(&callbacks, system, name);
    let mut result = SystemProperty {
        kind: KIND_NULL,
        integer: 0,
        number: 0.0,
        boolean: false,
        bindable: std::ptr::null_mut(),
    };
    match value {
        Property::String(text) => {
            result.kind = KIND_STRING;
            // SAFETY: `append` copies the text into `out` during the call.
            unsafe { sink(out, append)(&text) };
        }
        Property::Path(path) => {
            result.kind = KIND_PATH;
            // SAFETY: `append` copies the path into `out` during the call.
            unsafe { sink(out, append)(&path) };
        }
        Property::Int(integer) => {
            result.kind = KIND_INT;
            result.integer = integer;
        }
        Property::Float(number) => {
            result.kind = KIND_FLOAT;
            result.number = number;
        }
        Property::Bool(boolean) => {
            result.kind = KIND_BOOL;
            result.boolean = boolean;
        }
        Property::Bindable(bindable) => {
            result.kind = KIND_BINDABLE;
            if let Some(bindable) = bindable {
                result.bindable = bindable;
            }
        }
        Property::Null => {}
    }
    result
}

/// Gives the names of the property table one by one.
///
/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_system_property_names(out: *mut c_void, add: Append) {
    // SAFETY: `add` copies each name into `out` during the call.
    let mut add = unsafe { sink(out, add) };
    for name in system_data_properties::property_names() {
        add(name);
    }
}
