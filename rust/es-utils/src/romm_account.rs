//! The `RomM` settings of the player, and how this device is paired with a server: from the page of the server, or with
//! a code for the older ones.

use crate::disk::to_path;
use crate::files::read_text;
use crate::replace::{replace, Kind};
use crate::romm;
use crate::romm_client as client;
use crate::romm_client::{Invitation, Token};
use crate::romm_config::{self as rules, Credentials};
use crate::romm_medias::{Media, MEDIAS};
use crate::romm_page::Answer;
use crate::romm_server::{Cancel, Client, Host, Level};
use crate::text::trim;
use std::fs;

const UNREADABLE: &[u8] = b"invalid server response";

/// What the player chose, and what the server gave to this device.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Config {
    pub is_enabled: bool,
    /// As the player typed it
    pub url: Vec<u8>,
    pub allow_self_signed: bool,
    pub image: Vec<u8>,
    pub cache_size: Vec<u8>,
    pub sync_media: Vec<&'static str>,
    pub with_rom_media: Vec<&'static str>,
    pub sync_favorites: bool,
    pub sync_play_sessions: bool,
    pub sync_saves: bool,
    pub hidden_systems: Vec<Vec<u8>>,
    pub collections: Vec<Vec<u8>>,
    pub credentials: Credentials,
}

impl Config {
    pub fn load(host: &dyn Host) -> Self {
        let text = |name: &str| host.setting(name.as_bytes());
        let is_on = |name: &str| host.is_on(name.as_bytes());
        let text_or_auto = |name| match text(name) {
            value if value.is_empty() => b"auto".to_vec(),
            value => value,
        };
        let (sync_media, with_rom_media) =
            rules::media_settings(|name| host.setting(name), |name| host.is_on(name));
        Config {
            is_enabled: is_on("romm.enabled"),
            url: text("romm.url"),
            allow_self_signed: is_on("romm.insecure"),
            image: text_or_auto("romm.image"),
            cache_size: text_or_auto("romm.cachesize"),
            sync_media,
            with_rom_media,
            sync_favorites: is_on("romm.favorites"),
            sync_play_sessions: is_on("romm.playsessions"),
            sync_saves: is_on("romm.syncsaves"),
            hidden_systems: rules::trimmed_list(&text("romm.hiddensystems")),
            collections: rules::trimmed_list(&text("romm.collections")),
            credentials: load_credentials(host),
        }
    }

    pub fn is_paired(&self) -> bool {
        let Credentials { token, server, .. } = &self.credentials;
        rules::is_paired(token, server, &romm::server(&self.url))
    }

    /// Enabled, with a server that this device is paired with.
    pub fn is_usable(&self) -> bool {
        self.is_enabled && !romm::server(&self.url).is_empty() && self.is_paired()
    }

    /// What is kept of the library of the server
    pub fn cache_folder(&self, host: &dyn Host) -> Vec<u8> {
        let name = rules::server_cache_name(&romm::server(&self.url));
        [&host.cache_folder()[..], b"/", &name].concat()
    }

    /// The medias that the lists show before their games are downloaded.
    pub fn library_medias(&self) -> Vec<usize> {
        let keys: Vec<&[u8]> = self.sync_media.iter().map(|key| key.as_bytes()).collect();
        let medias = MEDIAS.iter().map(|info| info.media);
        let wanted = medias.filter(|media| rules::fetches_from_library(&self.image, *media, &keys));
        wanted.map(|media| media as usize).collect()
    }

    /// Whether a media is downloaded with the games.
    pub fn fetches_with_rom(&self, media: Media) -> bool {
        let keys = |keys: &[&'static str]| -> Vec<&'static [u8]> {
            keys.iter().map(|key| key.as_bytes()).collect()
        };
        let (sync, with_rom) = (keys(&self.sync_media), keys(&self.with_rom_media));
        rules::fetches_with_rom(&self.image, media, &sync, &with_rom)
    }

    pub fn client<'a>(&self, host: &'a dyn Host) -> Client<'a> {
        Client::new(
            host,
            &self.url,
            &self.credentials.token,
            self.allow_self_signed,
        )
    }
}

fn credentials_path(host: &dyn Host) -> Vec<u8> {
    [&host.folder()[..], b"/credentials.json"].concat()
}

fn load_credentials(host: &dyn Host) -> Credentials {
    let path = credentials_path(host);
    if !to_path(&path).exists() {
        return Credentials::default();
    }
    rules::credentials(&read_text(to_path(&path))).unwrap_or_else(|| {
        let line = [b"RomM: unable to parse ", &path[..]].concat();
        host.log(Level::Error, &line);
        Credentials::default()
    })
}

/// Only the player can read the file.
pub fn save_credentials(host: &dyn Host, credentials: &Credentials) -> bool {
    let _ = fs::create_dir_all(to_path(&host.folder()));
    let path = credentials_path(host);
    let json = rules::credentials_json(credentials);
    let result = replace(to_path(&path), &json, Kind::Private);
    if let Err(error) = &result {
        let error = format!(" ({error})");
        let line = [b"RomM: unable to write ", &path[..], error.as_bytes()].concat();
        host.log(Level::Error, &line);
    }
    result.is_ok()
}

/// Forgets the server. `keeps_device`: a later pairing is for the same device.
pub fn clear_credentials(host: &dyn Host, keeps_device: bool) {
    let client_device_id = load_credentials(host).client_device_id;
    if !keeps_device || client_device_id.is_empty() {
        let _ = fs::remove_file(to_path(&credentials_path(host)));
        return;
    }
    let credentials = Credentials {
        client_device_id,
        ..Credentials::default()
    };
    save_credentials(host, &credentials);
}

#[derive(Debug, Default, PartialEq, Eq)]
pub struct Server {
    pub is_reachable: bool,
    pub version: Vec<u8>,
    /// It can pair a device from its own page
    pub can_pair: bool,
    pub error: Vec<u8>,
}

/// Looks whether there is a server there.
pub fn probe(host: &dyn Host, url: &[u8], allow_self_signed: bool, cancel: Cancel) -> Server {
    let failed = |error: &[u8]| Server {
        error: error.to_vec(),
        ..Server::default()
    };
    let client = Client::new(host, url, b"", allow_self_signed);
    if client.server.is_empty() {
        return failed(b"no server address");
    }
    let reply = client.get(b"/api/heartbeat", cancel);
    if !reply.is_ok() {
        return failed(&reply.detail());
    }
    let (version, can_pair) = client::version(&reply.body);
    Server {
        is_reachable: true,
        version,
        can_pair,
        error: Vec::new(),
    }
}

/// A server that this device is being paired with. The credentials are saved when they change.
pub struct Account<'a> {
    pub host: &'a dyn Host,
    pub url: &'a [u8],
    pub allow_self_signed: bool,
    pub credentials: Credentials,
}

impl Account<'_> {
    fn client(&self, token: &[u8]) -> Client<'_> {
        Client::new(self.host, self.url, token, self.allow_self_signed)
    }

    fn save(&self) {
        save_credentials(self.host, &self.credentials);
    }

    fn set_token(&mut self, token: Token) {
        let Token {
            token,
            expires_at,
            device,
            scopes,
        } = token;
        self.credentials = Credentials {
            server: romm::server(self.url),
            token,
            token_expires_at: expires_at,
            device_id: device,
            scopes,
            ..std::mem::take(&mut self.credentials)
        };
    }

    fn read_user_name(&mut self, cancel: Cancel) {
        let client = self.client(&self.credentials.token);
        let reply = client.get(b"/api/users/me", cancel);
        if reply.is_ok() {
            let name = client::user_name(&reply.body);
            if !name.is_empty() {
                self.credentials.username = name;
            }
        }
    }

    /// Asks the server to show its page to the player.
    pub fn start_pairing(&mut self, cancel: Cancel) -> Result<Invitation, Vec<u8>> {
        if self.credentials.client_device_id.is_empty() {
            self.credentials.client_device_id = rules::client_device_id();
        }
        let request = client::pairing_request(
            &self.credentials.client_device_id,
            &self.host.device_name(),
            &self.host.version(),
        );
        let client = self.client(b"");
        let reply = client.post(b"/api/auth/device/init", &request, false, cancel);
        if !reply.is_ok() {
            return Err(reply.detail());
        }
        let found = client::invitation(&client.server, &reply.body).ok_or(UNREADABLE)?;
        // the device keeps its identifier even if the player never accepts it
        self.save();
        if found.device_code.is_empty() || found.user_code.is_empty() {
            return Err(UNREADABLE.to_vec());
        }
        Ok(found)
    }

    /// Asks once whether the player accepted the device. `Approved` gives the token.
    pub fn poll(&mut self, device_code: &[u8], cancel: Cancel) -> Result<Answer, Vec<u8>> {
        let request = client::device_token_request(device_code);
        let client = self.client(b"");
        // an error is the usual answer until the player accepts
        let reply = client.post(b"/api/auth/device/token", &request, true, cancel);
        if reply.is_ok() {
            let token = client::token(&reply.body, "access_token").ok_or(UNREADABLE)?;
            self.set_token(token);
            self.read_user_name(cancel);
            self.save();
            return Ok(Answer::Approved);
        }
        let detail = reply.detail();
        if reply.is_cancelled {
            return Err(detail);
        }
        match client::refusal(reply.status, &detail) {
            Answer::Failed => {
                let status = format!("RomM: device pairing failed : {} ", reply.status);
                let line = [status.as_bytes(), &detail].concat();
                self.host.log(Level::Warning, &line);
                Err(detail)
            }
            answer => Ok(answer),
        }
    }

    /// Uses a code that the page of the server gave to the player.
    pub fn exchange(&mut self, code: &[u8], cancel: Cancel) -> Result<(), Vec<u8>> {
        let code = trim(code);
        if code.is_empty() {
            return Err(b"no pairing code entered".to_vec());
        }
        let request = client::code_exchange_request(code);
        let client = self.client(b"");
        let reply = client.post(b"/api/client-tokens/exchange", &request, false, cancel);
        if !reply.is_ok() {
            return Err(client::exchange_error(reply.status, &reply.detail()));
        }
        let token = client::token(&reply.body, "raw_token").ok_or(UNREADABLE)?;
        self.set_token(Token {
            device: Vec::new(),
            ..token
        });

        // the token must let ES read the library
        let client = self.client(&self.credentials.token);
        let check = client.get(b"/api/platforms", cancel);
        if !check.is_ok() {
            self.credentials.token.clear();
            self.credentials.server.clear();
            return Err(check.detail());
        }
        self.read_user_name(cancel);
        self.save();
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::romm_server::fake::FakeHost;

    const URL: &[u8] = b"romm.home/";

    fn account(host: &FakeHost) -> Account<'_> {
        Account {
            host,
            url: URL,
            allow_self_signed: false,
            credentials: load_credentials(host),
        }
    }

    #[test]
    fn settings() {
        let host = FakeHost::new(
            "romm-settings",
            &[
                ("romm.enabled", "1"),
                ("romm.url", "http://romm"),
                ("romm.collections", "c1, s2"),
                ("romm.syncsaves", "1"),
            ],
        );
        let config = Config::load(&host);
        assert!(config.is_enabled && config.sync_saves && !config.sync_favorites);
        assert_eq!(
            (&config.image[..], &config.cache_size[..]),
            (&b"auto"[..], &b"auto"[..])
        );
        assert_eq!(config.collections, [b"c1", b"s2"]);
        assert!(!config.is_usable());

        let credentials = Credentials {
            server: b"http://romm".to_vec(),
            token: b"secret".to_vec(),
            client_device_id: b"this".to_vec(),
            ..Credentials::default()
        };
        assert!(save_credentials(&host, &credentials));
        assert!(Config::load(&host).is_usable());

        clear_credentials(&host, true);
        let kept = load_credentials(&host);
        assert_eq!(
            (&kept.client_device_id[..], &kept.token[..]),
            (&b"this"[..], &b""[..])
        );
        clear_credentials(&host, false);
        assert!(!to_path(&credentials_path(&host)).exists());

        fs::write(to_path(&credentials_path(&host)), "broken").unwrap();
        assert_eq!(load_credentials(&host), Credentials::default());
        assert!(FakeHost::taken(&host.lines)[0].starts_with("Error RomM: unable to parse "));
        let _ = fs::remove_dir_all(&host.folder);
    }

    #[test]
    fn servers() {
        let host = FakeHost::default();
        assert_eq!(probe(&host, b" ", false, None).error, b"no server address");
        host.answer(200, r#"{"SYSTEM":{"VERSION":"5.1.0"}}"#);
        let found = probe(&host, URL, false, None);
        assert!(found.is_reachable && found.can_pair && found.version == b"5.1.0");
        host.answer(3, "no route");
        let found = probe(&host, URL, false, None);
        assert!(!found.is_reachable && !found.error.is_empty());
    }

    #[test]
    fn pairing_from_the_page() {
        let host = FakeHost::new("romm-pairing", &[]);
        host.answer(200, r#"{"device_code":"","user_code":"AB"}"#);
        assert_eq!(account(&host).start_pairing(None), Err(UNREADABLE.to_vec()));
        let device = load_credentials(&host).client_device_id;
        assert!(!device.is_empty()); // kept for the next time

        host.answer(
            200,
            r#"{"device_code":"code","user_code":"AB","verification_path":"/pair"}"#,
        );
        let mut paired = account(&host);
        let found = paired.start_pairing(None).unwrap();
        assert_eq!(
            (&found.user_code[..], &paired.credentials.client_device_id),
            (&b"AB"[..], &device)
        );

        host.answer(400, r#"{"detail":"authorization_pending"}"#);
        assert_eq!(paired.poll(&found.device_code, None), Ok(Answer::Pending));
        host.answer(500, r#"{"detail":"broken"}"#);
        assert_eq!(
            paired.poll(&found.device_code, None),
            Err(b"broken".to_vec())
        );
        host.answer(
            200,
            r#"{"access_token":"secret","device_id":"d1","scopes":["a","b"]}"#,
        );
        host.answer(200, r#"{"username":"mario"}"#);
        assert_eq!(paired.poll(&found.device_code, None), Ok(Answer::Approved));
        let saved = load_credentials(&host);
        assert_eq!(saved, paired.credentials);
        assert_eq!(saved.server, romm::server(URL));
        assert_eq!(
            (&saved.username[..], &saved.device_id[..]),
            (&b"mario"[..], &b"d1"[..])
        );
        assert_eq!(saved.client_device_id, device);
        let _ = fs::remove_dir_all(&host.folder);
    }

    #[test]
    fn pairing_with_a_code() {
        let host = FakeHost::new("romm-code", &[]);
        let mut paired = account(&host);
        assert_eq!(
            paired.exchange(b"  ", None),
            Err(b"no pairing code entered".to_vec())
        );

        host.answer(200, r#"{"raw_token":"secret"}"#);
        host.answer(403, r#"{"detail":"Not for you"}"#);
        assert_eq!(paired.exchange(b"12", None), Err(b"Not for you".to_vec()));
        assert!(paired.credentials.token.is_empty() && paired.credentials.server.is_empty());
        assert!(!to_path(&credentials_path(&host)).exists());

        host.answer(200, r#"{"raw_token":"secret"}"#);
        host.answer(200, "[]");
        host.answer(500, ""); // the name is not needed
        assert_eq!(paired.exchange(b" 12 ", None), Ok(()));
        assert_eq!(load_credentials(&host).token, b"secret");
        let requests = FakeHost::taken(&host.requests);
        assert!(requests[2].ends_with(r#"{"code":"12"}"#));
        assert!(requests[3].contains("/api/platforms Authorization: Bearer secret"));
        let _ = fs::remove_dir_all(&host.folder);
    }
}
