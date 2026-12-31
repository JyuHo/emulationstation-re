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
}
