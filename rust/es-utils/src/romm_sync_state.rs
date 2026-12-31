//! The state of the last synchronization with a `RomM` server (`state.json`), read by the next run to decide whether
//! an incremental synchronization can start from the previous snapshots.

use crate::json::{Json, Value};
use crate::replace::{replace, Kind};
use std::path::Path;

#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct State {
    pub server: Vec<u8>,
    pub mapping: Vec<u8>,
    pub watermark: i64,
    pub games: i32,
    pub last_sync: Vec<u8>,
    pub format: i32,
}

/// The JSON of `state.json`, with four spaces for each level.
pub fn state_json(state: &State) -> Vec<u8> {
    let mut json = Json::new();
    let mut add = |name: &[u8], value: Value| {
        let node = json.get_or_add(0, name);
        json.set(node, value);
    };
    add(b"version", Value::Integer(1));
    add(b"server", Value::Text(state.server.clone()));
    add(b"mapping", Value::Text(state.mapping.clone()));
    add(b"watermark", Value::Integer(state.watermark));
    add(b"games", Value::Integer(i64::from(state.games)));
    add(b"last_sync", Value::Text(state.last_sync.clone()));
    add(b"format", Value::Integer(i64::from(state.format)));
    json.to_text(0, Some(4))
}

/// Writes `state.json`; the old file stays whole until the new one is complete.
pub fn write_state(path: &Path, state: &State) -> bool {
    replace(path, &state_json(state), Kind::Usual).is_ok()
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::json::Json;

    fn state() -> State {
        State {
            server: b"https://romm.local".to_vec(),
            mapping: b"a\"b\nc".to_vec(),
            watermark: 1_700_000_000,
            games: 12,
            last_sync: b"2026-12-31 10:00".to_vec(),
            format: 18,
        }
    }

    #[test]
    fn writes_the_json() {
        let text = String::from_utf8(state_json(&state())).unwrap();
        let expected = "{\n    \"version\": 1,\n    \"server\": \"https://romm.local\",\n    \"mapping\": \"a\\\"b\\nc\",\n    \"watermark\": 1700000000,\n    \"games\": 12,\n    \"last_sync\": \"2026-12-31 10:00\",\n    \"format\": 18\n}";
        assert_eq!(text, expected);
        let json = Json::parse(text.as_bytes()).unwrap();
        assert_eq!(json.to_text(0, Some(4)), text.as_bytes());
    }

    #[test]
    fn writes_and_replaces_the_file() {
        let folder = std::env::temp_dir().join(format!("es-sync-state-{}", std::process::id()));
        std::fs::create_dir_all(&folder).unwrap();
        let path = folder.join("state.json");
        assert!(write_state(&path, &state()));
        assert_eq!(std::fs::read(&path).unwrap(), state_json(&state()));
        let mut other = state();
        other.games = 3;
        assert!(write_state(&path, &other));
        assert_eq!(std::fs::read(&path).unwrap(), state_json(&other));
        assert!(!write_state(&folder, &state()));
        std::fs::remove_dir_all(&folder).unwrap();
    }
}
