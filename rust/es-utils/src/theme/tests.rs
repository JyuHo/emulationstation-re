use super::storyboard::Easing;
use super::*;
use std::cell::RefCell;
use std::fs;

/// The settings, and the files that are there besides the ones of the disk.
#[derive(Default)]
struct Es {
    settings: Vec<(&'static str, &'static str)>,
    files: Vec<&'static str>,
    log: RefCell<Vec<String>>,
}

impl Host for Es {
    fn device(&self) -> Device<'_> {
        Device {
            shows_help: true,
            architecture: b"x86_64",
            themes: b"/themes",
            ..Device::default()
        }
    }

    fn setting(&self, name: &[u8]) -> Vec<u8> {
        let mut settings = self.settings.iter();
        let setting = settings.find(|(known, _)| known.as_bytes() == name);
        setting.map_or(Vec::new(), |(_, value)| value.as_bytes().to_vec())
    }

    fn exists(&self, path: &[u8]) -> bool {
        fs::exists(string(path)).unwrap_or_default()
    }

    fn has_file(&self, path: &[u8]) -> bool {
        self.files.iter().any(|file| file.as_bytes() == path) || self.exists(path)
    }

    fn resolve(&self, path: &[u8], folder: &[u8]) -> Vec<u8> {
        path::normalize(&path::resolve(path, folder, b"/home").0).into_owned()
    }

    fn call(&self, name: &[u8], arguments: &[Cow<[u8]>]) -> Option<Vec<u8>> {
        (name == b"lower").then(|| arguments[0].to_ascii_lowercase())
    }

    fn log(&self, _: Level, text: &[u8]) {
        self.log.borrow_mut().push(string(text));
    }
}

fn string(text: &[u8]) -> String {
    String::from_utf8_lossy(text).into_owned()
}

fn text(text: &str) -> Value {
    text.as_bytes().into()
}

fn load(es: &Es, version: u32, content: &str) -> Theme {
    let mut theme = Theme::new(es, b"fr_CA");
    let xml = format!("<theme><formatVersion>{version}</formatVersion>{content}</theme>");
    let variables = [
        (&b"system.name"[..], &b"Mega Drive"[..]),
        (b"screen.width", b"1920"),
    ];
    let mut reader = Reader {
        theme: &mut theme,
        host: es,
    };
    let result = reader.load(b"megadrive", variables.into_iter(), xml.as_bytes(), false);
    assert_eq!(result, Ok(()));
    theme
}

fn element<'a>(theme: &'a Theme, view: &str, name: &str) -> &'a Element {
    let index = theme.view_index(view.as_bytes()).expect("a view");
    &theme.views[index].1.elements[name.as_bytes()]
}

fn property(element: &Element, name: &str) -> Option<Value> {
    element.properties.get(name.as_bytes()).cloned()
}

#[test]
fn errors() {
    let es = Es::default();
    let error = |xml: &str, is_file| {
        let mut theme = Theme::default();
        let mut reader = Reader {
            theme: &mut theme,
            host: &es,
        };
        let result = reader.load(b"", [].into_iter(), xml.as_bytes(), is_file);
        string(&result.expect_err("an error"))
    };
    for (xml, is_file, expected) in [
        ("/no/theme.xml", true, "File does not exist!"),
        ("<other/>", false, "Missing <theme> tag!"),
        ("<theme/>", false, "<formatVersion> tag missing!\n"),
        (
            "<theme><formatVersion>2.5</formatVersion></theme>",
            false,
            "Theme uses format version 2.5. Minimum supported version is 3.",
        ),
    ] {
        let expected = format!("from theme \"{xml}\"\n    {expected}");
        let error = error(xml, is_file);
        assert!(error.starts_with(&expected), "{error}");
    }
    assert!(error("<theme>", false).contains("XML parsing error"));
}

#[test]
fn values_and_filters() {
    let es = Es {
        files: vec!["/themes/a.png"],
        ..Es::default()
    };
    let theme = load(
        &es,
        6,
        r#"<variables>
             <half>0.5</half><wide>${screen.width} > 1000</wide><lang.name lang="en">no</lang.name>
           </variables>
           <view name="system, detailed">
             <text name="title, other" extra="true" color="FF0000">
               <text>${system.name}</text><pos>${half} 1</pos><fontSize if="${wide}">0.1</fontSize>
               <opacity if="!${wide}">0.1</opacity><value ifArch="arm">no</value>
               <forceUppercase>{game:kid}</forceUppercase>
             </text>
             <image name="logo"><path>/recalbox/share_init/system/.emulationstation/themes/a.png</path></image>
             <image name="gone"><path>/gone.png</path></image>
             <image name="us" region="us"/>
             <clock name="clock"/>
           </view>
           <view name="unknown"/>"#,
    );
    assert_eq!(theme.views.len(), 2);
    let title = element(&theme, "detailed", "title");
    assert_eq!(title.extra, 1);
    assert_eq!(property(title, "text"), Some(text("Mega Drive")));
    assert_eq!(property(title, "pos"), Some(Value::Pair([0.5, 1.0])));
    assert_eq!(property(title, "color"), Some(Value::Color(0xff00_00ff)));
    assert_eq!(property(title, "fontSize"), Some(Value::Float(0.1)));
    assert_eq!(property(title, "opacity"), None);
    assert_eq!(property(title, "value"), None);
    assert_eq!(property(title, "forceUppercase"), Some(Value::Bool(true)));
    assert_eq!(
        property(title, "forceUppercase_binding"),
        Some(text("{game:kid}"))
    );

    let logo = element(&theme, "system", "logo");
    assert_eq!(property(logo, "path"), Some(text("/themes/a.png")));
    assert!(element(&theme, "system", "gone").properties.is_empty());
    assert_eq!(element(&theme, "system", "clock").extra, 1);
    assert_eq!(theme.views[0].1.elements.len(), 5);
    assert_eq!(theme.choices[0].name, b"us");
    assert_eq!(theme.variable(b"lang.name"), b"");
}

#[test]
fn views_made_from_others() {
    let theme = load(
        &Es::default(),
        6,
        r#"<view name="basic"><image name="a"><x>1</x></image></view>
           <customView name="mine" inherits="basic" displayName="Mine"><image name="b"/></customView>
           <customView name="again" inherits="mine"/>
           <customView name="again" inherits="again"/>
           <customView name="mine, none"><image name="a"><y>2</y></image></customView>"#,
    );
    assert_eq!(theme.views.len(), 3);
    let mine = element(&theme, "mine", "a");
    assert_eq!(property(mine, "x"), Some(Value::Float(1.0)));
    assert_eq!(property(mine, "y"), Some(Value::Float(2.0)));
    assert_eq!(property(element(&theme, "basic", "a"), "y"), None);
    let again = &theme.views[2].1;
    assert_eq!(again.display_name, b"again");
    assert_eq!(again.order, [b"a", b"b"]);
}

#[test]
fn what_elements_contain() {
    let theme = load(
        &Es::default(),
        6,
        r#"<view name="grid">
             <image name="model"><x>3</x><fontSize>1</fontSize>
               <storyboard event="open" repeat="forever">
                 <animation property="x" from="1" to="${none}2" duration="50" mode="EaseIn"/>
                 <animation property="nothing"/>
               </storyboard>
             </image>
             <imagegrid name="grid"><animate>true</animate>
               <itemTemplate>
                 <image name="picture" importProperties="Model"/><text><text>t</text></text>
               </itemTemplate>
             </imagegrid>
             <image name="other"><shader><speed>2</speed></shader></image>
           </view>"#,
    );
    let grid = element(&theme, "grid", "grid");
    assert_eq!(property(grid, "animateSelection"), Some(Value::Bool(true)));
    let (name, template) = &grid.children[0];
    assert_eq!((&name[..], template.extra), (&b"itemTemplate"[..], 99));
    let (name, picture) = &template.children[0];
    assert_eq!(name, b"picture");
    assert_eq!(property(picture, "x"), Some(Value::Float(3.0)));
    let storyboard = &picture.storyboards[&b"open"[..]];
    assert_eq!((storyboard.repeat, storyboard.animations.len()), (0, 1));
    let animation = &storyboard.animations[0];
    assert_eq!(animation.easing, Easing::In);
    assert_eq!(animation.to, Some(Value::Float(2.0)));
    assert_eq!(property(&template.children[1].1, "text"), Some(text("t")));
    let shader = &element(&theme, "grid", "other").children[0].1;
    assert_eq!(property(shader, "speed"), Some(text("2")));
}

#[test]
fn choices_and_files() {
    let folder = std::env::temp_dir().join(format!("es-theme-{}", std::process::id()));
    fs::create_dir_all(&folder).expect("a folder");
    let write = |name: &str, content: &str| {
        let version = "<formatVersion>7</formatVersion>";
        let xml = format!("<theme>{version}{content}</theme>");
        fs::write(folder.join(name), xml).expect("a file");
    };
    write(
        "theme.xml",
        r#"<subset name="colorset" displayName="Colors">
             <include name="light">./light.xml</include><include name="dark">./dark.xml</include>
           </subset>
           <subset name="size"><include name="big">./big.xml</include></subset>
           <include>./$system.xml</include>
           <view name="system" ifSubset="colorset:dark|night"><text name="t"><text>${color}</text></text></view>
           <view name="basic" ifSubset="size:small"/>"#,
    );
    write("light.xml", "<variables><color>white</color></variables>");
    write("dark.xml", "<variables><color>black</color></variables>");
    write("big.xml", "<include>./big.xml</include>");
    write(
        "default.xml",
        "<variables><found>${currentPath}</found></variables>",
    );
    write(
        "game.xml",
        r#"<view name="system"><text name="u" extra="true"/></view>"#,
    );

    let es = Es {
        settings: vec![("ThemeColorSet", "dark")],
        ..Es::default()
    };
    let mut theme = Theme::new(&es, b"");
    let path = |name| {
        folder
            .join(name)
            .to_string_lossy()
            .into_owned()
            .into_bytes()
    };
    let mut reader = Reader {
        theme: &mut theme,
        host: &es,
    };
    let result = reader.load(b"snes", [].into_iter(), &path("theme.xml"), true);
    assert_eq!(result, Ok(()));

    let mut copy = theme.copy(b"system");
    let mut reader = Reader {
        theme: &mut copy,
        host: &es,
    };
    assert!(reader.append(&path("game.xml"), true));
    assert!(!reader.append(&path("none.xml"), true));
    fs::remove_dir_all(&folder).expect("to remove the folder");

    assert_eq!(theme.system, b"default");
    assert_eq!(
        theme.variable(b"found"),
        folder.to_string_lossy().as_bytes()
    );
    assert_eq!(theme.variable(b"subset.size"), b"big");
    assert_eq!(theme.choices.len(), 3);
    assert_eq!(theme.choices[1].subset_display_name, b"Colors");
    assert_eq!(theme.views.len(), 1);
    let title = element(&theme, "system", "t");
    assert_eq!(property(title, "text"), Some(text("black")));
    assert!(es.log.borrow()[0].contains("includes itself"));

    assert_eq!(element(&copy, "system", "u").extra, 3);
    assert_eq!(copy.views[0].1.elements.len(), 2);
    assert_eq!(theme.views[0].1.elements.len(), 1);
}
