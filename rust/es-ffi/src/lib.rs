//! The C interface C++ calls, declared in `include/es_rust.h`. This crate only converts pointers:
//! the work is done by the other crates, in safe code.
//!
//! Rules of the interface:
//! - the functions never keep a pointer after they return, and nothing is allocated on one side and
//!   freed on the other;
//! - data is a pointer and a length; a null pointer is fine when the length is 0;
//! - a text is given to C++ through an `Append` function, which copies it before it returns.

mod achievements;
mod achievements_window;
mod animation;
mod arcade;
mod arcade_db;
mod arguments;
mod bezels;
mod bindings;
mod carousel_logos;
mod catalog;
mod challenge;
mod challenge_ranking;
mod collections;
mod collections_page;
mod compare;
mod component;
mod component_state;
mod component_tree;
mod config;
mod controls;
mod curl;
mod decorations;
mod details_motion;
mod disc_files;
mod disk;
mod display;
mod emulator_choice;
mod emulator_features;
mod expression;
mod favorite_songs;
mod feature_rows;
mod files;
mod film;
mod filter_menu;
mod frame_probe;
mod frame_widget;
mod game_details;
mod game_filters;
mod game_id;
mod game_name;
mod game_order;
mod game_versions;
mod game_views;
mod gamelist;
mod gamepad;
mod games_db;
mod genre;
mod geometry;
mod grid;
mod grid_order;
mod grid_tile;
mod hashes;
mod hfs_db;
mod http;
mod igdb;
mod image_layout;
mod ini;
mod inputs;
mod installer_rows;
mod json;
mod key_editor;
mod keyboard;
mod korean;
mod label;
mod language;
mod launch;
mod led;
mod led_brightness;
mod list;
mod list_actions;
mod lists;
mod main_window;
mod menu_choices;
mod menu_layout;
mod metadata;
mod metadata_editor;
mod missing_bios;
mod msg_box;
mod netplay_games;
mod netplay_lobby;
mod network_pages;
mod notifications;
mod numbers;
mod online;
mod option_menus;
mod pad;
mod pad_config;
mod path;
mod picture;
mod pictures;
mod platforms;
mod program;
mod quads;
mod rectangle;
mod replace;
mod romm;
mod romm_client;
mod romm_lists;
mod romm_media_cache;
mod romm_page;
mod romm_record;
mod romm_saves;
mod romm_sync;
mod scraper;
mod scraper_requests;
mod screen_keyboard;
mod screen_scraper;
mod scrollbar;
mod search;
mod services;
mod settings;
mod settings_page;
mod shaders;
mod side_panel;
mod side_panel_drawing;
mod side_panel_state;
mod song;
mod sound;
mod state_layouts;
mod state_names;
mod state_tiles;
mod states;
mod status_bars;
mod steam;
mod strips;
mod system_config;
mod system_extras;
mod system_view;
mod systems;
mod tables;
mod text;
mod text_box;
mod text_drawing;
mod text_field;
mod text_keyboard;
mod text_layout;
mod text_lists;
mod texture_memory;
mod textures;
mod theme;
mod theme_files;
mod theme_page;
mod time;
mod unicode;
mod uri;
mod versus;
mod versus_ranking;
mod versus_tunnel;
mod video;
mod view_stage;
mod viewers;
mod widget;
mod widgets;
mod window;
mod xbox;
mod xml;
mod xml_tree;
mod yaml;
mod zip;

/// # Safety
/// `data` must point to `length` readable bytes that nobody changes during `'a`, unless `length` is 0.
unsafe fn bytes<'a>(data: *const u8, length: usize) -> &'a [u8] {
    if length == 0 {
        return &[];
    }

    // SAFETY: the caller guarantees the pointer and the length
    unsafe { std::slice::from_raw_parts(data, length) }
}
