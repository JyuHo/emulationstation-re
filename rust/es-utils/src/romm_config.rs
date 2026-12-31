//! The rules of the RomM settings: which media are fetched and with what scope a device is paired.

use crate::json::{Json, Value};
use crate::json_view::View;
use crate::romm_medias::{Info, Media, MEDIAS};
use crate::text;

fn info(media: Media) -> &'static Info {
    &MEDIAS[media as usize]
}

fn has_key(keys: &[&[u8]], key: &str) -> bool {
    keys.iter().any(|other| *other == key.as_bytes())
}

/// The media chosen as `IMAGE SHOWN`, if it is not automatic.
pub fn image_media(image: &[u8]) -> Option<Media> {
    MEDIAS
        .iter()
        .find(|media| media.can_be_image && media.key.as_bytes() == image)
        .map(|media| media.media)
}

/// Fetched from the library: the chosen image, or a media that is synced and has its own field.
pub fn fetches_from_library(image: &[u8], media: Media, sync_media: &[&[u8]]) -> bool {
    if image_media(image) == Some(media) {
        return true;
    }
    let media = info(media);
    !media.is_image_only && has_key(sync_media, media.key)
}

/// Fetched with a downloaded rom: the chosen image, a media that is synced or with the rom, and the
/// large cover when the cover is.
pub fn fetches_with_rom(
    image: &[u8],
    media: Media,
    sync_media: &[&[u8]],
    with_rom_media: &[&[u8]],
) -> bool {
    if image_media(image) == Some(media) {
        return true;
    }
    if media == Media::CoverLarge && has_key(with_rom_media, info(Media::Cover).key) {
        return true;
    }
    let media = info(media);
    !media.is_image_only && (has_key(with_rom_media, media.key) || has_key(sync_media, media.key))
}

/// Whether the token grants `scope`, in a comma-separated list.
pub fn has_scope(scopes: &[u8], scope: &[u8]) -> bool {
    let mut found = false;
    text::split(scopes, b',', true, |part| {
        if text::trim(part) == scope {
            found = true;
        }
    });
    found
}

/// Whether the saved token belongs to the server currently configured.
pub fn is_paired(token: &[u8], paired_url: &[u8], base_url: &[u8]) -> bool {
    !token.is_empty() && !paired_url.is_empty() && paired_url == base_url
}

/// The folder name of a server cache: FNV-1a 64 bits of its URL, in lowercase hex, padded to 16.
pub fn server_cache_name(base_url: &[u8]) -> Vec<u8> {
    let mut hash = 1_469_598_103_934_665_603u64;
    for byte in base_url {
        hash ^= u64::from(*byte);
        hash = hash.wrapping_mul(1_099_511_628_211);
    }
    format!("{hash:016x}").into_bytes()
}

/// A list of names separated by commas.
pub fn join_list(items: &[&[u8]]) -> Vec<u8> {
    let mut out = Vec::new();
    for name in items {
        if !out.is_empty() {
            out.push(b',');
        }
        out.extend_from_slice(name);
    }
    out
}

/// The non-empty names of a comma-separated list, trimmed.
pub fn trimmed_list(settings: &[u8]) -> Vec<Vec<u8>> {
    let mut names = Vec::new();
    text::split(settings, b',', true, |part| {
        let part = text::trim(part);
        if !part.is_empty() {
            names.push(part.to_vec());
        }
    });
    names
}

/// The media settings from `get` and `get_bool`: the codes synced from the library and those fetched
/// with a rom. The cover is synced when no media setting exists yet.
pub fn media_settings(
    get: impl Fn(&[u8]) -> Vec<u8>,
    get_bool: impl Fn(&[u8]) -> bool,
) -> (Vec<&'static str>, Vec<&'static str>) {
    let mut sync = Vec::new();
    let mut with_rom = Vec::new();
    let mut any_setting = false;
    for media in &MEDIAS {
        let sync_key = format!("romm.sync.{}", media.key);
        let has_sync = !get(sync_key.as_bytes()).is_empty();
        let has_legacy =
            !media.old_setting.is_empty() && !get(media.old_setting.as_bytes()).is_empty();
        let is_synced = if !has_sync && has_legacy {
            get_bool(media.old_setting.as_bytes())
        } else {
            get_bool(sync_key.as_bytes())
        };
        if is_synced {
            sync.push(media.key);
        }
        if has_sync || has_legacy {
            any_setting = true;
        }
        let with_key = format!("romm.withrom.{}", media.key);
        if get_bool(with_key.as_bytes()) {
            with_rom.push(media.key);
        }
    }
    if !any_setting {
        sync.push(info(Media::Cover).key);
    }
    (sync, with_rom)
}

/// The credentials kept in `credentials.json`.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Credentials {
    pub server: Vec<u8>,
    pub token: Vec<u8>,
    pub token_expires_at: Vec<u8>,
    pub username: Vec<u8>,
    pub device_id: Vec<u8>,
    pub client_device_id: Vec<u8>,
    pub scopes: Vec<u8>,
}

/// Reads `credentials.json`. None if it is not a JSON object.
pub fn credentials(text: &[u8]) -> Option<Credentials> {
    let json = Json::parse(text).ok()?;
    let root = View::root(&json);
    root.is_object().then(|| Credentials {
        server: root.field("server").to_vec(),
        token: root.field("token").to_vec(),
        token_expires_at: root.field("token_expires_at").to_vec(),
        username: root.field("username").to_vec(),
        device_id: root.field("device_id").to_vec(),
        client_device_id: root.field("client_device_identifier").to_vec(),
        scopes: root.field("scopes").to_vec(),
    })
}

/// The JSON of `credentials.json`, with four spaces for each level.
pub fn credentials_json(credentials: &Credentials) -> Vec<u8> {
    let mut json = Json::new();
    let fields: [(&[u8], &[u8]); 7] = [
        (b"server", &credentials.server),
        (b"token", &credentials.token),
        (b"token_expires_at", &credentials.token_expires_at),
        (b"username", &credentials.username),
        (b"device_id", &credentials.device_id),
        (b"client_device_identifier", &credentials.client_device_id),
        (b"scopes", &credentials.scopes),
    ];
    for (name, value) in fields {
        let node = json.get_or_add(0, name);
        json.set(node, Value::Text(value.to_vec()));
    }
    json.to_text(0, Some(4))
}

/// A random identifier for the device installed by ES, in lowercase hex (32 characters).
pub fn client_device_id() -> Vec<u8> {
    let mut bytes = [0u8; 16];
    let _ = crate::os::random(&mut bytes);
    crate::hex(&bytes).into_bytes()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn credentials_are_read_and_written() {
        let creds = Credentials {
            server: b"https://romm.local".to_vec(),
            token: b"tok".to_vec(),
            token_expires_at: b"2027-01-01T00:00:00Z".to_vec(),
            username: b"me".to_vec(),
            device_id: b"dev".to_vec(),
            client_device_id: b"client".to_vec(),
            scopes: b"me.read,roms.read".to_vec(),
        };
        let text = credentials_json(&creds);
        assert_eq!(credentials(&text), Some(creds.clone()));
        assert_eq!(
            credentials(b"{\"token\":\"t\",\"device_id\":3,\"server\":null}"),
            Some(Credentials {
                token: b"t".to_vec(),
                ..Credentials::default()
            })
        );
        assert_eq!(credentials(b"[]"), None);
        assert_eq!(credentials(b"not json"), None);
        assert_eq!(
            credentials_json(&Credentials::default()),
            b"{\n    \"server\": \"\",\n    \"token\": \"\",\n    \"token_expires_at\": \"\",\n    \"username\": \"\",\n    \"device_id\": \"\",\n    \"client_device_identifier\": \"\",\n    \"scopes\": \"\"\n}"
        );
    }

    #[test]
    fn images_and_fetches() {
        assert_eq!(image_media(b"auto"), None);
        assert_eq!(image_media(b"cover"), Some(Media::Cover));
        assert_eq!(image_media(b"screenshot"), Some(Media::Screenshot));
        assert_eq!(image_media(b"manual"), None);

        let sync: [&[u8]; 2] = [b"cover", b"manual"];
        assert!(fetches_from_library(b"box", Media::Box, &sync));
        assert!(!fetches_from_library(b"auto", Media::Box, &sync));
        assert!(fetches_from_library(b"auto", Media::Cover, &sync));
        assert!(fetches_from_library(b"auto", Media::Manual, &sync));
        assert!(!fetches_from_library(
            b"auto",
            Media::Screenshot,
            &[b"screenshot"]
        ));

        let with_rom: [&[u8]; 2] = [b"cover", b"video"];
        assert!(fetches_with_rom(b"auto", Media::Cover, &[], &with_rom));
        assert!(fetches_with_rom(b"auto", Media::CoverLarge, &[], &with_rom));
        assert!(fetches_with_rom(b"auto", Media::Video, &[], &with_rom));
        assert!(fetches_with_rom(b"auto", Media::Manual, &sync, &[]));
        assert!(!fetches_with_rom(b"auto", Media::Box, &sync, &[]));
        assert!(!fetches_with_rom(b"manual", Media::Manual, &[], &[]));
        assert!(fetches_with_rom(b"screenshot", Media::Screenshot, &[], &[]));
    }

    #[test]
    fn scopes_and_pairing() {
        assert!(has_scope(b"me.read, assets.write", b"assets.write"));
        assert!(!has_scope(b"me.read,assets.write", b"assets"));
        assert!(!has_scope(b"", b"me.read"));
        assert!(!has_scope(b"assets.write,", b""));
        assert!(is_paired(b"tok", b"https://a", b"https://a"));
        assert!(!is_paired(b"", b"https://a", b"https://a"));
        assert!(!is_paired(b"tok", b"", b"https://a"));
        assert!(!is_paired(b"tok", b"https://b", b"https://a"));
    }

    #[test]
    fn names_and_lists() {
        assert_eq!(
            server_cache_name(b"https://romm.example"),
            b"4b69c5a8c5433521"
        );
        assert_eq!(server_cache_name(b""), b"14650fb0739d0383");
        assert_eq!(join_list(&[b"a", b"b", b"c"]), b"a,b,c");
        assert_eq!(join_list(&[]), b"");
        assert_eq!(join_list(&[b"", b"b"]), b"b");
        assert_eq!(
            trimmed_list(b" nes ,, snes , "),
            vec![b"nes".to_vec(), b"snes".to_vec()]
        );
        assert!(trimmed_list(b"").is_empty());
    }

    #[test]
    fn media_settings_read_the_flags() {
        let values = |name: &[u8]| -> Vec<u8> {
            match name {
                b"romm.sync.manual" | b"romm.sync.cover" => b"0".to_vec(),
                b"romm.covers" => b"1".to_vec(),
                b"romm.sync.video" => b"1".to_vec(),
                _ => Vec::new(),
            }
        };
        let bools = |name: &[u8]| -> bool {
            matches!(
                name,
                b"romm.covers" | b"romm.sync.video" | b"romm.withrom.cover" | b"romm.withrom.box"
            )
        };
        let (sync, with_rom) = media_settings(values, bools);
        assert_eq!(sync, ["video"]);
        assert_eq!(with_rom, ["cover", "box"]);

        let (sync, with_rom) =
            media_settings(|_| Vec::new(), |name| name == b"romm.withrom.marquee");
        assert_eq!(sync, ["cover"]);
        assert_eq!(with_rom, ["marquee"]);
    }

    #[test]
    fn device_identifiers() {
        let id = client_device_id();
        assert_eq!(id.len(), 32);
        assert!(id
            .iter()
            .all(|byte| byte.is_ascii_hexdigit() && !byte.is_ascii_uppercase()));
        assert_ne!(id, client_device_id());
    }
}
