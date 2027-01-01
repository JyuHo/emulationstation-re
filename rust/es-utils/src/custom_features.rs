//! The options of the emulators (`CustomFeature`, `CustomFeatures`): whether a feature is available, the choices
//! its setting allows, their order and lookups by value. The options themselves are read by `emulator_features.rs`.

use crate::emulator_features::{Choice, Feature};
use crate::text;

/// Whether a feature is offered: without a required setting, or when that setting has a value.
pub fn is_available(feature: &Feature, setting: impl FnOnce(&[u8]) -> Vec<u8>) -> bool {
    if feature.required_setting.is_empty() {
        return true;
    }
    !setting(&feature.required_setting).is_empty()
}

/// The choices that a required setting accepts. Without one, all the choices are given in their order; otherwise
/// only the choices whose value is one of the words of the setting, separated by spaces.
pub fn available_choices(feature: &Feature, setting: impl FnOnce(&[u8]) -> Vec<u8>) -> Vec<Choice> {
    if feature.required_setting.is_empty() {
        return feature.choices.clone();
    }
    let value = setting(&feature.required_setting);
    let mut supported: Vec<Vec<u8>> = Vec::new();
    text::split(&value, b' ', true, |word| supported.push(word.to_vec()));
    feature
        .choices
        .iter()
        .filter(|choice| supported.iter().any(|word| word == &choice.value))
        .cloned()
        .collect()
}

/// Whether a list has a feature with this value. With `global`, `global.<value>` counts too.
pub fn has<'a>(values: impl IntoIterator<Item = &'a [u8]>, name: &[u8], global: bool) -> bool {
    values.into_iter().any(|value| {
        value == name
            || (global
                && value.len() == name.len() + b"global.".len()
                && value.starts_with(b"global.")
                && &value[b"global.".len()..] == name)
    })
}

/// The places of the features, sorted by their order. `sort_by_key` is stable: equal orders keep their sequence.
pub fn sorted_places(orders: &[i32]) -> Vec<usize> {
    let mut places: Vec<usize> = (0..orders.len()).collect();
    places.sort_by_key(|place| orders[*place]);
    places
}

/// Sorts features by their order, keeping the initial sequence of those with the same order.
pub fn sort_by_order(features: &mut [Feature]) {
    features.sort_by_key(|feature| feature.order);
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::Cell;

    fn choice(name: &str, value: &str) -> Choice {
        Choice {
            name: name.as_bytes().to_vec(),
            value: value.as_bytes().to_vec(),
        }
    }

    fn feature(required_setting: &str, order: i32, choices: Vec<Choice>) -> Feature {
        Feature {
            required_setting: required_setting.as_bytes().to_vec(),
            order,
            choices,
            ..Feature::default()
        }
    }

    #[test]
    fn availability_asks_the_setting_only_when_needed() {
        let calls = Cell::new(0);
        let free = feature("", 0, vec![]);
        assert!(is_available(&free, |_| {
            calls.set(calls.get() + 1);
            b"supported".to_vec()
        }));
        assert_eq!(calls.get(), 0);

        let required = feature("Scale", 0, vec![]);
        assert!(!is_available(&required, |key| {
            calls.set(calls.get() + 1);
            assert_eq!(key, b"Scale");
            Vec::new()
        }));
        assert!(is_available(&required, |_| b"2".to_vec()));
        assert_eq!(calls.get(), 1);
    }

    #[test]
    fn choices_follow_the_setting() {
        let choices = vec![
            choice("One", "1"),
            choice("Two words", "2"),
            choice("One again", "1"),
        ];
        let free = feature("", 0, choices.clone());
        assert_eq!(
            available_choices(&free, |_| panic!("no setting expected")),
            choices
        );

        let required = feature("Modes", 0, choices);
        let calls = Cell::new(0);
        let found = available_choices(&required, |key| {
            calls.set(calls.get() + 1);
            assert_eq!(key, b"Modes");
            b" 2  1  ".to_vec()
        });
        let values: Vec<&[u8]> = found.iter().map(|item| item.value.as_slice()).collect();
        assert_eq!(values, [&b"1"[..], &b"2"[..], &b"1"[..]]);
        assert_eq!(calls.get(), 1);

        assert!(available_choices(&required, |_| b"   ".to_vec()).is_empty());
        assert!(available_choices(&required, |_| b"3".to_vec()).is_empty());
        // as Utils::String::split, a zero byte ends the setting
        let found = available_choices(&required, |_| b"2\0 1".to_vec());
        assert_eq!(found.len(), 1);
        assert_eq!(found[0].value, b"2");
    }

    #[test]
    fn lookups_and_global_names() {
        let values: [&[u8]; 4] = [b"ratio", b"global.autosave", b"global.", b"globalx"];
        assert!(has(values, b"ratio", false));
        assert!(!has(values, b"autosave", false));
        assert!(has(values, b"autosave", true));
        assert!(has(values, b"ratio", true));
        assert!(has(values, b"", true));
        assert!(!has(values, b"x", true));
        assert!(has([b"global.autosave" as &[u8]], b"global.autosave", true));
    }

    #[test]
    fn orders_are_stable() {
        let mut features = vec![
            feature("", 2, vec![choice("b", "b")]),
            feature("", 1, vec![choice("a", "a")]),
            feature("", 2, vec![choice("c", "c")]),
            feature("", 0, vec![choice("z", "z")]),
            feature("", 1, vec![choice("d", "d")]),
        ];
        let order: Vec<i32> = features.iter().map(|item| item.order).collect();
        assert_eq!(sorted_places(&order), [3, 1, 4, 0, 2]);
        sort_by_order(&mut features);
        let values: Vec<&[u8]> = features
            .iter()
            .map(|item| item.choices[0].value.as_slice())
            .collect();
        assert_eq!(
            values,
            [&b"z"[..], &b"a"[..], &b"d"[..], &b"b"[..], &b"c"[..]]
        );
    }
}
