//! The themes: XML files that give the elements of each view and their properties, for a system.
//!
//! A file can include other ones, and have parts for some systems, languages, screens or choices of the user.
//! [`Reader`] keeps in a [`Theme`] the parts that suit this system. What it does not know of ES is asked to
//! the [`Host`].

mod element;
pub mod files;
mod filter;
mod names;
mod node;
mod properties;
pub mod storyboard;
mod subset;
pub mod value;
mod view;

use crate::expression::{self, evaluate};
use crate::text::find;
use crate::xml_tree::{Tree, ROOT};
use crate::{case, numbers, path};
use node::Node;
use properties::Properties;
use std::borrow::Cow;
use std::collections::BTreeMap;
use std::sync::Arc;
use storyboard::Storyboard;
use value::Value;

const OLDEST_VERSION: f32 = 3.0;
const VERSION: f32 = 6.0;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Level {
    Error,
    Warning,
    Debug,
}

/// The computer that shows the theme.
#[derive(Clone, Copy, Default)]
pub struct Device<'a> {
    pub is_small: bool,
    pub is_vertical: bool,
    pub shows_help: bool,
    /// Empty if it is not known.
    pub architecture: &'a [u8],
    /// The folder where the user puts themes.
    pub themes: &'a [u8],
}

pub trait Host {
    fn device(&self) -> Device<'_>;
    /// Empty if there is no such setting.
    fn setting(&self, name: &[u8]) -> Vec<u8>;
    fn exists(&self, path: &[u8]) -> bool;
    /// The same, with the files that are in ES itself.
    fn has_file(&self, path: &[u8]) -> bool;
    /// The path from a folder, or from the home of the user.
    fn resolve(&self, path: &[u8], folder: &[u8]) -> Vec<u8>;
    /// A function of an expression, as in [`expression::Host`].
    fn call(&self, name: &[u8], arguments: &[Cow<[u8]>]) -> Option<Vec<u8>>;
    fn log(&self, level: Level, text: &[u8]);
}

#[derive(Clone, Debug, Default)]
pub struct Element {
    pub kind: Vec<u8>,
    /// 0: the view has its place for it. 1: it is added to the view. 2: the same, and it does not move with
    /// the view. 3: it is for one game. 99: a model for the items of a list.
    pub extra: i32,
    pub properties: Properties,
    pub storyboards: BTreeMap<Vec<u8>, Storyboard>,
    pub children: Vec<(Vec<u8>, Element)>,
}

#[derive(Clone, Debug)]
pub struct View {
    /// They are shared with the views and the themes that are made from this one.
    pub elements: BTreeMap<Vec<u8>, Arc<Element>>,
    /// The names of the elements, in the order of the files.
    pub order: Vec<Vec<u8>>,
    pub display_name: Vec<u8>,
    pub is_custom: bool,
    pub base: Vec<u8>,
    /// The base, the base of the base...
    bases: Vec<Vec<u8>>,
    pub transition: Vec<u8>,
    pub transition_direction: Vec<u8>,
    /// Negative if the theme does not tell it.
    pub transition_speed: f32,
}

impl Default for View {
    fn default() -> Self {
        View {
            elements: BTreeMap::new(),
            order: Vec::new(),
            display_name: Vec::new(),
            is_custom: false,
            base: Vec::new(),
            bases: Vec::new(),
            transition: Vec::new(),
            transition_direction: Vec::new(),
            transition_speed: -1.0,
        }
    }
}

/// One choice of a subset.
#[derive(Clone, Debug)]
pub struct Choice {
    pub subset: Vec<u8>,
    pub name: Vec<u8>,
    pub display_name: Vec<u8>,
    pub subset_display_name: Vec<u8>,
    /// The views that change with it. Empty: not told.
    pub applies_to: Vec<Vec<u8>>,
}

/// What the user chose in the menus.
#[derive(Clone, Default)]
struct Chosen {
    colors: Vec<u8>,
    icons: Vec<u8>,
    menu: Vec<u8>,
    system_view: Vec<u8>,
    gamelist_view: Vec<u8>,
    region: Vec<u8>,
    /// `fr`
    language: Vec<u8>,
    /// `fr_FR`
    locale: Vec<u8>,
}

#[derive(Clone, Default)]
pub struct Theme {
    chosen: Chosen,
    /// The file that is read, after the ones that include it.
    paths: Vec<Vec<u8>>,
    version: f32,
    pub default_view: Vec<u8>,
    pub default_transition: Vec<u8>,
    /// The folder of the system in the theme.
    pub system: Vec<u8>,
    variables: BTreeMap<Vec<u8>, Vec<u8>>,
    /// The same ones, as the expressions see them. Empty when the theme is loaded.
    values: BTreeMap<Vec<u8>, expression::Value>,
    pub views: Vec<(Vec<u8>, View)>,
    pub choices: Vec<Choice>,
    /// The choice of each subset when the user made none.
    default_choices: BTreeMap<Vec<u8>, Vec<u8>>,
    is_for_one_game: bool,
}

impl Theme {
    /// With the settings of the user. [`Theme::default`] has none, for the small themes of ES itself.
    pub fn new(host: &dyn Host, locale: &[u8]) -> Self {
        let or = |text: Vec<u8>, other: &[u8]| match text.is_empty() {
            true => other.to_vec(),
            false => text,
        };
        let language = locale.split(|byte| *byte == b'_').next();
        let chosen = Chosen {
            colors: host.setting(b"ThemeColorSet"),
            icons: host.setting(b"ThemeIconSet"),
            menu: host.setting(b"ThemeMenu"),
            system_view: host.setting(b"ThemeSystemView"),
            gamelist_view: host.setting(b"ThemeGamelistView"),
            region: or(host.setting(b"ThemeRegionName"), b"eu"),
            language: or(case::lower(language.unwrap_or_default()), b"en"),
            locale: or(locale.to_vec(), b"en"),
        };
        Theme {
            chosen,
            ..Theme::default()
        }
    }

    /// To read other files over it without changing this one. An empty name is for all the views.
    pub fn copy(&self, view: &[u8]) -> Self {
        let views = self.views.iter();
        let views = views.filter(|(name, _)| view.is_empty() || name == view);
        Theme {
            chosen: self.chosen.clone(),
            version: self.version,
            default_view: self.default_view.clone(),
            default_transition: self.default_transition.clone(),
            system: self.system.clone(),
            variables: self.variables.clone(),
            views: views.cloned().collect(),
            choices: self.choices.clone(),
            ..Theme::default()
        }
    }

    /// Empty if there is none.
    pub fn variable(&self, name: &[u8]) -> &[u8] {
        self.variables.get(name).map_or(b"", Vec::as_slice)
    }

    fn view_index(&self, name: &[u8]) -> Option<usize> {
        self.views.iter().position(|(known, _)| known == name)
    }

    /// Creates it if needed.
    fn view(&mut self, name: &[u8]) -> usize {
        self.view_index(name).unwrap_or_else(|| {
            self.views.push((name.to_vec(), View::default()));
            self.views.len() - 1
        })
    }

    /// The folder of the file that is read.
    fn folder(&self) -> &[u8] {
        self.paths.last().map_or(b"", |file| path::parent(file))
    }

    fn set_text(&mut self, name: &[u8], text: &[u8]) {
        self.variables.insert(name.to_vec(), text.to_vec());
        self.values.insert(name.to_vec(), text.into());
    }

    /// The expressions do not see it: they keep the folder of the first file.
    fn update_folder(&mut self) {
        let folder = self.folder().to_vec();
        self.variables.insert(b"currentPath".to_vec(), folder);
    }
}

/// Why a theme cannot be used, for the log.
pub type Error = Vec<u8>;

/// Reads files into a theme.
pub struct Reader<'a> {
    pub theme: &'a mut Theme,
    pub host: &'a dyn Host,
}

/// The variables of a theme and the functions of ES, for the expressions.
struct Names<'a>(&'a Reader<'a>);

impl expression::Host for Names<'_> {
    fn has_variables(&self) -> bool {
        true
    }

    fn variable(&self, name: &[u8]) -> Option<expression::Value> {
        self.0.theme.values.get(name).cloned()
    }

    fn call(&self, name: &[u8], arguments: &[Cow<[u8]>]) -> Option<Vec<u8>> {
        self.0.host.call(name, arguments)
    }
}

impl Reader<'_> {
    /// Replaces the theme by the one of a file, or of a text if `path` is not a file but the XML itself.
    pub fn load<'v>(
        &mut self,
        system: &[u8],
        variables: impl Iterator<Item = (&'v [u8], &'v [u8])>,
        path: &[u8],
        is_file: bool,
    ) -> Result<(), Error> {
        self.theme.paths.push(path.to_vec());
        if is_file && !self.host.exists(path) {
            return Err(self.error("File does not exist!"));
        }

        self.theme.version = 0.0;
        self.theme.views.clear();
        self.theme.system = system.to_vec();
        self.set_variables(variables);

        let tree = if is_file {
            files::read(path)
        } else {
            let (tree, error) = Tree::parse(path.to_vec(), false);
            if let Some(error) = error {
                return Err(self.error(&format!("XML parsing error: \n    {error}")));
            }
            tree.into()
        };
        let Some(root) = theme_of(&tree) else {
            return Err(self.error("Missing <theme> tag!"));
        };
        self.theme.version = self.version(root)?;

        self.default_choices(root);
        self.variables(root);
        self.theme(root);
        self.fix_transition();
        self.theme.values.clear(); // there is one theme for each system: only what is still useful stays
        Ok(())
    }

    fn set_variables<'v>(&mut self, variables: impl Iterator<Item = (&'v [u8], &'v [u8])>) {
        let folder = self.theme.folder().to_vec();
        let chosen = self.theme.chosen.clone();
        let variables = variables.map(|(name, text)| (name.to_vec(), text.to_vec()));
        self.theme.variables = variables.collect();
        for (name, text) in [
            ("lang", &chosen.language),
            ("global.language", &chosen.locale),
            ("region", &chosen.region),
            ("currentPath", &folder),
            ("themePath", &folder),
            ("root", &folder),
        ] {
            let name = name.as_bytes().to_vec();
            self.theme.variables.insert(name, text.clone());
        }

        for (name, text) in &self.theme.variables {
            let value = match (&name[..], &text[..]) {
                (b"screen.height" | b"screen.width", text) => {
                    f64::from(numbers::to_float(text)).into()
                }
                (_, b"true") => 1.0.into(),
                (_, b"false") => 0.0.into(),
                (_, text) => text.into(),
            };
            self.theme.values.insert(name.clone(), value);
        }
    }

    fn version(&self, root: Node) -> Result<f32, Error> {
        let text = root.child("formatVersion").map_or(&b""[..], Node::text);
        if text.is_empty() {
            return Err(self.error(&format!(
                "<formatVersion> tag missing!\n   It's either out of date or you need to add \
                 <formatVersion>{VERSION}</formatVersion> inside your <theme> tag."
            )));
        }
        let version = numbers::leading_double(text).0 as f32;
        if version < OLDEST_VERSION {
            let version = numbers::general(version.into(), 6);
            return Err(self.error(&format!(
                "Theme uses format version {version}. Minimum supported version is {OLDEST_VERSION}."
            )));
        }
        Ok(version)
    }

    fn error(&self, what: &str) -> Error {
        let mut error = Vec::new();
        for (index, path) in self.theme.paths.iter().enumerate() {
            let (before, after) = match index {
                0 => (&b"from theme \""[..], &b"\"\n"[..]),
                _ => (&b"  (from included file \""[..], &b"\")\n"[..]),
            };
            error.extend([before, path, after].concat());
        }
        error.extend(b"    ");
        error.extend(what.as_bytes());
        error
    }

    /// These themes are made for a transition that they do not tell.
    fn fix_transition(&mut self) {
        let set = case::lower(&self.host.setting(b"ThemeSet"));
        if find(&set, b"next-pixel", 0).is_none() && find(&set, b"alekfull", 0).is_none() {
            return;
        }
        let views = &mut self.theme.views;
        let system = views.iter_mut().find(|(name, _)| name == b"system");
        let Some(carousel) =
            system.and_then(|(_, view)| view.elements.get_mut(&b"systemcarousel"[..]))
        else {
            return;
        };
        let instant = Value::from(&b"instant"[..]);
        let name = &b"defaultTransition"[..];
        let transition = carousel.properties.get(name);
        if transition.is_none_or(|transition| *transition == instant) {
            let transition = Value::from(&b"fade & slide"[..]);
            Arc::make_mut(carousel).properties.insert(name, transition);
        }
    }

    /// Reads another file over the theme. False if there is no theme in it.
    pub fn append(&mut self, path: &[u8], is_for_one_game: bool) -> bool {
        // a file that includes itself, even through others, would never end
        let normal = |path| path::normalize(path);
        let paths = &mut self.theme.paths;
        if paths.iter().any(|other| normal(other) == normal(path)) {
            self.warn(&[b"Theme file \"", path, b"\" includes itself: ignored"]);
            return false;
        }

        paths.push(path.to_vec());
        self.theme.update_folder();
        let tree = files::read(path);
        let root = theme_of(&tree);
        if let Some(root) = root {
            self.theme.is_for_one_game = is_for_one_game;
            self.variables(root);
            self.theme(root);
            self.theme.is_for_one_game = false;
        } else {
            let before = b"Missing <theme> tag!    from included file \"";
            self.warn(&[before, path, b"\":\n    "]);
        }

        self.theme.paths.pop();
        if !self.theme.paths.is_empty() {
            self.theme.update_folder();
        }
        root.is_some()
    }

    fn warn(&self, parts: &[&[u8]]) {
        self.host.log(Level::Warning, &parts.concat());
    }

    /// Replaces each `${name}` by the variable, or by nothing.
    fn fill(&self, text: &[u8]) -> Vec<u8> {
        let mut out = Vec::with_capacity(text.len());
        let mut last = 0;
        while let Some(start) = find(text, b"${", last) {
            let Some(end) = find(text, b"}", start + 2) else {
                break;
            };
            out.extend(&text[last..start]);
            out.extend(self.theme.variable(&text[start + 2..end]));
            last = end + 1;
        }
        out.extend(&text[last..]);
        out
    }

    /// The path from the file that is read.
    fn resolve(&self, path: &[u8]) -> Vec<u8> {
        self.host.resolve(path, self.theme.folder())
    }

    /// Replaces `$country`, `$language` and `$system`. Many themes give other names to the folders of some systems.
    fn fill_system(&self, system: &[u8], path: &[u8]) -> Vec<u8> {
        let mut path = path.to_vec();
        for (name, text) in [
            (&b"$country"[..], &self.theme.chosen.region),
            (b"$language", &self.theme.chosen.language),
        ] {
            if let Some(start) = find(&path, name, 0) {
                path.splice(start..start + name.len(), text.iter().copied());
            }
        }

        let Some(start) = find(&path, b"$system", 0) else {
            return path;
        };
        let with = |system: &[u8]| [&path[..start], system, &path[start + 7..]].concat();
        let result = with(system);
        match other_folder(system) {
            Some(other) if !self.host.exists(&result) => with(other.as_bytes()),
            _ => result,
        }
    }

    fn variables(&mut self, root: Node) {
        for variables in root.children("variables") {
            if self.suits(variables) {
                for node in variables.elements() {
                    self.set_variable(node);
                }
            }
        }
    }

    /// A value with an operator or another variable is computed. If it cannot be, it is a text.
    fn set_variable(&mut self, node: Node) {
        if !self.suits(node) {
            return;
        }
        let (mut name, mut text) = (node.name(), Cow::from(node.text()));
        if let (b"variable", Some(other), Some(value)) = (name, node.get("name"), node.get("value"))
        {
            (name, text) = (other, self.fill(value).into());
        }

        if matches!(&text[..], b"true" | b"false") {
            let value = f64::from(u8::from(*text == *b"true"));
            self.theme.variables.insert(name.to_vec(), text.into());
            self.theme.values.insert(name.to_vec(), value.into());
            return;
        }

        let is_operator = |byte: &u8| matches!(byte, b'=' | b'>' | b'<');
        if find(&text, b"${", 0).is_some() || text.iter().any(is_operator) {
            if let Ok(value) = evaluate(&text, false, &Names(self)) {
                let text = value.text.clone();
                let text = text.unwrap_or_else(|| expression::fixed(value.to_number()).into());
                self.theme.variables.insert(name.to_vec(), text);
                self.theme.values.insert(name.to_vec(), value);
                return;
            }
        }
        let text = self.fill(&text);
        self.theme.set_text(name, &text);
    }

    /// Since the version 7, a file is read in its order. The older themes were made for frontends that read
    /// the includes first, then the views, and the features at the end.
    fn theme(&mut self, root: Node) {
        if let Some(view) = root.get("defaultView") {
            self.theme.default_view = view.to_vec();
        }
        if let Some(transition) = root.get("defaultTransition") {
            self.theme.default_transition = transition.to_vec();
        }

        if self.theme.version <= VERSION {
            for kind in ["include", "view", "customView", "feature"] {
                for node in root.children(kind) {
                    self.part(node);
                }
            }
            return;
        }
        self.default_choices(root);
        for node in root.elements() {
            if self.suits(node) {
                self.part(node);
            }
        }
    }

    fn part(&mut self, node: Node) {
        match node.name() {
            b"include" => self.include(node, None),
            b"view" => self.named_views(node),
            b"customView" => self.custom_view(node),
            b"subset" => self.subset(node),
            b"feature" => self.feature(node),
            _ => {}
        }
    }

    /// Some themes put views in features: they are read only if ES has this feature, and the system a
    /// manufacturer.
    fn feature(&mut self, node: Node) {
        let Some(feature) = node.get("supported") else {
            return self.warn(&[b"Feature missing \"supported\" attribute!"]);
        };
        if !self.suits(node) {
            return;
        }
        let has_manufacturer = || !self.theme.variable(b"system.manufacturer").is_empty();
        if names::is_feature(feature) && (feature != b"manufacturer" || has_manufacturer()) {
            for view in node.children("view") {
                self.named_views(view);
            }
        }
    }

    /// An include of a subset is only read when the user chose it. Without a file for this system, `$system`
    /// is replaced by `default`.
    fn include(&mut self, node: Node, subset: Option<&subset::Subset>) {
        if !self.suits(node) || !self.is_chosen(node, subset) {
            return;
        }
        let name = self.fill(node.text());
        if name.is_empty() {
            return;
        }

        let mut path = self.resolve(&self.fill_system(&self.theme.system, &name));
        if !self.host.has_file(&path) {
            let has_system = name.contains(&b'$') && find(&name, b"${", 0).is_none();
            if has_system {
                path = self.resolve(&self.fill_system(b"default", &name));
            }
            if !has_system || !self.host.has_file(&path) {
                let (before, middle) = (b"Included file \"", b"\" not found! (resolved to \"");
                return self.warn(&[before, &name, middle, &path, b"\")"]);
            }
            if self.theme.paths.len() == 1 {
                self.theme.system = b"default".to_vec();
            }
        }
        self.append(&path, false);
    }
}

fn theme_of(tree: &Tree) -> Option<Node<'_>> {
    Node { tree, id: ROOT }.child("theme")
}

/// The name of the folder of a system in many themes.
fn other_folder(system: &[u8]) -> Option<&'static str> {
    Some(match system {
        b"sg-1000" => "sg1000",
        b"msx" => "msx1",
        b"atarilynx" => "lynx",
        b"atarijaguar" => "jaguar",
        b"gameandwatch" => "gw",
        b"amiga" | b"amiga500" => "amiga600",
        b"auto-favorites" => "favorites",
        b"thomson" => "to8",
        b"prboom" => "doom",
        _ => return None,
    })
}

/// `{game:name}`: the value comes from the game that is shown.
fn is_binding(text: &[u8]) -> bool {
    b"{:}".iter().all(|byte| text.contains(byte))
}

/// The names of a list, that are separated by spaces or commas.
fn words(text: &[u8]) -> Vec<&[u8]> {
    let separator = |byte: &u8| matches!(byte, b' ' | b'\t' | b'\r' | b'\n' | b',');
    let words = text.split(separator);
    words.filter(|word| !word.is_empty()).collect()
}

#[cfg(test)]
mod tests;
