//! What the Zaparoo service answers and the JSON-RPC request that writes a card.

/// The health endpoint answers exactly `OK`.
pub fn health_answer(text: &[u8]) -> bool {
    text == b"OK"
}

/// The JSON-RPC request that writes `name` on the card, with a fresh identifier.
pub fn write_body(uuid: &[u8], name: &[u8]) -> Vec<u8> {
    [
        b"{\"jsonrpc\": \"2.0\",\"id\": \"".as_slice(),
        uuid,
        b"\",\"method\": \"readers.write\",\"params\": {\"text\": \"",
        name,
        b"\"}}",
    ]
    .concat()
}

/// The health endpoint of the local service.
pub const HEALTH_URL: &[u8] = b"http://127.0.0.1:7497/health";
/// The JSON-RPC endpoint that writes a card.
pub const WRITE_URL: &[u8] = b"http://127.0.0.1:7497/api/v0.1";
/// The content type of the write request.
pub const WRITE_CONTENT_TYPE: &[u8] = b"application/json";
/// The header of the write request.
pub const WRITE_HEADER: &[u8] = b"Content-Type: application/json";

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn answers() {
        assert!(health_answer(b"OK"));
        assert!(!health_answer(b"OK\n"));
        assert!(!health_answer(b""));
        assert!(!health_answer(b"ok"));
    }

    #[test]
    fn write_request() {
        assert_eq!(
            write_body(b"id-1", b"Super Mario"),
            b"{\"jsonrpc\": \"2.0\",\"id\": \"id-1\",\"method\": \"readers.write\",\"params\": {\"text\": \"Super Mario\"}}"
        );
        assert_eq!(
            write_body(b"", b""),
            b"{\"jsonrpc\": \"2.0\",\"id\": \"\",\"method\": \"readers.write\",\"params\": {\"text\": \"\"}}"
        );
    }
    #[test]
    fn service_addresses() {
        assert_eq!(HEALTH_URL, b"http://127.0.0.1:7497/health");
        assert_eq!(WRITE_URL, b"http://127.0.0.1:7497/api/v0.1");
        assert_eq!(WRITE_CONTENT_TYPE, b"application/json");
        assert_eq!(WRITE_HEADER, b"Content-Type: application/json");
    }
}
