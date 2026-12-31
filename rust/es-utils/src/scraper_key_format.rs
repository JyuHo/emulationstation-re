//! Formatting and precedence of the runtime API keys. A user value takes precedence over the value
//! compiled into the binary.

use crate::http;

pub fn url_encode(value: &[u8]) -> Vec<u8> {
    let mut out = Vec::new();
    http::encode(value, |piece| out.extend_from_slice(piece));
    out
}

pub fn screen_scraper_dev_login(id: &[u8], password: &[u8], compiled: &[u8]) -> Vec<u8> {
    if id.is_empty() || password.is_empty() {
        return compiled.to_vec();
    }
    let mut out = b"devid=".to_vec();
    out.extend(url_encode(id));
    out.extend(b"&devpassword=");
    out.extend(url_encode(password));
    out
}

pub fn games_db_api_key(user_key: &[u8], compiled: &[u8]) -> Vec<u8> {
    if user_key.is_empty() {
        compiled.to_vec()
    } else {
        user_key.to_vec()
    }
}

pub fn hfs_db_login(user: &[u8], password: &[u8], compiled: &[u8]) -> Vec<u8> {
    if user.is_empty() || password.is_empty() {
        return compiled.to_vec();
    }
    [user, b":", password].concat()
}

pub fn cheevos_login(user: &[u8], web_api_key: &[u8], compiled: &[u8]) -> Vec<u8> {
    if user.is_empty() || web_api_key.is_empty() {
        return compiled.to_vec();
    }
    let mut out = b"z=".to_vec();
    out.extend(url_encode(user));
    out.extend(b"&y=");
    out.extend(url_encode(web_api_key));
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn formatting_and_precedence() {
        assert_eq!(
            screen_scraper_dev_login(b"dev", b"pa#ss", b"compiled"),
            b"devid=dev&devpassword=pa%23ss"
        );
        assert_eq!(games_db_api_key(b"user-key", b"compiled"), b"user-key");
        assert_eq!(hfs_db_login(b"user", b"pa:ss", b"compiled"), b"user:pa:ss");
        assert_eq!(
            cheevos_login(b"user", b"web#key", b"compiled"),
            b"z=user&y=web%23key"
        );

        assert_eq!(screen_scraper_dev_login(b"", b"", b"compiled"), b"compiled");
        assert_eq!(
            screen_scraper_dev_login(b"dev", b"", b"compiled"),
            b"compiled"
        );
        assert_eq!(games_db_api_key(b"", b"compiled"), b"compiled");
        assert_eq!(hfs_db_login(b"user", b"", b"compiled"), b"compiled");
        assert_eq!(cheevos_login(b"", b"webkey", b"compiled"), b"compiled");
        assert!(screen_scraper_dev_login(b"", b"", b"").is_empty());
        assert!(games_db_api_key(b"", b"").is_empty());
        assert!(hfs_db_login(b"", b"", b"").is_empty());
        assert!(cheevos_login(b"", b"", b"").is_empty());

        assert_eq!(url_encode(b"a b"), b"a%20b");
        assert_eq!(url_encode(b"a+b"), b"a%2Bb");
        assert_eq!(url_encode(b"a/b?c=d&e"), b"a%2Fb%3Fc%3Dd%26e");
        assert_eq!(url_encode(b"AZaz09-_.~"), b"AZaz09-_.~");
    }
}
