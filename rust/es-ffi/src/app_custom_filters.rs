//! Residual rules of es-app: custom features, filters, metadata import, random playlist, language parser,
//! emulator rules, content files, battery updates and launch emulator selection.

use crate::network_thread::PadView;
use crate::text::{append_to_vec, sink, Append, Text, Texts};
use es_utils::custom_features;
use es_utils::disc_files;
use es_utils::emulator_choice::{self, ExtensionCore, ExtensionEmulator};
use es_utils::emulator_features::{Choice, Feature};
use es_utils::game_filters::{self, Filters};
use es_utils::game_launcher::{self, SaveStateInput};
use es_utils::language;
use es_utils::metadata::{self, Id, Metadata};
use es_utils::network_thread;
use es_utils::platforms;
use es_utils::random_playlist::{self, Kind};
use std::ffi::c_void;

/// `EsCustomFeatureSettingsHost` of `es_rust_app_custom_filters.h`.
#[repr(C)]
pub struct FeatureSettingsHost {
    context: *mut c_void,
    get: unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append),
}

fn setting_text(host: &FeatureSettingsHost, key: &[u8]) -> Vec<u8> {
    let mut out = Vec::new();
    // SAFETY: the host is valid during the call and appends its value to `out` before returning.
    unsafe {
        (host.get)(
            host.context,
            key.into(),
            (&raw mut out).cast(),
            append_to_vec,
        )
    };
    out
}

/// # Safety
/// The text is valid, and the settings host accepts its context.
#[no_mangle]
pub unsafe extern "C" fn es_custom_feature_available(
    required_setting: Text,
    settings: &FeatureSettingsHost,
) -> bool {
    // SAFETY: guaranteed by the caller
    let required_setting = unsafe { required_setting.get() };
    let feature = Feature {
        required_setting: required_setting.into(),
        ..Feature::default()
    };
    custom_features::is_available(&feature, |key| setting_text(settings, key))
}

/// `EsCustomFeatureChoiceView` of `es_rust_app_custom_filters.h`.
#[repr(C)]
pub struct FeatureChoiceView {
    name: Text,
    value: Text,
}

type ChoiceAdd = unsafe extern "C" fn(*mut c_void, Text, Text);

/// # Safety
/// The texts and the choices list are valid, the settings host accepts its context, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_custom_feature_choices(
    required_setting: Text,
    choices: *const FeatureChoiceView,
    count: usize,
    settings: &FeatureSettingsHost,
    out: *mut c_void,
    add: ChoiceAdd,
) {
    let choices = if count == 0 {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(choices, count) }
    };
    let feature = Feature {
        // SAFETY: guaranteed by the caller
        required_setting: unsafe { required_setting.get() }.into(),
        choices: choices
            .iter()
            .map(|choice| Choice {
                // SAFETY: guaranteed by the caller
                name: unsafe { choice.name.get() }.into(),
                // SAFETY: guaranteed by the caller
                value: unsafe { choice.value.get() }.into(),
            })
            .collect(),
        ..Feature::default()
    };
    for choice in custom_features::available_choices(&feature, |key| setting_text(settings, key)) {
        // SAFETY: `add` copies the texts during the call.
        unsafe {
            add(
                out,
                choice.name.as_slice().into(),
                choice.value.as_slice().into(),
            )
        };
    }
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_custom_features_has(values: Texts, name: Text, global: bool) -> bool {
    // SAFETY: guaranteed by the caller
    let values = unsafe { values.get() };
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    custom_features::has(values.iter().copied(), name, global)
}

/// # Safety
/// `orders` has `count` entries and `places` has room for `count` entries.
#[no_mangle]
pub unsafe extern "C" fn es_custom_features_sorted_places(
    orders: *const i32,
    count: usize,
    places: *mut usize,
) {
    if count == 0 || orders.is_null() || places.is_null() {
        return;
    }
    // SAFETY: guaranteed by the caller
    let orders = unsafe { std::slice::from_raw_parts(orders, count) };
    let sorted = custom_features::sorted_places(orders);
    // SAFETY: guaranteed by the caller
    let places = unsafe { std::slice::from_raw_parts_mut(places, count) };
    places.copy_from_slice(&sorted);
}

/// `EsFilterDisplayDecl` of `es_rust_app_custom_filters.h`.
#[repr(C)]
pub struct FilterDisplayDecl {
    filter: i32,
    label: Text,
}

type GenreName = unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append) -> bool;

/// # Safety
/// The filter, the texts and the declarations are valid, and all callbacks accept their context.
#[no_mangle]
pub unsafe extern "C" fn es_filters_display_label(
    filters: &Filters,
    include_text: bool,
    search_label: Text,
    decls: *const FilterDisplayDecl,
    decl_count: usize,
    context: *mut c_void,
    genre_name: GenreName,
    out: *mut c_void,
    append: Append,
) {
    let decls = if decl_count == 0 {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(decls, decl_count) }
    };
    let list: Vec<(i32, &[u8])> = decls
        .iter()
        .map(|decl| {
            (
                decl.filter,
                // SAFETY: guaranteed by the caller; the labels are valid during the call
                unsafe { decl.label.get() },
            )
        })
        .collect();
    let result = game_filters::display_label(
        filters,
        include_text,
        // SAFETY: guaranteed by the caller
        unsafe { search_label.get() },
        list,
        |id| {
            let mut name = Vec::new();
            // SAFETY: the callback appends a text to `name` when the genre is known, before returning.
            let known =
                unsafe { genre_name(context, id.into(), (&raw mut name).cast(), append_to_vec) };
            known.then_some(name)
        },
    );
    // SAFETY: `append` copies the result into `out` during the call.
    unsafe { sink(out, append)(&result) };
}

/// `EsFilterUiModeHost` of `es_rust_app_custom_filters.h`.
#[repr(C)]
pub struct FilterUiModeHost {
    context: *mut c_void,
    force_disable_filters: unsafe extern "C" fn(*mut c_void) -> bool,
    is_kid: unsafe extern "C" fn(*mut c_void) -> bool,
}

/// # Safety
/// The filter and the host callbacks are valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_filters_apply_ui_mode(
    filters: &mut Filters,
    host: &FilterUiModeHost,
) -> bool {
    game_filters::apply_ui_mode_filters(
        filters,
        || {
            // SAFETY: guaranteed by the caller
            unsafe { (host.force_disable_filters)(host.context) }
        },
        || {
            // SAFETY: guaranteed by the caller
            unsafe { (host.is_kid)(host.context) }
        },
    )
}

/// `EsScraperSettingsHost` of `es_rust_app_custom_filters.h`.
#[repr(C)]
pub struct ScraperSettingsHost {
    context: *mut c_void,
    string: unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append),
    boolean: unsafe extern "C" fn(*mut c_void, Text) -> bool,
}

struct Settings<'a>(&'a ScraperSettingsHost);

impl metadata::ScraperSettings for Settings<'_> {
    fn string(&self, key: &[u8]) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: the host is valid and appends a text to `out` before returning.
        unsafe {
            (self.0.string)(
                self.0.context,
                key.into(),
                (&raw mut out).cast(),
                append_to_vec,
            )
        };
        out
    }

    fn boolean(&self, key: &[u8]) -> bool {
        // SAFETY: the host is valid during the call.
        unsafe { (self.0.boolean)(self.0.context, key.into()) }
    }
}

/// # Safety
/// The settings host accepts its context.
#[no_mangle]
pub unsafe extern "C" fn es_metadata_skipped_scraped_medias(settings: &ScraperSettingsHost) -> u64 {
    metadata::skipped_scraped_medias(&Settings(settings))
}

/// # Safety
/// The fields pointer and the text are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_metadata_genre_with_fallback(
    fields: Option<&Metadata>,
    resolved: Text,
    out: *mut c_void,
    append: Append,
) {
    let empty = Metadata::default();
    let metadata = fields.unwrap_or(&empty);
    // SAFETY: guaranteed by the caller
    let resolved = unsafe { resolved.get() };
    let result = metadata::genre_with_fallback(metadata, resolved);
    // SAFETY: `append` copies the result during the call.
    unsafe { sink(out, append)(&result) };
}

type SortNameAdd = unsafe extern "C" fn(*mut c_void, *mut c_void, Append);

/// # Safety
/// The fields pointer is null or valid, `name` accepts `context`, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_metadata_sort_name(
    fields: Option<&Metadata>,
    context: *mut c_void,
    name: SortNameAdd,
    out: *mut c_void,
    append: Append,
) {
    let stored = fields.map_or_else(Vec::new, |metadata| metadata.get(Id::SortName).to_vec());
    if stored.is_empty() {
        // SAFETY: the callback appends the name to `out` before returning.
        unsafe { name(context, out, append) };
    } else {
        // SAFETY: `append` copies the result during the call.
        unsafe { sink(out, append)(&stored) };
    }
}

/// `EsRandomPlaylistMediaHost` of `es_rust_app_custom_filters.h`.
#[repr(C)]
pub struct RandomPlaylistMediaHost {
    context: *mut c_void,
    file_count: unsafe extern "C" fn(*mut c_void) -> usize,
    media: unsafe extern "C" fn(*mut c_void, usize, u8, *mut c_void, Append),
}

/// # Safety
/// The media host accepts its context, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_random_playlist_paths(
    kind: u8,
    host: &RandomPlaylistMediaHost,
    out: *mut c_void,
    add: Append,
) {
    // SAFETY: guaranteed by the caller
    let count = unsafe { (host.file_count)(host.context) };
    let found = random_playlist::paths(Kind::from_number(kind), count, |file, kind| {
        let mut path = Vec::new();
        // SAFETY: the callback appends a text to `path` before returning.
        unsafe {
            (host.media)(
                host.context,
                file,
                kind as u8,
                (&raw mut path).cast(),
                append_to_vec,
            )
        };
        path
    });
    // SAFETY: `add` copies each path during the call.
    let mut add = unsafe { sink(out, add) };
    for path in found {
        add(&path);
    }
}

/// # Safety
/// The paths are valid, and `exists` accepts `context` and a text valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_random_playlist_choose(
    paths: Texts,
    index: i32,
    context: *mut c_void,
    exists: unsafe extern "C" fn(*mut c_void, Text) -> bool,
) -> i32 {
    // SAFETY: guaranteed by the caller
    let paths = unsafe { paths.get() };
    let found = random_playlist::choose(&paths, index, |path| {
        // SAFETY: the callback accepts any valid text during the call.
        unsafe { exists(context, path.into()) }
    });
    found
        .and_then(|place| i32::try_from(place).ok())
        .unwrap_or(-1)
}

type RealNameAdd = unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append);

/// # Safety
/// The text is valid, `realName` accepts `context`, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_language_prepare_name(
    rom: Text,
    image_viewer: bool,
    arcade_or_neogeo: bool,
    context: *mut c_void,
    real_name: RealNameAdd,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let rom = unsafe { rom.get() };
    let lookup = |stem: &[u8]| {
        let mut value = Vec::new();
        // SAFETY: the callback appends a text to `value` before returning.
        unsafe { real_name(context, stem.into(), (&raw mut value).cast(), append_to_vec) };
        value
    };
    match language::prepare_name(rom, image_viewer, arcade_or_neogeo, lookup) {
        Some(name) => {
            // SAFETY: `append` copies the name during the call.
            unsafe { sink(out, append)(&name) };
            true
        }
        None => false,
    }
}

/// # Safety
/// The metadata pointer is null or valid.
#[no_mangle]
pub unsafe extern "C" fn es_language_should_detect(
    overwrite: bool,
    fields: Option<&Metadata>,
    is_collection: bool,
    is_folder: bool,
) -> bool {
    let empty = Metadata::default();
    let metadata = fields.unwrap_or(&empty);
    language::should_detect_language(overwrite, metadata, is_collection, is_folder)
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_command_has_netplay(command: Text) -> bool {
    // SAFETY: guaranteed by the caller
    emulator_choice::command_has_netplay(unsafe { command.get() })
}

/// # Safety
/// `cores_per_emulator` has `count` entries.
#[no_mangle]
pub unsafe extern "C" fn es_emulators_has_selection(
    is_collection: bool,
    ignores_platform: bool,
    cores_per_emulator: *const usize,
    count: usize,
) -> bool {
    let cores = if count == 0 || cores_per_emulator.is_null() {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(cores_per_emulator, count) }
    };
    emulator_choice::has_emulator_selection(is_collection, ignores_platform, cores)
}

/// `EsAppCoreExtensions` of `es_rust_app_custom_filters.h`.
#[repr(C)]
pub struct AppCoreExtensions {
    name: Text,
    incompatible: Texts,
}

/// `EsAppEmulatorExtensions` of `es_rust_app_custom_filters.h`.
#[repr(C)]
pub struct AppEmulatorExtensions {
    name: Text,
    incompatible: Texts,
    cores: *const AppCoreExtensions,
    core_count: usize,
}

/// # Safety
/// The texts and lists are valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_game_extension_compatible(
    path: Text,
    emulator: Text,
    core: Text,
    emulators: *const AppEmulatorExtensions,
    count: usize,
) -> bool {
    let emulators = if count == 0 || emulators.is_null() {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(emulators, count) }
    };
    let mut owned: Vec<ExtensionEmulator<'_>> = Vec::with_capacity(emulators.len());
    for item in emulators {
        let cores = if item.core_count == 0 || item.cores.is_null() {
            &[][..]
        } else {
            // SAFETY: guaranteed by the caller
            unsafe { std::slice::from_raw_parts(item.cores, item.core_count) }
        };
        let cores = cores
            .iter()
            .map(|core| ExtensionCore {
                // SAFETY: guaranteed by the caller
                name: unsafe { core.name.get() },
                // SAFETY: guaranteed by the caller
                incompatible: unsafe { core.incompatible.get() },
            })
            .collect();
        owned.push(ExtensionEmulator {
            // SAFETY: guaranteed by the caller
            name: unsafe { item.name.get() },
            // SAFETY: guaranteed by the caller
            incompatible: unsafe { item.incompatible.get() },
            cores,
        });
    }
    // SAFETY: guaranteed by the caller
    let (path, emulator, core) = unsafe { (path.get(), emulator.get(), core.get()) };
    emulator_choice::is_extension_compatible(path, emulator, core, &owned)
}

/// # Safety
/// `platforms` has `count` entries.
#[no_mangle]
pub unsafe extern "C" fn es_platforms_extract_hashes(platforms: *const u32, count: usize) -> bool {
    let platforms = if count == 0 || platforms.is_null() {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(platforms, count) }
    };
    platforms::extracts_hashes_from_archives(platforms)
}

/// # Safety
/// The path and extensions are valid.
#[no_mangle]
pub unsafe extern "C" fn es_file_has_content_files(
    path: Text,
    is_source: bool,
    extensions: Texts,
) -> bool {
    // SAFETY: guaranteed by the caller
    let path = unsafe { path.get() };
    // SAFETY: guaranteed by the caller
    let extensions = unsafe { extensions.get() };
    disc_files::has_content_files(path, is_source, &extensions)
}

/// # Safety
/// The pad arrays are valid: `oldPads` has `oldCount` entries and `newPads` has `newCount` writable entries.
#[no_mangle]
pub unsafe extern "C" fn es_network_pads_update(
    old_pads: *const PadView,
    old_count: usize,
    new_pads: *mut PadView,
    new_count: usize,
) -> bool {
    let old_views = if old_count == 0 || old_pads.is_null() {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(old_pads, old_count) }
    };
    let new_views = if new_count == 0 || new_pads.is_null() {
        &mut [][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts_mut(new_pads, new_count) }
    };
    let old: Vec<_> = old_views
        .iter()
        // SAFETY: the texts are valid during the call
        .map(|view| unsafe { view.read() })
        .collect();
    let mut new: Vec<_> = new_views
        .iter()
        // SAFETY: the texts are valid during the call
        .map(|view| unsafe { view.read() })
        .collect();
    let changed = network_thread::update_pads(&old, &mut new);
    for (view, pad) in new_views.iter_mut().zip(&new) {
        view.battery = pad.battery;
    }
    changed
}

/// `EsGameSaveStateInput` of `es_rust_app_custom_filters.h`.
#[repr(C)]
pub struct SaveStateInputView {
    has_info: bool,
    is_slot_valid: bool,
    emulator: Text,
    core: Text,
    active_context: *mut c_void,
    is_active: unsafe extern "C" fn(*mut c_void) -> bool,
}

type CorePairAdd = unsafe extern "C" fn(*mut c_void, Text, Text);

/// `EsGameNetplayInput` of `es_rust_app_custom_filters.h`.
#[repr(C)]
pub struct NetplayInputView {
    is_client: bool,
    requested_core: Text,
    core_context: *mut c_void,
    each_core: unsafe extern "C" fn(*mut c_void, *mut c_void, CorePairAdd),
}

/// `EsSelectedEmulator` of `es_rust_app_custom_filters.h`.
#[repr(C)]
pub struct SelectedEmulator {
    emulator: Text,
    core: Text,
}

unsafe extern "C" fn collect_core_pair(out: *mut c_void, emulator: Text, core: Text) {
    // SAFETY: `out` points to the vector of pairs of es_game_select_emulator during the call.
    unsafe { (*out.cast::<Vec<(Text, Text)>>()).push((emulator, core)) };
}

/// # Safety
/// All texts and the two inputs are valid, and their callbacks accept their context.
#[no_mangle]
pub unsafe extern "C" fn es_game_select_emulator(
    game_emulator: Text,
    game_core: Text,
    has_challenge: bool,
    challenge_core: Text,
    has_versus: bool,
    versus_flycast: bool,
    versus_core: Text,
    save_state: &SaveStateInputView,
    netplay: &NetplayInputView,
) -> SelectedEmulator {
    // SAFETY: guaranteed by the caller
    let game_emulator = unsafe { game_emulator.get() };
    // SAFETY: guaranteed by the caller
    let game_core = unsafe { game_core.get() };
    let challenge_core = if has_challenge {
        // SAFETY: guaranteed by the caller
        Some(unsafe { challenge_core.get() })
    } else {
        None
    };
    let versus_core = if has_versus {
        // SAFETY: guaranteed by the caller
        unsafe { versus_core.get() }
    } else {
        b""
    };
    let versus = has_versus.then_some((versus_flycast, versus_core));
    let state = SaveStateInput {
        has_info: save_state.has_info,
        is_slot_valid: save_state.is_slot_valid,
        // SAFETY: guaranteed by the caller
        emulator: unsafe { save_state.emulator.get() },
        // SAFETY: guaranteed by the caller
        core: unsafe { save_state.core.get() },
    };
    // SAFETY: guaranteed by the caller
    let requested_core = unsafe { netplay.requested_core.get() };
    let selection = game_launcher::select_emulator(
        game_emulator,
        game_core,
        challenge_core,
        versus,
        state,
        || {
            // SAFETY: guaranteed by the caller
            unsafe { (save_state.is_active)(save_state.active_context) }
        },
        netplay.is_client,
        requested_core,
        || {
            let mut raw: Vec<(Text, Text)> = Vec::new();
            // SAFETY: the callback fills `raw` through collect_core_pair before returning.
            unsafe {
                (netplay.each_core)(
                    netplay.core_context,
                    (&raw mut raw).cast(),
                    collect_core_pair,
                )
            };
            raw.iter()
                .map(|(emulator, core)| {
                    // SAFETY: the texts are valid during the call
                    unsafe { (emulator.get(), core.get()) }
                })
                .collect()
        },
    );
    SelectedEmulator {
        emulator: selection.emulator.into(),
        core: selection.core.into(),
    }
}
