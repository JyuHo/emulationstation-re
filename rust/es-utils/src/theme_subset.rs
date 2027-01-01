//! The rules of the views and subsets of a theme: the views that are listed, the subsets that a
//! view has, their first names and their default values.
//!
//! The theme, its views and its subsets stay in C++; these functions only decide.

/// The names of the views that are not listed as themes choices.
const SPECIAL_VIEWS: [&[u8]; 4] = [b"menu", b"system", b"screen", b"splash"];

/// A view declared by the theme, with its display name.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct View<'a> {
    pub name: &'a [u8],
    pub display_name: &'a [u8],
}

/// The fields of a subset that its rules read.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Choice<'a> {
    pub subset: &'a [u8],
    pub name: &'a [u8],
    pub applies_to: &'a [&'a [u8]],
}

/// The views of a theme that can be chosen: all but the special ones, with the name as the display
/// name when the theme does not give one.
pub fn views<'a>(views: &[View<'a>]) -> Vec<View<'a>> {
    views
        .iter()
        .filter(|view| !SPECIAL_VIEWS.contains(&view.name))
        .map(|view| View {
            name: view.name,
            display_name: if view.display_name.is_empty() {
                view.name
            } else {
                view.display_name
            },
        })
        .collect()
}

/// The places of the subsets whose name is `subset`, in their order.
pub fn matching(subsets: &[Choice<'_>], subset: &[u8]) -> Vec<usize> {
    subsets
        .iter()
        .enumerate()
        .filter(|(_, choice)| choice.subset == subset)
        .map(|(place, _)| place)
        .collect()
}

/// The names of the subsets that apply to `view`: all of them when `view` is empty, in their
/// order and once each.
pub fn names<'a>(subsets: &[Choice<'a>], view: &[u8]) -> Vec<&'a [u8]> {
    let mut names = Vec::new();
    for choice in subsets {
        if names.contains(&choice.subset) {
            continue;
        }
        if view.is_empty() || choice.applies_to.contains(&view) {
            names.push(choice.subset);
        }
    }
    names
}

/// The value of the first subset with this name, or nothing.
pub fn default_value<'a>(subsets: &[Choice<'a>], subset: &[u8]) -> Option<&'a [u8]> {
    subsets
        .iter()
        .find(|choice| choice.subset == subset)
        .map(|choice| choice.name)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn view<'a>(name: &'a [u8], display_name: &'a [u8]) -> View<'a> {
        View { name, display_name }
    }

    fn choice<'a>(subset: &'a [u8], name: &'a [u8], applies_to: &'a [&'a [u8]]) -> Choice<'a> {
        Choice {
            subset,
            name,
            applies_to,
        }
    }

    #[test]
    fn special_views_are_left_out_and_names_fill_in() {
        let listed_views = [
            view(b"menu", b"Menu"),
            view(b"basic", b""),
            view(b"system", b"System"),
            view(b"screen", b""),
            view(b"splash", b"Splash"),
            view(b"odd\0name", b""),
            view(b"shown", b"Shown\0Name"),
            view(b"", b""),
            view(b"MENU", b""),
        ];
        let listed = views(&listed_views);
        assert_eq!(
            listed,
            vec![
                view(b"basic", b"basic"),
                view(b"odd\0name", b"odd\0name"),
                view(b"shown", b"Shown\0Name"),
                view(b"", b""),
                view(b"MENU", b"MENU"),
            ]
        );
        assert_eq!(views(&[]), Vec::<View<'_>>::new());
    }

    #[test]
    fn subsets_are_filtered_by_their_name() {
        let choices = [
            choice(b"colors", b"dark", &[]),
            choice(b"icons", b"full", &[]),
            choice(b"colors", b"light", &[b"basic"]),
            choice(b"colors", b"", &[]),
        ];
        assert_eq!(matching(&choices, b"colors"), [0, 2, 3]);
        assert_eq!(matching(&choices, b""), []);
        assert_eq!(matching(&choices, b"Colors"), []);
        assert_eq!(matching(&choices, &[b'i', 0, b'c']), []);
        let odd = [
            choice(b"a\0b", b"one", &[]),
            choice(b"a\0c", b"two", &[]),
            choice(b"a\0b", b"three", &[]),
        ];
        assert_eq!(matching(&odd, b"a\0b"), [0, 2]);
    }

    #[test]
    fn subset_names_keep_the_first_declaration_that_applies() {
        let none: [&[u8]; 0] = [];
        let basic = [b"basic".as_slice()];
        let both = [b"basic".as_slice(), b"grid".as_slice()];
        let basic_array = [b"basic".as_slice()];
        let choices = [
            choice(b"colors", b"dark", &none),
            choice(b"colors", b"light", &basic),
            choice(b"icons", b"full", &basic),
            choice(b"icons", b"empty", &none),
            choice(b"grid", b"small", &both),
            choice(b"missing", b"none", &none),
            choice(b"odd\0name", b"x", &basic_array),
            choice(b"colors", b"blue", &[]),
        ];

        assert_eq!(
            names(&choices, b""),
            vec![
                b"colors".as_slice(),
                b"icons".as_slice(),
                b"grid".as_slice(),
                b"missing".as_slice(),
                b"odd\0name".as_slice(),
            ]
        );
        assert_eq!(
            names(&choices, b"basic"),
            vec![
                b"colors".as_slice(),
                b"icons".as_slice(),
                b"grid".as_slice(),
                b"odd\0name".as_slice(),
            ]
        );
        assert_eq!(names(&choices, b"grid"), vec![b"grid".as_slice()]);
        assert_eq!(names(&choices, b"other"), Vec::<&[u8]>::new());
        assert_eq!(names(&[], b""), Vec::<&[u8]>::new());

        // The first choice without appliesTo does not hide a later one that applies to the view.
        let late = [
            choice(b"colors", b"none", &none),
            choice(b"colors", b"basic", &basic),
            choice(b"colors", b"grid", &both),
        ];
        assert_eq!(names(&late, b"basic"), vec![b"colors".as_slice()]);
        assert_eq!(names(&late, b"grid"), vec![b"colors".as_slice()]);
        // A first one that applies is kept, even if a later one also applies.
        assert_eq!(
            names(&late, b""),
            vec![b"colors".as_slice()],
            "empty view keeps the first declaration"
        );
        let first_applies = [
            choice(b"colors", b"early", &basic),
            choice(b"colors", b"late", &both),
        ];
        assert_eq!(names(&first_applies, b"basic"), vec![b"colors".as_slice()]);
    }

    #[test]
    fn default_value_is_the_first_name() {
        let choices = [
            choice(b"colors", b"dark", &[]),
            choice(b"icons", b"full", &[]),
            choice(b"colors", b"light", &[]),
            choice(b"empty", b"", &[]),
        ];
        assert_eq!(default_value(&choices, b"colors"), Some(b"dark".as_slice()));
        assert_eq!(default_value(&choices, b"icons"), Some(b"full".as_slice()));
        assert_eq!(default_value(&choices, b"empty"), Some(b"".as_slice()));
        assert_eq!(default_value(&choices, b"missing"), None);
        assert_eq!(default_value(&choices, b""), None);
        let odd = [choice(b"a\0b", b"x\0y", &[])];
        assert_eq!(default_value(&odd, b"a\0b"), Some(b"x\0y".as_slice()));
        assert_eq!(default_value(&odd, b"a\0c"), None);
    }
}
