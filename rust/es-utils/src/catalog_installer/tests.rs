use super::*;
use crate::downloads::{self, Moved};
use crate::hex;
use crate::os::create_folders;
use crate::romm_saves::stored_zip;
use crate::sha256::Sha256;
use std::collections::HashMap;
use std::path::Path;

const CATALOG: &str = "https://example.org/catalog.json";

/// A computer with the files of the sites, and a made-up `flatpak`
#[derive(Default)]
struct FakeHost {
    folder: String,
    pages: Mutex<HashMap<String, Vec<u8>>>,
    programs: Vec<&'static str>,
    /// What the programs answer
    code: i32,
    events: Mutex<Vec<String>>,
}

struct FakeWeb<'a>(&'a FakeHost);

impl Web for FakeWeb<'_> {
    fn read(&mut self, address: &[u8]) -> Result<Vec<u8>, Vec<u8>> {
        let pages = self.0.pages.lock().unwrap();
        let page = pages.get(&String::from_utf8_lossy(address)[..]);
        page.cloned().ok_or_else(|| b"offline".to_vec())
    }

    fn save(
        &mut self,
        address: &[u8],
        file: &[u8],
        moved: &mut dyn FnMut(Moved),
    ) -> Result<(), Vec<u8>> {
        let content = self.read(address)?;
        moved(Moved {
            percent: 50,
            position: 1,
        });
        fs::write(to_path(file), content).map_err(|error| error.to_string().into())
    }

    fn log(&mut self, _: downloads::Level, _: &[u8]) {}
}

impl Host for FakeHost {
    fn log(&self, level: Level, text: &[u8]) {
        self.note(&format!("{level:?} {}", String::from_utf8_lossy(text)));
    }

    fn translate(&self, text: &str) -> Vec<u8> {
        format!("_{text}").into()
    }

    fn place(&self, place: Place) -> Vec<u8> {
        match place {
            Place::Address => CATALOG.into(),
            Place::Architecture => b"x86_64".into(),
            Place::Systems => self.file("Config/es_systems.cfg").into(),
            place => self.file(&format!("{place:?}")).into(),
        }
    }

    fn system_folders(&self) -> Vec<Vec<u8>> {
        Vec::new()
    }

    fn web(&self) -> Box<dyn Web + '_> {
        Box::new(FakeWeb(self))
    }

    fn core_library(&self, id: &[u8]) -> Vec<u8> {
        [id, b"_libretro.so"].concat()
    }

    /// The expression is the end of the name.
    fn has_match(&self, expression: &[u8], name: &[u8]) -> Option<bool> {
        let end = expression.strip_suffix(b"$")?;
        Some(name.ends_with(end.strip_prefix(b"\\").unwrap_or(end)))
    }

    fn data_folder(&self) -> Vec<u8> {
        Vec::new()
    }

    fn has_program(&self, name: &[u8]) -> bool {
        self.programs.iter().any(|other| other.as_bytes() == name)
    }

    fn run(&self, _: &[&[u8]], on_line: &mut dyn FnMut(&[u8])) -> Option<i32> {
        on_line(b"  50% ");
        on_line(b" ");
        Some(self.code)
    }
}

impl FakeHost {
    fn new(name: &str) -> Self {
        let folder =
            std::env::temp_dir().join(format!("es-installer-{name}-{}", std::process::id()));
        let _ = fs::remove_dir_all(&folder);
        create_folders(&folder).unwrap();
        let mut host = Self::default();
        // with "/" on Windows too, as the folders of ES
        host.folder = folder.to_str().unwrap().replace('\\', "/");
        host
    }

    fn file(&self, name: &str) -> String {
        format!("{}/{name}", self.folder)
    }

    fn has(&self, name: &str) -> bool {
        Path::new(&self.file(name)).exists()
    }

    fn text(&self, name: &str) -> String {
        fs::read_to_string(self.file(name)).unwrap_or_else(|_| "no file".into())
    }

    fn write(&self, name: &str, content: &str) {
        let file = self.file(name);
        fs::create_dir_all(Path::new(&file).parent().unwrap()).unwrap();
        fs::write(file, content).unwrap();
    }

    fn note(&self, text: &str) {
        let text = text.replace(&self.folder, "~");
        self.events.lock().unwrap().push(text);
    }

    fn take(&self) -> Vec<String> {
        std::mem::take(&mut self.events.lock().unwrap())
    }

    /// Returns the checksum of the page.
    fn publish(&self, address: &str, content: &[u8]) -> String {
        let mut sha = Sha256::new();
        sha.update(content);
        let mut pages = self.pages.lock().unwrap();
        pages.insert(format!("https://example.org/{address}"), content.into());
        hex(&sha.digest())
    }

    /// Each emulator: its identifier and its build. The identifier of each core is its name too.
    fn offer(&self, emulators: &[(&str, &str)], cores: &[&str]) {
        let emulators = emulators.iter().map(|(id, build)| {
            let builds = format!(r#"{{"x86_64": [{{{build}}}]}}"#);
            format!(
                r#"{{"id": "{id}", "name": "The {id}", "systems": ["psx"], "builds": {builds}}}"#
            )
        });
        let cores = cores.iter().map(|id| {
            let build = format!(r#"{{"url": "https://example.org/{id}.zip", "version": "2"}}"#);
            format!(r#"{{"id": "{id}", "name": "{id}", "builds": {{"x86_64": {build}}}}}"#)
        });
        let (emulators, cores) = (
            emulators.collect::<Vec<_>>().join(", "),
            cores.collect::<Vec<_>>().join(", "),
        );
        let cores = format!(r#"{{"info": "https://example.org/info", "items": [{cores}]}}"#);
        let json = format!(r#"{{"format": 1, "standalone": [{emulators}], "cores": {cores}}}"#);
        self.publish("catalog.json", json.as_bytes());
    }

    fn run(&self, installer: &Installer, work: Work, id: &str) -> String {
        let result = Job {
            installer,
            host: self,
            report: &mut |text| self.note(&String::from_utf8_lossy(text)),
        }
        .run(work, id.as_bytes());
        let text = result.map_or_else(|text| text, |()| b"ok".into());
        String::from_utf8(text).unwrap().replace(&self.folder, "~")
    }
}

impl Drop for FakeHost {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.folder);
    }
}

fn zip(files: &[(&str, &str)]) -> Vec<u8> {
    let files: Vec<_> = files
        .iter()
        .map(|(name, content)| (name.as_bytes(), content.as_bytes().to_vec()))
        .collect();
    stored_zip(&files).unwrap()
}

fn app_image(sum: &str, version: &str) -> String {
    let url = "https://example.org/pcsx2-1.bin?raw=1";
    format!(r#""type": "appimage", "url": "{url}", "version": "{version}", "sha256": "{sum}""#)
}

fn archive(sum: &str, exec: &str) -> String {
    let url = "https://example.org/duck.ZIP";
    format!(
        r#""type": "archive", "url": "{url}", "version": "3", "sha256": "{sum}", "exec": "{exec}", "portable": "user/""#
    )
}

#[test]
fn an_emulator_is_installed_updated_and_removed() {
    let host = FakeHost::new("appimage");
    let installer = Installer::default();
    let sum = host.publish("pcsx2-1.bin?raw=1", b"program");
    host.offer(&[("pcsx2", &app_image(&sum.to_uppercase(), "1"))], &[]);

    assert_eq!(host.run(&installer, Work::InstallEmulator, "pcsx2"), "ok");
    assert_eq!(
        host.take(),
        [
            "_Downloading The pcsx2",
            "_Downloading The pcsx2 >>> 50 %",
            "_Checking The pcsx2",
            "_Extracting The pcsx2"
        ]
    );
    assert_eq!(host.text("Emulators/pcsx2/pcsx2.AppImage"), "program");
    assert!(!host.has("Cache/catalog/pcsx2-pcsx2-1.bin"));
    assert!(host.text("Config/es_systems_psx.cfg").contains("pcsx2"));
    let items = installer.installed(&host);
    let item = &items.emulators[&b"pcsx2"[..]];
    assert_eq!(
        (&item.kind[..], &item.version[..]),
        (&b"appimage"[..], &b"1"[..])
    );
    let program = host.file("Emulators/pcsx2/pcsx2.AppImage");
    assert_eq!(item.command, [program.into_bytes()]);

    // its own files stay with the next version
    host.write("Emulators/pcsx2/saves/one.sav", "mine");
    assert!(installer.has_own_files(&host, b"pcsx2"));
    let sum = host.publish("pcsx2-1.bin?raw=1", b"program 2");
    host.offer(&[("pcsx2", &app_image(&sum, "2"))], &[]);
    installer.fetch(&host, &mut |_| {}).unwrap();
    assert_eq!(host.run(&installer, Work::InstallEmulator, "pcsx2"), "ok");
    assert_eq!(host.text("Emulators/pcsx2/pcsx2.AppImage"), "program 2");
    assert_eq!(host.text("Emulators/pcsx2/saves/one.sav"), "mine");

    assert_eq!(host.run(&installer, Work::UninstallEmulator, "pcsx2"), "ok");
    assert!(host.take().ends_with(&["_Removing pcsx2".to_string()]));
    assert!(!host.has("Emulators/pcsx2/pcsx2.AppImage"));
    assert!(host.has("Emulators/pcsx2/saves/one.sav"));
    assert!(!host.has("Config/es_systems_psx.cfg"));
    assert_eq!(installer.installed(&host), Items::default());
    let result = host.run(&installer, Work::EraseEmulator, "pcsx2");
    assert_eq!(result, "_Not installed by EmulationStation");
}

#[test]
fn a_wrong_emulator_leaves_nothing() {
    let host = FakeHost::new("wrong");
    let installer = Installer::default();
    let good = host.publish("duck.ZIP", &zip(&[("duck.exe", "program")]));
    let install = |build: &str| {
        host.offer(&[("duck", build)], &[]);
        installer.fetch(&host, &mut |_| {}).unwrap();
        let result = host.run(&installer, Work::InstallEmulator, "duck");
        assert!(!host.has("Emulators/duck") && !host.has("Emulators/duck.new"));
        assert!(!host.has("Cache/catalog/duck-duck.ZIP"));
        result
    };
    let damaged = "0".repeat(64);
    assert_eq!(
        install(&archive(&damaged, ".exe$")),
        "_The downloaded file is corrupted"
    );
    assert_eq!(install(&archive(&good, "(")), "bad exec pattern");
    assert_eq!(
        install(&archive(&good, "other$")),
        "_The archive does not contain the emulator"
    );
    let broken = host.publish("duck.ZIP", b"not an archive");
    assert_eq!(
        install(&archive(&broken, ".exe$")),
        "_Cannot extract the archive"
    );
    host.pages
        .lock()
        .unwrap()
        .remove("https://example.org/duck.ZIP");
    host.take();
    assert_eq!(install(&archive(&good, ".exe$")), "_Download failed");
    assert!(host
        .take()
        .contains(&"Error Catalog: cannot download https://example.org/duck.ZIP: offline".into()));

    assert_eq!(
        host.run(&installer, Work::InstallEmulator, "../duck"),
        "bad id"
    );
    let result = host.run(&installer, Work::InstallEmulator, "other");
    assert_eq!(result, "_Not in the catalog for this machine");
}

#[test]
fn an_archive_stays_in_its_folder() {
    let host = FakeHost::new("archive");
    let installer = Installer::default();
    let files = [
        ("Duck 1/bin/duck.exe", "program"),
        ("Duck 1/readme.txt", "text"),
        ("../out.txt", "out"),
    ];
    let sum = host.publish("duck.ZIP", &zip(&files));
    host.offer(&[("duck", &archive(&sum, "duck.exe$"))], &[]);
    assert_eq!(host.run(&installer, Work::InstallEmulator, "duck"), "ok");
    assert_eq!(host.text("Emulators/duck/bin/duck.exe"), "program");
    assert!(host.has("Emulators/duck/readme.txt") && host.has("Emulators/duck/user"));
    assert!(!host.has("Emulators/out.txt"));
    let items = installer.installed(&host);
    let command = &items.emulators[&b"duck"[..]].command;
    assert_eq!(
        *command,
        [host.file("Emulators/duck/bin/duck.exe").into_bytes()]
    );
}

#[test]
fn tar_extracts_the_other_archives() {
    let mut host = FakeHost::new("tar");
    let sum = host.publish("duck.7z", b"content");
    let build = archive(&sum, ".exe$").replace("duck.ZIP", "duck.7z");
    host.offer(&[("duck", &build)], &[]);
    let installer = Installer::default();
    // it says that it did it
    let result = host.run(&installer, Work::InstallEmulator, "duck");
    assert_eq!(result, "_The archive does not contain the emulator");
    let line = "-xf ~/Cache/catalog/duck-duck.7z -C ~/Emulators/duck.new --no-same-owner";
    assert!(host.take().iter().any(|event| event.ends_with(line)));
    host.code = 2;
    let result = host.run(&installer, Work::InstallEmulator, "duck");
    assert_eq!(result, "_Cannot extract the archive");
}

#[test]
fn flatpak() {
    let mut host = FakeHost::new("flatpak");
    host.offer(
        &[("eden", r#""type": "flatpak", "ref": "org.example.eden""#)],
        &[],
    );
    let result = host.run(&Installer::default(), Work::InstallEmulator, "eden");
    assert_eq!(result, "_Needs Flatpak, which is not installed");

    host.programs.push("flatpak");
    let installer = Installer::default();
    assert_eq!(host.run(&installer, Work::InstallEmulator, "eden"), "ok");
    assert_eq!(
        host.take(),
        [
            "_Installing The eden (Flatpak)",
            "Info Catalog: running flatpak remote-add --user --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo",
            "Debug Catalog: 50%",
            "Info Catalog: running flatpak install --user --noninteractive -y flathub org.example.eden",
            "Debug Catalog: 50%",
            "The eden : 50%"
        ]
    );
    let items = installer.installed(&host);
    let item = &items.emulators[&b"eden"[..]];
    assert_eq!(item.command.join(&b' '), b"flatpak run org.example.eden");
    assert_eq!(
        (&item.reference[..], &item.path[..]),
        (&b"org.example.eden"[..], &b""[..])
    );

    host.code = 1;
    let result = host.run(&installer, Work::InstallEmulator, "eden");
    assert_eq!(result, "_Flatpak installation failed");
    // it is still there, unless the player removed it
    let own = host.file("Home/.local/share/flatpak/app/org.example.eden");
    create_folders(Path::new(&own)).unwrap();
    assert!(files::has_flatpak_application(&host, b"org.example.eden"));
    let result = host.run(&installer, Work::UninstallEmulator, "eden");
    assert_eq!(result, "_Flatpak uninstallation failed");
    assert!(!installer.installed(&host).emulators.is_empty());
    fs::remove_dir(own).unwrap();
    host.take();
    assert_eq!(host.run(&installer, Work::UninstallEmulator, "eden"), "ok");
    assert!(host.take().contains(
        &"Info Catalog: running flatpak uninstall --user --noninteractive -y org.example.eden"
            .into()
    ));
    host.write(
        "Emulators/installed.json",
        r#"{"emulators": {"eden": {"type": "flatpak", "ref": "--all"}}}"#,
    );
    let result = host.run(&installer, Work::UninstallEmulator, "eden");
    assert_eq!(result, "bad flatpak ref");
}

#[test]
fn cores_and_what_describes_them() {
    let host = FakeHost::new("cores");
    let installer = Installer::default();
    host.offer(&[], &["mgba", "other"]);
    let files = [
        ("mgba_libretro.so", "core"),
        ("sub/mgba_libretro.so", "no"),
        ("a.txt", ""),
    ];
    host.publish("mgba.zip", &zip(&files));
    host.publish("other.zip", &zip(&files));
    host.publish(
        "info",
        &zip(&[("mgba_libretro.info", "about"), ("a.txt", "")]),
    );

    assert_eq!(host.run(&installer, Work::InstallCore, "mgba"), "ok");
    assert_eq!(host.text("Cores/mgba_libretro.so"), "core");
    assert_eq!(host.text("Cores/info/mgba_libretro.info"), "about");
    assert!(!host.has("Cores/info/a.txt"));
    for left in ["mgba.core", "mgba_libretro.so.zip", "info.zip"] {
        assert!(!host.has(&format!("Cache/catalog/{left}")), "{left}");
    }
    let shown = host.take();
    assert!(shown.contains(&"_Downloading core info".into()));
    // the second time they are there
    assert_eq!(host.run(&installer, Work::InstallCore, "mgba"), "ok");
    assert!(!host.take().contains(&"_Downloading core info".into()));

    let result = host.run(&installer, Work::InstallCore, "other");
    assert_eq!(result, "_The archive does not contain the core");
    let result = host.run(&installer, Work::InstallCore, "none");
    assert_eq!(result, "_Not in the catalog for this machine");

    let state = |version: &str, installed: Option<&str>| {
        let installed = installed.map(str::as_bytes);
        installer.core_state(&host, b"no-such-core", version.as_bytes(), installed)
    };
    assert_eq!(state("2", None), State::Available);
    assert_eq!(state("2", Some("1")), State::UpdateAvailable);

    // whoever removed it
    fs::remove_file(host.file("Cores/mgba_libretro.so")).unwrap();
    assert_eq!(host.run(&installer, Work::UninstallCore, "mgba"), "ok");
    let result = host.run(&installer, Work::UninstallCore, "mgba");
    assert_eq!(result, "_Not installed by EmulationStation");
}

#[test]
fn the_last_catalog_is_used_without_network() {
    let host = FakeHost::new("fetch");
    let installer = Installer::default();
    let mut count = 0;
    let mut fetch = |installer: &Installer| {
        let result = installer.fetch(&host, &mut |catalog| count = catalog.cores.len());
        let error = result.err().unwrap_or_default();
        (count, String::from_utf8(error).unwrap())
    };
    assert_eq!(
        fetch(&installer),
        (0, "_Cannot download the catalog".into())
    );
    host.offer(&[], &["mgba"]);
    assert_eq!(fetch(&installer), (1, String::new()));
    host.pages.lock().unwrap().clear();
    host.take();
    assert_eq!(fetch(&Installer::default()), (1, String::new()));
    let line = format!("Warning Catalog: cannot download {CATALOG}: offline, using the last copy");
    assert_eq!(host.take(), [line]);

    // a catalog that ES cannot read does not replace the last one
    host.publish("catalog.json", b"{}");
    assert_eq!(fetch(&installer), (1, "no format".into()));
    let line = format!("Error Catalog: {CATALOG} is not usable: no format");
    assert_eq!(host.take(), [line]);
    assert!(host.text("Cache/catalog/catalog.json").contains("mgba"));
    let result = host.run(&installer, Work::InstallCore, "mgba");
    assert_eq!(result, "_Download failed");
}

#[test]
fn the_folder_of_es_was_moved() {
    let host = FakeHost::new("moved");
    let installer = Installer::default();
    let old = r#"{"type": "appimage", "path": "/old/pcsx2", "command": ["/old/pcsx2/a", "--x"]}"#;
    let other = r#"{"type": "flatpak", "ref": "org.a", "command": ["flatpak"]}"#;
    host.write(
        "Emulators/installed.json",
        &format!(r#"{{"emulators": {{"pcsx2": {old}, "eden": {other}}}}}"#),
    );
    let before = host.text("Emulators/installed.json");
    let moved = host.file("Emulators/pcsx2/a").into_bytes();
    let items = installer.installed(&host);
    assert_eq!(
        items.emulators[&b"pcsx2"[..]].command,
        [moved, b"--x".into()]
    );
    assert_eq!(items.emulators[&b"eden"[..]].command, [b"flatpak"]);
    assert_eq!(host.text("Emulators/installed.json"), before);

    installer.follow_moved_folder(&host);
    assert_eq!(
        host.take(),
        ["Info Catalog: pcsx2 is now in ~/Emulators/pcsx2"]
    );
    let after = host.text("Emulators/installed.json");
    assert!(after.contains(&host.file("Emulators/pcsx2/a")) && !after.contains("/old"));
    installer.follow_moved_folder(&host);
    assert!(host.take().is_empty());

    host.write("Emulators/installed.json", "{");
    assert_eq!(installer.installed(&host), Items::default());
}

#[test]
fn emulators_of_the_system() {
    let mut host = FakeHost::new("system");
    host.programs.push("pcsx2-qt");
    let installer = Installer::default();
    let builds = [(Kind::AppImage, &b"2"[..], &b""[..])];
    let state = |binaries: &[&[u8]], installed| {
        installer.emulator_state(&host, &builds, binaries, installed)
    };
    assert_eq!(state(&[b"a", b"pcsx2-qt"], None), State::System);
    assert_eq!(state(&[b"a"], None), State::Available);
    let installed = Some((&b"appimage"[..], &b"1"[..]));
    assert_eq!(state(&[b"pcsx2-qt"], installed), State::UpdateAvailable);
    assert!(!installer.has_flatpak(&host));
    assert!(!installer.has_own_files(&host, b"../x"));
    assert!(!installer.lacks_visual_cpp(&host, b"pcsx2"));
}

#[test]
fn visual_cpp() {
    let mut host = FakeHost::new("visual");
    let installer = Installer::default();
    let result = host.run(&installer, Work::InstallVisualCpp, "");
    assert_eq!(result, "_Download failed");
    host.pages.lock().unwrap().insert(
        "https://aka.ms/vs/17/release/vc_redist.x64.exe".into(),
        Vec::new(),
    );
    host.take();
    assert_eq!(host.run(&installer, Work::InstallVisualCpp, ""), "ok");
    let shown = host.take();
    assert!(shown.contains(&"_Installing Microsoft Visual C++".into()));
    assert!(shown.contains(
        &"Info Catalog: running ~/Cache/catalog/vc_redist.x64.exe /install /passive /norestart"
            .into()
    ));
    assert!(!host.has("Cache/catalog/vc_redist.x64.exe"));
    host.code = 1602;
    let result = host.run(&installer, Work::InstallVisualCpp, "");
    assert_eq!(result, "_Microsoft Visual C++ was not installed");
}
