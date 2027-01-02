//! The settings of ES.

use crate::text::{sink, Append, Text};
use es_utils::os::OsStrExt;
use es_utils::setting_values::{self, Kind};
use es_utils::settings::Value;
use std::ffi::{c_void, OsStr};
use std::io;
use std::path::Path;
use std::sync::{Arc, Mutex, MutexGuard, PoisonError, RwLock};

pub(crate) fn to_path(path: &[u8]) -> &Path {
    Path::new(OsStr::from_bytes(path))
}

/// The threads of ES share them.
#[derive(Clone)]
pub struct Settings(Arc<Mutex<setting_values::Settings>>);

/// Those of ES
static CURRENT: RwLock<Option<Settings>> = RwLock::new(None);

fn read<R>(kind: Kind, name: &[u8], read: impl FnOnce(&Value) -> R) -> Option<R> {
    let settings = CURRENT
        .read()
        .unwrap_or_else(PoisonError::into_inner)
        .clone();
    settings.and_then(|settings| settings.lock().get(kind, name).map(read))
}

/// False if it has no value
pub(crate) fn is_on(name: &[u8]) -> bool {
    read(Kind::Bool, name, |value| matches!(value, Value::Bool(true))).unwrap_or(false)
}

/// Empty if it has no value
pub(crate) fn text(name: &[u8]) -> Vec<u8> {
    let text = read(Kind::Text, name, |value| match value {
        Value::Text(text) => text.to_vec(),
        _ => Vec::new(),
    });
    text.unwrap_or_default()
}

/// Gives the settings to the rest of Rust.
#[no_mangle]
pub extern "C" fn es_settings_share(settings: &Settings) {
    let settings = Some(settings.clone());
    *CURRENT.write().unwrap_or_else(PoisonError::into_inner) = settings;
}

impl Settings {
    fn lock(&self) -> MutexGuard<'_, setting_values::Settings> {
        self.0.lock().unwrap_or_else(PoisonError::into_inner)
    }
}

#[derive(Clone, Copy)]
#[repr(u8)]
pub enum SettingKind {
    Bool,
    Int,
    Float,
    Text,
    None,
}

impl SettingKind {
    fn kind(self) -> Option<Kind> {
        match self {
            SettingKind::Bool => Some(Kind::Bool),
            SettingKind::Int => Some(Kind::Int),
            SettingKind::Float => Some(Kind::Float),
            SettingKind::Text => Some(Kind::Text),
            SettingKind::None => None,
        }
    }
}

/// `number` is the value, but for a text.
#[repr(C)]
pub struct Setting {
    name: Text,
    text: Text,
    number: f64,
    kind: SettingKind,
}

/// The first values, for the memory of the computer.
#[no_mangle]
pub extern "C" fn es_settings_new(memory: u64) -> Box<Settings> {
    let settings = setting_values::Settings::new(memory);
    Box::new(Settings(Arc::new(Mutex::new(settings))))
}

#[no_mangle]
pub extern "C" fn es_settings_free(settings: Option<Box<Settings>>) {
    drop(settings);
}

/// Puts the values of a file over those that are there. `changed` receives the names of the ones that are new.
/// False if the file is not right: `append` receives why.
///
/// # Safety
/// The path is valid, `changed` accepts `out`, and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_settings_load(
    settings: &Settings,
    file: Text,
    out: *mut c_void,
    changed: Append,
    error: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (path, mut changed, mut error) =
        unsafe { (file.get(), sink(out, changed), sink(error, append)) };
    let result = settings.lock().load(to_path(path));
    match &result {
        Ok(names) => names.iter().for_each(|name| changed(name)),
        Err(text) => error(text.as_bytes()),
    }
    result.is_ok()
}

#[repr(u8)]
pub enum Saved {
    Unchanged,
    Done,
    Failed,
}

impl From<io::Result<bool>> for Saved {
    fn from(result: io::Result<bool>) -> Self {
        match result {
            Ok(true) => Saved::Done,
            Ok(false) => Saved::Unchanged,
            Err(_) => Saved::Failed,
        }
    }
}

/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_settings_save(settings: &Settings, file: Text) -> Saved {
    // SAFETY: guaranteed by the caller
    let path = to_path(unsafe { file.get() });
    settings.lock().save(path).into()
}

/// Zero if it has no value of this kind.
///
/// # Safety
/// The name is valid.
#[no_mangle]
pub unsafe extern "C" fn es_settings_number(
    settings: &Settings,
    kind: SettingKind,
    name: Text,
) -> f64 {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    let settings = settings.lock();
    match kind.kind().and_then(|kind| settings.get(kind, name)) {
        Some(Value::Bool(value)) => f64::from(*value),
        Some(Value::Int(value)) => f64::from(*value),
        Some(Value::Float(value)) => f64::from(*value),
        Some(Value::Text(_)) | None => 0.0,
    }
}

/// # Safety
/// The name is valid, and `append` accepts `out`. It does not use the settings.
#[no_mangle]
pub unsafe extern "C" fn es_settings_text(
    settings: &Settings,
    name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (name, mut out) = unsafe { (name.get(), sink(out, append)) };
    if let Some(Value::Text(text)) = settings.lock().get(Kind::Text, name) {
        out(text);
    }
}

/// False if it had this value.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_settings_set(settings: &Settings, setting: &Setting) -> bool {
    // SAFETY: guaranteed by the caller
    let (name, text) = unsafe { (setting.name.get(), setting.text.get()) };
    let value = match setting.kind {
        SettingKind::Bool => Value::Bool(setting.number != 0.0),
        SettingKind::Int => Value::Int(setting.number as i32),
        SettingKind::Float => Value::Float(setting.number as f32),
        SettingKind::Text => Value::Text(text.into()),
        SettingKind::None => return false,
    };
    settings.lock().set(name, value)
}

/// # Safety
/// The name is valid.
#[no_mangle]
pub unsafe extern "C" fn es_settings_kind(settings: &Settings, name: Text) -> SettingKind {
    // SAFETY: guaranteed by the caller
    match settings.lock().kind(unsafe { name.get() }) {
        Some(Kind::Bool) => SettingKind::Bool,
        Some(Kind::Int) => SettingKind::Int,
        Some(Kind::Float) => SettingKind::Float,
        Some(Kind::Text) => SettingKind::Text,
        None => SettingKind::None,
    }
}

/// Gives the names of the texts, then the ones of the other kinds if they are wanted too.
///
/// # Safety
/// `append` accepts `out`. It does not use the settings.
#[no_mangle]
pub unsafe extern "C" fn es_settings_names(
    settings: &Settings,
    only_texts: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let out = unsafe { sink(out, append) };
    let settings = settings.lock();
    if only_texts {
        settings.texts().for_each(out);
    } else {
        settings.names().for_each(out);
    }
}
