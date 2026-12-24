//! Helpers of EmulationStation-RE. No C++ here, and no unsafe code: `es-ffi` does the bridging.
#![forbid(unsafe_code)]

pub mod achievements;
pub mod arcade;
pub mod arcade_db;
pub mod bezels;
pub mod bindings;
mod blocks;
pub mod case;
mod case_tables;
pub mod catalog;
pub mod challenge;
pub mod challenge_history;
pub mod challenge_memory;
pub mod challenge_run;
pub mod challenge_watch;
pub mod change;
pub mod collections;
pub mod color;
pub mod compare;
pub mod config;
pub mod crc32;
pub mod decorations;
pub mod disk;
pub mod emulator_features;
pub mod encoding;
pub mod expression;
pub mod files;
pub mod game_filters;
pub mod game_id;
pub mod game_order;
pub mod game_versions;
pub mod games_db;
pub mod genre;
pub mod hfs_db;
pub mod http_access;
pub mod igdb;
pub mod inflate;
pub mod ini;
mod iso;
pub mod json;
pub mod json_view;
pub mod json_write;
pub mod keyboard;
pub mod korean;
pub mod language;
pub mod md5;
pub mod metadata;
pub mod nintendo64;
pub mod numbers;
pub mod online;
pub mod pad;
pub mod path;
mod pinyin;
pub mod platform_services;
pub mod platforms;
pub mod release;
pub mod replace;
pub mod romm;
pub mod romm_bios;
pub mod romm_files;
pub mod romm_media_cache;
pub mod romm_medias;
pub mod romm_packages;
pub mod romm_platforms;
mod romm_platforms_data;
pub mod romm_record;
pub mod romm_saves;
pub mod romm_sessions;
pub mod screen_scraper;
pub mod search;
pub mod services;
pub mod settings;
pub mod sha256;
pub mod song;
pub mod state_layouts;
pub mod state_names;
pub mod states;
pub mod steam;
pub mod steam_game;
pub mod steam_grid;
pub mod system_config;
pub mod systems;
pub mod text;
pub mod theme;
pub mod time;
pub mod unicode;
pub mod uri;
pub mod versus;
pub mod versus_bridge;
pub mod versus_lan;
pub mod versus_room;
pub mod versus_search;
pub mod versus_watch;
pub mod xbox;
pub mod xml;
pub mod xml_tree;
pub mod yaml;
pub mod zip;

/// Lowercase hexadecimal, as the known digests are written.
fn hex(bytes: &[u8]) -> String {
    use std::fmt::Write;
    bytes.iter().fold(String::new(), |mut hex, byte| {
        write!(hex, "{byte:02x}").expect("a String can always grow");
        hex
    })
}
