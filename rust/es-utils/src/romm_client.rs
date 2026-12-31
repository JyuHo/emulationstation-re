//! The client of a RomM server: the addresses, the forms, how long an answer can take, and the pairing of the device.

use crate::json::Json;
use crate::json_view::View;
use crate::romm::{escape, server};
use crate::romm_page::Answer;
use crate::text::replace;

/// The address of a page of a server. The paths of the downloads can have spaces.
pub fn address(server: &[u8], path: &[u8]) -> Vec<u8> {
    let mut address = server.to_vec();
    if !path.starts_with(b"/") {
        address.push(b'/');
    }
    replace(path, b" ", b"%20", |piece| address.extend_from_slice(piece));
    address
}

fn form_start(boundary: &[u8], name: &[u8], out: &mut Vec<u8>) {
    let start: [&[u8]; 4] = [
        b"--",
        boundary,
        b"\r\nContent-Disposition: form-data; name=\"",
        name,
    ];
    out.extend_from_slice(&start.concat());
}

/// A field of a `multipart/form-data` request.
pub fn form_field(boundary: &[u8], name: &[u8], value: &[u8], content_type: &[u8]) -> Vec<u8> {
    let mut form = Vec::with_capacity(value.len() + 256);
    form_start(boundary, name, &mut form);
    let rest: [&[u8]; 5] = [
        b"\"\r\nContent-Type: ",
        content_type,
        b"\r\n\r\n",
        value,
        b"\r\n",
    ];
    form.extend_from_slice(&rest.concat());
    form
}

/// A file of a `multipart/form-data` request.
pub fn form_file(boundary: &[u8], name: &[u8], file: &[u8], content: &[u8]) -> Vec<u8> {
    let mut form = Vec::with_capacity(content.len() + 512);
    form_start(boundary, name, &mut form);
    form.extend_from_slice(b"\"; filename=\"");
    for byte in file {
        match byte {
            b'"' => form.push(b'_'),
            b'\r' | b'\n' => {}
            _ => form.push(*byte),
        }
    }
    form.extend_from_slice(b"\"\r\nContent-Type: application/octet-stream\r\n\r\n");
    form.extend_from_slice(content);
    form.extend_from_slice(b"\r\n");
    form
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Look {
    Still,
    Moved,
    TooLong,
}

/// How long a request takes. The times are in milliseconds.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Watch {
    started: i64,
    moved: i64,
    position: i64,
    /// In seconds.
    limit: i32,
    /// The limit is the time without a new byte, not the one of the whole request.
    is_stall: bool,
}

impl Watch {
    pub fn new(now: i64, limit: i32, is_stall: bool) -> Self {
        Watch {
            started: now,
            moved: now,
            position: -1,
            limit,
            is_stall,
        }
    }

    pub fn look(&mut self, now: i64, position: i64) -> Look {
        let has_moved = position != self.position;
        if has_moved {
            self.position = position;
            self.moved = now;
        }
        let since = if self.is_stall {
            self.moved
        } else {
            self.started
        };
        if (now - since) / 1000 > i64::from(self.limit) {
            Look::TooLong
        } else if has_moved {
            Look::Moved
        } else {
            Look::Still
        }
    }
}

fn read<T>(body: &[u8], look: impl FnOnce(View) -> T) -> Option<T> {
    let json = Json::parse(body).ok()?;
    Some(look(View::root(&json)))
}

/// What the server says of an error: `{"detail": "..."}`, a list of them, or something else.
pub fn error(status: i32, body: &[u8]) -> Vec<u8> {
    const LONGEST: usize = 200;
    let detail = read(body, |root| {
        let detail = root.get("detail");
        if detail.is_text() {
            return Some(root.field("detail").to_vec());
        }
        let first = detail.items().next().filter(|first| first.is_object())?;
        Some(first.field("msg").to_vec())
    });
    match detail.flatten() {
        Some(detail) => detail,
        None if body.is_empty() => format!("HTTP {status}").into_bytes(),
        None => body[..body.len().min(LONGEST)].to_vec(),
    }
}

/// The version of the server, and whether it can pair a device from its own page.
pub fn version(body: &[u8]) -> (Vec<u8>, bool) {
    const FIRST_WITH_PAIRING: u32 = 5;
    let field = |root: View| root.get("SYSTEM").field("VERSION").to_vec();
    let version = read(body, field).unwrap_or_default();
    let number = match &version[..] {
        [b'v' | b'V', number @ ..] => number,
        number => number,
    };
    let digits = number.iter().take_while(|byte| byte.is_ascii_digit());
    let major = digits.fold(0u32, |major, digit| {
        let digit = u32::from(digit - b'0');
        major.saturating_mul(10).saturating_add(digit)
    });
    (version, major >= FIRST_WITH_PAIRING)
}

/// What the device asks for. To read: the catalog, the medias, the downloads and the saves. To write: the play
/// sessions and the saves, and the devices to choose between two saves.
const SCOPES: [&str; 10] = [
    "me.read",
    "platforms.read",
    "roms.read",
    "collections.read",
    "firmware.read",
    "assets.read",
    "assets.write",
    "devices.read",
    "devices.write",
    "roms.user.write",
];

/// Asks to pair a device. `version`: the one of ES.
pub fn pairing_request(device: &[u8], name: &[u8], version: &[u8]) -> Vec<u8> {
    let mut request = Vec::new();
    let mut add = |start: &str, value: &[u8]| {
        request.extend_from_slice(start.as_bytes());
        escape(value, |piece| request.extend_from_slice(piece));
    };
    add("{\"client_device_identifier\":\"", device);
    add("\",\"name\":\"", name);
    add(
        "\",\"client\":\"emulationstation-re\",\"platform\":\"linux\",\"client_version\":\"",
        version,
    );
    let scopes = SCOPES.join("\",\"");
    let end = format!("\",\"requested_scopes\":[\"{scopes}\"]}}");
    request.extend_from_slice(end.as_bytes());
    request
}

/// The request that asks the server for the state of a device pairing.
pub fn device_token_request(device_code: &[u8]) -> Vec<u8> {
    let mut request = br#"{"device_code":""#.to_vec();
    escape(device_code, |piece| request.extend_from_slice(piece));
    request.extend_from_slice(br#""}"#);
    request
}

/// The request that exchanges a pairing code typed by the player.
pub fn code_exchange_request(code: &[u8]) -> Vec<u8> {
    let mut request = br#"{"code":""#.to_vec();
    escape(code, |piece| request.extend_from_slice(piece));
    request.extend_from_slice(br#""}"#);
    request
}

/// What the player needs to accept a device.
#[derive(Debug, PartialEq, Eq)]
pub struct Invitation {
    pub device_code: Vec<u8>,
    pub user_code: Vec<u8>,
    /// Without the code: to type by hand.
    pub page: Vec<u8>,
    /// With the code.
    pub address: Vec<u8>,
    /// Between two questions, in seconds.
    pub interval: i32,
    pub expires_in: i32,
}

/// Reads the answer to `pairing_request`: nothing if it is not an object, and a code that is missing is empty.
/// `site`: the server as it is in the settings.
pub fn invitation(site: &[u8], body: &[u8]) -> Option<Invitation> {
    let invitation = read(body, |root| {
        if !root.is_object() {
            return None;
        }
        // the paths follow the address that the player gave
        let place = |name, usual: &[u8]| match root.field(name) {
            b"" => usual.to_vec(),
            path => address(&server(site), path),
        };
        let seconds = |name, usual| {
            let given = root.get(name).whole();
            let given = given.and_then(|given| i32::try_from(given).ok());
            given.filter(|given| *given > 0).unwrap_or(usual)
        };
        let page = place("verification_path", site);
        Some(Invitation {
            device_code: root.field("device_code").to_vec(),
            user_code: root.field("user_code").to_vec(),
            address: place("verification_path_complete", &page),
            page,
            interval: seconds("interval", 5),
            expires_in: seconds("expires_in", 900),
        })
    });
    invitation.flatten()
}

/// What lets a device use the server.
#[derive(Debug, PartialEq, Eq)]
pub struct Token {
    pub token: Vec<u8>,
    pub expires_at: Vec<u8>,
    pub device: Vec<u8>,
    /// Between commas.
    pub scopes: Vec<u8>,
}

/// `name`: the field that has the token.
pub fn token(body: &[u8], name: &str) -> Option<Token> {
    let token = read(body, |root| {
        let scopes = root.get("scopes").items().filter(|scope| scope.is_text());
        let scopes: Vec<_> = scopes
            .map(|scope| crate::text::until_zero(scope.text()))
            .collect();
        Token {
            token: root.field(name).to_vec(),
            expires_at: root.field("expires_at").to_vec(),
            device: root.field("device_id").to_vec(),
            scopes: scopes.join(&b","[..]),
        }
    });
    token.filter(|token| !token.token.is_empty())
}

/// What a refusal says while the player has not accepted the device. `detail`: what `error` gives.
pub fn refusal(status: i32, detail: &[u8]) -> Answer {
    match detail {
        _ if status == 429 => Answer::SlowDown,
        b"authorization_pending" => Answer::Pending,
        b"slow_down" => Answer::SlowDown,
        b"access_denied" => Answer::Denied,
        b"expired_token" => Answer::Expired,
        _ => Answer::Failed,
    }
}

/// What a failed exchange of a pairing code says.
pub fn exchange_error(status: i32, detail: &[u8]) -> Vec<u8> {
    if status == 404 || status == 429 {
        b"invalid or expired pairing code".to_vec()
    } else {
        detail.to_vec()
    }
}

pub fn user_name(body: &[u8]) -> Vec<u8> {
    read(body, |root| root.field("username").to_vec()).unwrap_or_default()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn addresses() {
        assert_eq!(address(b"https://a", b"b c"), b"https://a/b%20c");
        assert_eq!(address(b"https://a", b"/b"), b"https://a/b");
        assert_eq!(address(b"https://a", b""), b"https://a/");
    }

    #[test]
    fn forms() {
        let field = form_field(b"x", b"a", b"1", b"text/plain");
        let expected = b"--x\r\nContent-Disposition: form-data; name=\"a\"\r\nContent-Type: text/plain\r\n\r\n1\r\n";
        assert_eq!(field, expected);
        let file = form_file(b"x", b"a", b"b\"\r\n.sav", b"\0\r\n");
        let expected = b"--x\r\nContent-Disposition: form-data; name=\"a\"; filename=\"b_.sav\"\r\nContent-Type: application/octet-stream\r\n\r\n\0\r\n\r\n";
        assert_eq!(file, expected);
    }

    #[test]
    fn waits() {
        let mut whole = Watch::new(0, 2, false);
        assert_eq!(whole.look(1000, 5), Look::Moved);
        assert_eq!(whole.look(2999, 5), Look::Still);
        assert_eq!(whole.look(3000, 6), Look::TooLong);
        let mut stall = Watch::new(0, 2, true);
        assert_eq!(stall.look(2999, -1), Look::Still);
        assert_eq!(stall.look(9000, 1), Look::Moved);
        assert_eq!(stall.look(11_999, 1), Look::Still);
        assert_eq!(stall.look(12_000, 1), Look::TooLong);
    }

    #[test]
    fn errors() {
        assert_eq!(error(500, b"{\"detail\":\"no\"}"), b"no");
        assert_eq!(error(422, b"{\"detail\":[{\"msg\":\"bad\"}]}"), b"bad");
        assert_eq!(error(500, b"{\"detail\":[]}"), b"{\"detail\":[]}");
        assert_eq!(error(502, b""), b"HTTP 502");
        assert_eq!(error(502, &[b'a'; 300]).len(), 200);
        assert_eq!(refusal(429, b"access_denied"), Answer::SlowDown);
        assert_eq!(refusal(400, b"access_denied"), Answer::Denied);
        assert_eq!(refusal(400, b"HTTP 400"), Answer::Failed);
    }

    #[test]
    fn servers() {
        let version = |text: &str| {
            let body = format!("{{\"SYSTEM\":{{\"VERSION\":\"{text}\"}}}}");
            version(body.as_bytes()).1
        };
        assert!(version("5.0.0") && version("v10") && version("99999999999"));
        assert!(!version("4.9") && !version("") && !version("beta5"));
    }

    #[test]
    fn pairing() {
        let request = pairing_request(b"id", b"my \"pc\"", b"4");
        let json = Json::parse(&request).unwrap();
        let root = View::root(&json);
        assert_eq!(root.field("name"), b"my \"pc\"");
        assert_eq!(root.get("requested_scopes").items().len(), SCOPES.len());

        let body = b"{\"device_code\":\"d\",\"user_code\":\"u\",\"verification_path\":\"/p\",\"interval\":0}";
        let found = invitation(b"site/", body).unwrap();
        assert_eq!(found.page, b"https://site/p");
        assert_eq!(found.address, found.page);
        assert_eq!((found.interval, found.expires_in), (5, 900));
        let found = invitation(b"site", b"{\"device_code\":\"d\"}").unwrap();
        assert!(found.user_code.is_empty());
        assert_eq!(invitation(b"site", b"[]"), None);

        let body = b"{\"raw_token\":\"t\",\"scopes\":[\"a\",1,\"b\"]}";
        assert_eq!(token(body, "raw_token").unwrap().scopes, b"a,b");
        assert_eq!(token(body, "access_token"), None);
        assert_eq!(user_name(b"{\"username\":\"me\"}"), b"me");
        assert_eq!(
            device_token_request(b"a\"b\n"),
            b"{\"device_code\":\"a\\\"b\\n\"}"
        );
        assert_eq!(code_exchange_request(b"AB-12"), b"{\"code\":\"AB-12\"}");
    }

    #[test]
    fn exchange_errors() {
        assert_eq!(
            exchange_error(404, b"gone"),
            b"invalid or expired pairing code"
        );
        assert_eq!(
            exchange_error(429, b"slow"),
            b"invalid or expired pairing code"
        );
        assert_eq!(exchange_error(500, b"boom"), b"boom");
    }
}
