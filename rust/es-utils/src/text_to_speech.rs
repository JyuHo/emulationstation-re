//! The voice of the screen reader for each language.

/// The voice of espeak for a language of ES, like `fr_FR`. `default` when it has none.
pub fn voice(language: &[u8]) -> &'static str {
    match &language[..language.len().min(5)] {
        b"ca_ES" => "catalan",
        b"cy_GB" => "welsh",
        b"de_DE" => "german",
        b"el_GR" => "greek",
        b"es_ES" => "spanish",
        b"es_MX" => "spanish-latin-am",
        b"fi_FI" => "finnish",
        b"fr_FR" => "french",
        b"hu_HU" => "hungarian",
        b"id_ID" => "",
        b"it_IT" => "italian",
        b"nb_NO" | b"nn_NO" => "norwegian",
        b"nl_NL" => "dutch",
        b"pl_PL" => "polish",
        b"pt_BR" => "brazil",
        b"pt_PT" => "portugal",
        b"ru_RU" => "russian",
        b"sv_SE" => "swedish",
        b"tr_TR" => "turkish",
        b"zh_CN" | b"zh_TW" => "Mandarin",
        _ => "default",
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn each_language_has_its_voice() {
        let cases = [
            ("ca_ES", "catalan"),
            ("es_MX", "spanish-latin-am"),
            ("es_ES", "spanish"),
            ("fr_FR", "french"),
            ("pt_BR", "brazil"),
            ("pt_PT", "portugal"),
            ("nb_NO", "norwegian"),
            ("nn_NO", "norwegian"),
            ("zh_TW", "Mandarin"),
            ("id_ID", ""),
            ("ja_JP", "default"),
            ("fr", "default"),
            ("", "default"),
        ];
        for (language, voice) in cases {
            assert_eq!(voice_of(language), voice, "{language}");
        }
    }

    fn voice_of(language: &str) -> &'static str {
        voice(language.as_bytes())
    }
}
