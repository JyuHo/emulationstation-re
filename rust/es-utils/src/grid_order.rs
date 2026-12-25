//! The order of the tiles of a grid: by group, then by a value, then as they were added.

use crate::numbers::leading_double;
use std::cmp::Ordering;
use std::collections::HashMap;

/// What counts for a tile.
#[derive(Clone, Copy)]
pub struct Tile<'a> {
    pub group: &'a [u8],
    pub value: &'a [u8],
    /// Its place when it was added.
    pub added: i32,
}

#[derive(Clone, Copy)]
pub struct Rules<'a> {
    pub has_groups: bool,
    /// The groups are in the order of their first tile otherwise.
    pub by_label: bool,
    /// The groups to put first, then last, in this order.
    pub first: &'a [&'a [u8]],
    pub last: &'a [&'a [u8]],
    pub has_values: bool,
    pub is_descending: bool,
}

/// The numbers of the tiles once they are sorted, or None if they already are.
pub fn sorted(tiles: &[Tile], rules: &Rules) -> Option<Vec<usize>> {
    let ranks = if rules.has_groups {
        ranks(tiles, rules)
    } else {
        HashMap::new()
    };
    let rank = |tile: &Tile| ranks.get(tile.group).copied().unwrap_or(0);
    let numbers: Vec<Option<f64>> = tiles.iter().map(|tile| number(tile.value)).collect();
    // Two numbers are compared by value, but only if there is nothing else: "1.5", "1.10" and "1.7x" would have no order
    let are_numbers = std::iter::zip(tiles, &numbers)
        .all(|(tile, number)| tile.value.is_empty() || number.is_some());

    let by_value = |a: usize, b: usize| {
        let (first, second) = (tiles[a].value, tiles[b].value);
        // Without a value, a tile is last in both orders
        first.is_empty().cmp(&second.is_empty()).then_with(|| {
            let order = match (numbers[a], numbers[b]) {
                (Some(a), Some(b)) if are_numbers => a.partial_cmp(&b).unwrap_or(Ordering::Equal),
                _ => natural(first, second),
            };
            if rules.is_descending {
                order.reverse()
            } else {
                order
            }
        })
    };
    let mut order: Vec<usize> = (0..tiles.len()).collect();
    order.sort_by(|&a, &b| {
        let by_value = || {
            if rules.has_values {
                by_value(a, b)
            } else {
                Ordering::Equal
            }
        };
        rank(&tiles[a])
            .cmp(&rank(&tiles[b]))
            .then_with(by_value)
            .then(tiles[a].added.cmp(&tiles[b].added))
    });
    (!order.is_sorted()).then_some(order)
}

/// The place of each group.
fn ranks<'a>(tiles: &[Tile<'a>], rules: &Rules) -> HashMap<&'a [u8], usize> {
    let mut added: Vec<&Tile> = tiles.iter().collect();
    added.sort_by_key(|tile| tile.added);
    let mut ranks = HashMap::new();
    let mut groups = Vec::new();
    for tile in added {
        if ranks.insert(tile.group, 0).is_none() {
            groups.push(tile.group);
        }
    }

    let place = |labels: &[&[u8]], group: &[u8]| {
        labels
            .iter()
            .position(|label| label.eq_ignore_ascii_case(group))
    };
    groups.sort_by_cached_key(|group| {
        let part = match (place(rules.first, group), place(rules.last, group)) {
            (Some(place), _) => (0, place),
            (None, None) => (1, 0),
            (None, Some(place)) => (2, place),
        };
        (
            part,
            rules.by_label.then(|| (group.to_ascii_uppercase(), *group)),
        )
    });
    for (rank, group) in groups.into_iter().enumerate() {
        ranks.insert(group, rank);
    }
    ranks
}

/// The value of a text that is only a number.
fn number(text: &[u8]) -> Option<f64> {
    if !matches!(text.first(), Some(b'0'..=b'9' | b'-' | b'+' | b'.')) {
        return None;
    }
    let (value, length) = leading_double(text);
    (length == text.len() && !value.is_nan()).then_some(value)
}

/// "Game 2" is before "Game 10", and the case does not count.
fn natural(mut a: &[u8], mut b: &[u8]) -> Ordering {
    while let ([first, rest_a @ ..], [second, rest_b @ ..]) = (a, b) {
        let order = if first.is_ascii_digit() && second.is_ascii_digit() {
            let (number_a, number_b);
            (number_a, a) = digits(a);
            (number_b, b) = digits(b);
            number_a
                .len()
                .cmp(&number_b.len())
                .then_with(|| number_a.cmp(number_b))
        } else {
            (a, b) = (rest_a, rest_b);
            first.to_ascii_uppercase().cmp(&second.to_ascii_uppercase())
        };
        if order.is_ne() {
            return order;
        }
    }
    a.len().cmp(&b.len())
}

/// The digits at the start of a text without the first zeros, and what follows them.
fn digits(text: &[u8]) -> (&[u8], &[u8]) {
    let end = text
        .iter()
        .position(|byte| !byte.is_ascii_digit())
        .unwrap_or(text.len());
    let (digits, rest) = text.split_at(end);
    let zeros = digits.iter().take_while(|&&digit| digit == b'0').count();
    (&digits[zeros..], rest)
}

#[cfg(test)]
mod tests {
    use super::*;

    const RULES: Rules = Rules {
        has_groups: false,
        by_label: true,
        first: &[],
        last: &[],
        has_values: true,
        is_descending: false,
    };

    fn order(tiles: &[(&'static str, &'static str)], rules: &Rules) -> Option<Vec<usize>> {
        let tiles: Vec<Tile> = std::iter::zip(tiles, 0..)
            .map(|((group, value), added)| Tile {
                group: group.as_bytes(),
                value: value.as_bytes(),
                added,
            })
            .collect();
        sorted(&tiles, rules)
    }

    #[test]
    fn values() {
        let values = |values: &[&'static str], rules| {
            order(
                &values.iter().map(|value| ("", *value)).collect::<Vec<_>>(),
                rules,
            )
        };
        let down = Rules {
            is_descending: true,
            ..RULES
        };
        assert_eq!(
            values(&["game 10", "Game 2", "", "game 02a"], &RULES),
            Some(vec![1, 3, 0, 2])
        );
        assert_eq!(
            values(&["1.5", "", "1.10", "-3"], &RULES),
            Some(vec![3, 2, 0, 1])
        );
        assert_eq!(
            values(&["1.5", "", "1.10", "-3"], &down),
            Some(vec![0, 2, 3, 1])
        );
        assert_eq!(
            (
                values(&["a", "A", "b"], &RULES),
                values(
                    &["b", "a"],
                    &Rules {
                        has_values: false,
                        ..RULES
                    }
                )
            ),
            (None, None)
        );
        // With a text among them, the numbers are texts too
        assert_eq!(
            values(&["1.10", "1.5", "1.7x"], &RULES),
            Some(vec![1, 2, 0])
        );
    }

    #[test]
    fn groups() {
        let tiles = [
            ("b", ""),
            ("Favorites", ""),
            ("A", ""),
            ("b", ""),
            ("other", ""),
            ("a", ""),
        ];
        let rules = Rules {
            has_groups: true,
            has_values: false,
            ..RULES
        };
        assert_eq!(order(&tiles, &rules), Some(vec![2, 5, 0, 3, 1, 4]));
        let pinned: Rules = Rules {
            first: &[b"favorites"],
            last: &[b"B", b"a", b"favorites"],
            ..rules
        };
        assert_eq!(order(&tiles, &pinned), Some(vec![1, 4, 0, 3, 2, 5]));
        assert_eq!(
            order(
                &tiles,
                &Rules {
                    by_label: false,
                    ..rules
                }
            ),
            Some(vec![0, 3, 1, 2, 4, 5])
        );
    }
}
