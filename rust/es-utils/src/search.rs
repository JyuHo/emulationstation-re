//! The search of games by name. A score tells how well a name answers: 0 when it does not, else the smallest is the
//! best one.

use crate::case;
use crate::compare::{
    compare_ignore_case, contains_ignore_case, contains_pinyin, starts_with_ignore_case,
};
use crate::text::{replace, split, trim};

/// Whether the name has one of the texts that `,` separates. The initials of Chinese characters come after.
pub fn filter_score(name: &[u8], filter: &[u8], has_pinyin: bool) -> i32 {
    let has_many = filter.contains(&b',');
    let texts = filter.split(|byte| *byte == b',' && has_many);
    let texts: Vec<_> = if has_many {
        texts.filter(|text| !text.is_empty()).map(trim).collect()
    } else {
        texts.collect()
    };
    if texts.iter().any(|text| contains_ignore_case(name, text)) {
        1
    } else if has_pinyin && texts.iter().any(|text| contains_pinyin(name, text)) {
        2
    } else {
        0
    }
}

/// The words that matter, in lower case
fn words(text: &[u8]) -> Vec<Vec<u8>> {
    const LEFT_OUT: [&[u8]; 6] = [b"and", b"not", b"for", b"the", b"les", b"des"];
    let mut text = text.to_vec();
    let length = case::make_lower(&mut text);
    text.truncate(length);
    for (what, with) in [(":", ""), (".", ""), (" - ", " "), ("- ", " ")] {
        let mut result = Vec::new();
        let add = |piece: &[u8]| result.extend_from_slice(piece);
        replace(&text, what.as_bytes(), with.as_bytes(), add);
        text = result;
    }
    let mut words = Vec::new();
    split(&text, b' ', true, |word| {
        if word.len() > 2 && !LEFT_OUT.contains(&word) {
            words.push(word.to_vec());
        }
    });
    words
}

/// How many words are at the start of both, and how many follow one another in both
fn common_runs(words: &[Vec<u8>], filters: &[Vec<u8>]) -> (i32, i32) {
    let (mut at_start, mut run, mut longest) = (0, 0, 0);
    let mut is_start = true;
    let mut position = 0;
    while position < words.len() {
        for (i, filter) in filters.iter().enumerate() {
            if words.get(position) != Some(filter) {
                is_start = false;
                run = 0;
                continue;
            }
            is_start = is_start && i == position;
            at_start += i32::from(is_start);
            run += 1;
            longest = longest.max(run);
            position += 1;
            if position == words.len() {
                break;
            }
        }
        position += 1;
    }
    (at_start, longest)
}

/// How well a name answers to a search of several words
fn words_score(name: &[u8], filter: &[u8]) -> i32 {
    let (filters, words) = (words(filter), words(name));
    let common = filters.iter().filter(|word| words.contains(word)).count();
    if common == 0 {
        return 0;
    }
    if common > 1 || filters.len() == 1 {
        let (at_start, longest) = common_runs(&words, &filters);
        let common = i32::try_from(common).unwrap_or(i32::MAX);
        return 1000 - (at_start * 2 + longest * 3 + common);
    }
    let similarity = similarity(filter, name);
    if f64::from(similarity) > 0.66 {
        (1500.0 - 500.0 * similarity) as i32
    } else {
        0
    }
}

/// The best names first: the same one, those that start with the text, those that contain it, then those that look
/// like it
pub fn relevance_score(name: &[u8], filter: &[u8]) -> i32 {
    if compare_ignore_case(name, filter) == 0 {
        1
    } else if starts_with_ignore_case(name, filter) {
        2
    } else if filter.contains(&b' ') {
        words_score(name, filter)
    } else if contains_ignore_case(name, filter) {
        3
    } else {
        0
    }
}

/// The distance of Jaro and Winkler: 1 for the same texts, 0 for texts that have nothing in common. The case of the
/// letters from A to Z does not matter.
fn similarity(a: &[u8], b: &[u8]) -> f32 {
    let (a, b) = (a.to_ascii_lowercase(), b.to_ascii_lowercase());
    if a.is_empty() || b.is_empty() {
        return 0.0;
    }
    if a == b {
        return 1.0;
    }
    // two letters are the same one if they are not too far from each other
    let Some(range) = (a.len().max(b.len()) / 2).checked_sub(1) else {
        return 0.0;
    };
    let mut is_taken = vec![false; b.len()];
    let mut from_a = Vec::new();
    for (i, letter) in a.iter().enumerate() {
        let mut near = i.saturating_sub(range)..b.len().min(i + range + 1);
        if let Some(j) = near.find(|j| !is_taken[*j] && b[*j] == *letter) {
            is_taken[j] = true;
            from_a.push(*letter);
        }
    }
    if from_a.is_empty() {
        return 0.0;
    }
    let from_b = b.iter().zip(is_taken).filter(|(_, is_taken)| *is_taken);
    let moved = from_a.iter().zip(from_b);
    let moved = moved.filter(|(a, (b, _))| a != b).count() / 2;
    let found = from_a.len() as f32;
    let weight = found / a.len() as f32 + found / b.len() as f32 + (found - moved as f32) / found;
    let weight = weight / 3.0;
    if f64::from(weight) <= 0.7 {
        return weight;
    }
    let same = a.iter().zip(&b).take(4).take_while(|(a, b)| a == b);
    weight + same.count() as f32 * 0.1 * (1.0 - weight)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn one_of_the_texts() {
        let score = |filter: &str| filter_score(b"Super Mario World", filter.as_bytes(), false);
        assert_eq!(score("MARIO"), 1);
        assert_eq!(score("zelda, mario"), 1);
        assert_eq!(score("zelda,,"), 0);
        assert_eq!(score(" mario "), 1);
        assert_eq!(score("  mario"), 0);
        assert_eq!(filter_score("\u{9b42}".as_bytes(), b"h", true), 2);
    }

    #[test]
    fn best_names_first() {
        let score = |name: &str, filter: &str| relevance_score(name.as_bytes(), filter.as_bytes());
        assert_eq!(score("Mario", "MARIO"), 1);
        assert_eq!(score("Mario World", "mario"), 2);
        assert_eq!(score("Super Mario", "mario"), 3);
        assert_eq!(score("Zelda", "mario"), 0);
        // two words in common, at the start and one after the other
        assert_eq!(
            score("Super Mario: World", "super mario kart"),
            1000 - (4 + 6 + 2)
        );
        assert!((1000..1500).contains(&score("Street Fighter", "street figther")));
        assert_eq!(score("The Last", "the first"), 0);
    }

    #[test]
    fn distance_of_two_texts() {
        let is = |a: &str, b: &str, expected: f32| {
            let found = similarity(a.as_bytes(), b.as_bytes());
            assert!((found - expected).abs() < 0.001, "{a} {b} {found}");
        };
        is("martha", "MARHTA", 0.961);
        is("dixon", "dicksonx", 0.813);
        is("a", "b", 0.0);
        is("same", "SAME", 1.0);
        is("", "a", 0.0);
    }
}
