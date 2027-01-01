//! Pure rules of the system API: the screen backlight, the version, the disk, the lists of resources and the themes.

use crate::numbers::to_integer;
use crate::xml_tree::Tree;

/// The percentage of a screen backlight that goes from 0 to `max`.
pub fn screen_percent(value: i32, max: i32) -> i32 {
    ((value as f32 / max as f32) * 100.0 + 0.5) as u32 as i32
}

/// What to write in the backlight file for a percentage between 1 and 100. None when `max` is 0.
pub fn screen_value(percent: i32, max: i32) -> Option<Vec<u8>> {
    if max == 0 {
        return None;
    }
    let percent = percent.clamp(1, 100);
    let value = ((percent as f32 / 100.0) * max as f32 + 0.5) as u32;
    Some(format!("{value}\n").into_bytes())
}

/// The name of the application, from `about.info`: what is before the version.
pub fn application_name(about_info: &[u8], version: &[u8]) -> Vec<u8> {
    let info: Vec<u8> = about_info
        .iter()
        .copied()
        .filter(|byte| *byte != b'\r' && *byte != b'\n')
        .collect();
    for needle in [
        [b" V".as_slice(), version].concat(),
        [b" ".as_slice(), version].concat(),
        version.to_vec(),
    ] {
        if needle.is_empty() {
            return Vec::new();
        }
        if let Some(cut) = info.windows(needle.len()).position(|part| part == needle) {
            return info[..cut].to_vec();
        }
    }
    info
}

/// The version read from a file, without its line ends.
pub fn version_text(text: &[u8]) -> Vec<u8> {
    text.iter()
        .copied()
        .filter(|byte| *byte != b'\r' && *byte != b'\n')
        .collect()
}

/// The text of the space used of a disk, or `N/A` when its size is not known.
pub fn free_space_info(used: u64, total: u64) -> Vec<u8> {
    if total == 0 {
        return b"N/A".to_vec();
    }
    let percent = used.saturating_mul(100) / total;
    let used_mb = used / (1024 * 1024);
    let total_mb = total / (1024 * 1024);
    format!(
        "{}/{} ({}%)",
        crate::files::size_text(used_mb, 1),
        crate::files::size_text(total_mb, 1),
        percent
    )
    .into_bytes()
}

/// The name that the machine has for itself, or `127.0.0.1` when the setting is empty.
pub fn hosts_name(setting: &[u8]) -> Vec<u8> {
    if setting.is_empty() {
        b"127.0.0.1".to_vec()
    } else {
        setting.to_vec()
    }
}

/// The name of a shader in the list: the path relative to its folder, without its extension.
pub fn shader_name(folder: &[u8], file: &[u8]) -> Option<Vec<u8>> {
    let extension = crate::path::extension(file, true);
    if extension != b".slangp" && extension != b".glslp" {
        return None;
    }
    let relative = crate::path::create_relative(file, folder, b"");
    let relative = relative.strip_prefix(b"./").unwrap_or(&relative);
    Some(relative[..relative.len() - extension.len()].to_vec())
}

/// The names of the videos filters or of the sounds of a list of files.
pub fn media_name<'a>(file: &'a [u8], extension: &[u8]) -> Option<&'a [u8]> {
    let name = crate::path::file_name(file);
    let dot = name.iter().rposition(|byte| *byte == b'.');
    let end = match dot {
        Some(dot) => &name[dot + 1..],
        None => name,
    };
    if end != extension {
        return None;
    }
    match dot {
        Some(dot) => Some(&name[..dot]),
        None => Some(name),
    }
}

/// The shaders of these `(folder, file)` pairs, sorted and once each.
pub fn shader_names(files: &[(&[u8], &[u8])]) -> Vec<Vec<u8>> {
    let mut names: Vec<Vec<u8>> = files
        .iter()
        .filter_map(|(folder, file)| shader_name(folder, file))
        .collect();
    names.sort_unstable();
    names.dedup();
    names
}

/// The names of the files with this extension, sorted and once each.
pub fn media_names(files: &[&[u8]], extension: &[u8]) -> Vec<Vec<u8>> {
    let mut names: Vec<Vec<u8>> = files
        .iter()
        .filter_map(|file| media_name(file, extension).map(<[u8]>::to_vec))
        .collect();
    names.sort_unstable();
    names.dedup();
    names
}

/// The executables that a script of the system needs in `/usr/bin`, or an empty list when its support is decided
/// otherwise.
pub fn script_executables(script: i32) -> Vec<&'static [u8]> {
    match script {
        6 => vec![b"kodi"],
        3 => vec![b"batocera-resolution"],
        4 => vec![b"batocera-systems"],
        5 => vec![b"7zr"],
        12 => vec![b"pdftoppm", b"pdfinfo"],
        17 => vec![b"batocera-padsinfo"],
        14 => vec![b"evmapy"],
        26 => vec![b"batocera-version"],
        29 => vec![b"batocera-planemode"],
        32 => vec![b"batocera-nfc"],
        _ => Vec::new(),
    }
}

/// The default address of the themes of the catalog.
pub const DEFAULT_THEMES_URL: &[u8] =
    b"https://raw.githubusercontent.com/JyuHo/es-re-catalog/main/themes.json";

/// The address of the themes: the setting when it is not empty.
pub fn themes_url(setting: &[u8]) -> Vec<u8> {
    if setting.is_empty() {
        DEFAULT_THEMES_URL.to_vec()
    } else {
        setting.to_vec()
    }
}

/// The folder names of an installed theme: the two names that a download can give it, then its own name.
pub fn theme_folder_names(theme_name: &[u8], url: &[u8]) -> Vec<Vec<u8>> {
    let file = crate::path::file_name(url);
    vec![
        file.to_vec(),
        [file, b"-master"].concat(),
        theme_name.to_vec(),
    ]
}

/// The folder where a theme is installed.
pub fn theme_install_folder(user: &[u8], themes: &[u8], media: &[u8]) -> Vec<u8> {
    if !user.is_empty() {
        user.to_vec()
    } else if !themes.is_empty() {
        themes.to_vec()
    } else {
        [media, b"/themes"].concat()
    }
}

/// A folder where a downloaded theme may have been extracted.
pub fn theme_extracted_folder(
    base: &[u8],
    theme_file_name: &[u8],
    branch: &[u8],
    with_branch: bool,
) -> Vec<u8> {
    if with_branch {
        [base, b"/", theme_file_name, b"-", branch].concat()
    } else {
        [base, b"/", theme_file_name].concat()
    }
}

/// A folder of an installed theme that can be removed.
pub fn theme_uninstall_folder(
    install_folder: &[u8],
    theme_file_name: &[u8],
    with_master: bool,
) -> Vec<u8> {
    if with_master {
        [install_folder, b"/", theme_file_name, b"-master"].concat()
    } else {
        [install_folder, b"/", theme_file_name].concat()
    }
}

/// Whether configuring Wi-Fi has to connect to the saved network.
pub fn wifi_needs_connect(ssid: &[u8], connected: &[u8]) -> bool {
    !ssid.is_empty() && ssid != connected
}

/// The command of an LED effect mode, or nothing for the static colors.
pub fn led_mode_command(mode: &[u8]) -> Option<Vec<u8>> {
    match mode {
        b"rainbow" | b"chroma" | b"pulse" => {
            Some([&b"batocera-led-handheld "[..], mode, b" &"].concat())
        }
        _ => None,
    }
}

/// Whether the mode of the lights runs an effect of the script.
pub fn led_mode_is_effect(mode: &[u8]) -> bool {
    matches!(mode, b"rainbow" | b"chroma" | b"pulse")
}

/// A pad of `batocera-padsinfo`, from the attributes of its `<pad>`.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Pad {
    pub device: Vec<u8>,
    pub id: i32,
    pub name: Vec<u8>,
    pub battery: i32,
    pub status: Vec<u8>,
    pub path: Vec<u8>,
}

/// The pads of a `<pads>` element, in order. A missing text is empty and a missing number is 0; `toInteger` reads them
/// as `Utils::String::toInteger` does.
pub fn pads_info(tree: &Tree, root: u32) -> Vec<Pad> {
    let mut pads = Vec::new();
    let mut node = tree.first_child(root);
    while node != 0 {
        if tree.name(node) == b"pad" {
            let number = |name: &[u8]| tree.attribute(node, name).map_or(0, to_integer);
            let text = |name: &[u8]| tree.attribute(node, name).unwrap_or_default().to_vec();
            pads.push(Pad {
                device: text(b"device"),
                id: number(b"id"),
                name: text(b"name"),
                battery: number(b"battery"),
                status: text(b"status"),
                path: text(b"path"),
            });
        }
        node = tree.next(node);
    }
    pads
}

/// Whether changing the colors of the lights is allowed in this mode. Turning them off is always allowed.
pub fn led_colors_allowed(mode: &[u8], red: i32, green: i32, blue: i32) -> bool {
    if red == 0 && green == 0 && blue == 0 {
        return true;
    }
    !matches!(mode, b"rainbow" | b"chroma" | b"pulse")
}

/// Whether the lights of the console are enabled by the setting.
pub fn led_enabled(setting: &[u8]) -> bool {
    setting != b"0"
}

/// The color of the settings, or the default `255 0 165` when there is none.
pub fn led_setting_color(setting: &[u8]) -> crate::led::Color {
    if setting.is_empty() {
        return [255, 0, 165];
    }
    crate::led::read(setting).unwrap_or([255, 0, 165])
}

/// The address of the machine that a platform query gave, or `NOT CONNECTED`.
pub fn ip_address(result: &[u8]) -> Vec<u8> {
    if result.is_empty() {
        b"NOT CONNECTED".to_vec()
    } else {
        result.to_vec()
    }
}

/// Whether a platform address says that the machine is connected.
pub fn ip_connected(address: &[u8]) -> bool {
    address != b"NOT CONNECTED"
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn backlight() {
        assert_eq!(screen_percent(128, 255), 50);
        assert_eq!(screen_percent(255, 255), 100);
        assert_eq!(screen_percent(0, 255), 0);
        assert_eq!(screen_value(50, 255), Some(b"128\n".to_vec()));
        assert_eq!(screen_value(100, 255), Some(b"255\n".to_vec()));
        assert_eq!(screen_value(0, 255), Some(b"3\n".to_vec()));
        assert_eq!(screen_value(150, 255), Some(b"255\n".to_vec()));
        assert_eq!(screen_value(50, 0), None);
    }

    #[test]
    fn name_of_the_application() {
        assert_eq!(
            application_name(b"EmulationStation V4.0.2\r\n", b"4.0.2"),
            b"EmulationStation"
        );
        assert_eq!(application_name(b"Batocera 40", b"40"), b"Batocera");
        assert_eq!(
            application_name(b"EmulationStation", b"4.0.2"),
            b"EmulationStation"
        );
        assert_eq!(application_name(b"  V4", b"4"), b" ");
        assert_eq!(application_name(b"", b"4"), b"");
    }
    #[test]
    fn versions_and_disks() {
        assert_eq!(version_text(b"4.0.2\r\n"), b"4.0.2");
        assert_eq!(version_text(b"a\nb\rc"), b"abc");
        assert_eq!(free_space_info(0, 0), b"N/A");
        assert_eq!(
            free_space_info(50 * 1024 * 1024, 100 * 1024 * 1024),
            b"50.00 MB/100.00 MB (50%)"
        );
        assert_eq!(
            free_space_info(1024 * 1024 * 1024, 2 * 1024 * 1024 * 1024),
            b"1.00 GB/2.00 GB (50%)"
        );
        assert_eq!(hosts_name(b""), b"127.0.0.1");
        assert_eq!(hosts_name(b"es"), b"es");
    }

    #[test]
    fn lists_of_resources() {
        assert_eq!(
            shader_name(b"/shaders", b"/shaders/a/b.slangp"),
            Some(b"a/b".to_vec())
        );
        assert_eq!(
            shader_name(b"/shaders", b"/shaders/x.glslp"),
            Some(b"x".to_vec())
        );
        assert_eq!(shader_name(b"/shaders", b"/shaders/x.txt"), None);
        assert_eq!(
            shader_name(b"/shaders/", b"/shaders/sub/x.glslp"),
            Some(b"sub/x".to_vec())
        );
        let files: [(&[u8], &[u8]); 3] = [
            (b"/a", b"/a/z.glslp"),
            (b"/a", b"/a/a.slangp"),
            (b"/b", b"/b/z.glslp"),
        ];
        assert_eq!(shader_names(&files), [b"a".to_vec(), b"z".to_vec()]);
        assert_eq!(
            media_names(
                &[b"/a/x.filt", b"/b/y.filt", b"/a/z.ogg", b"/a/.filt"],
                b"filt"
            ),
            [b"".to_vec(), b"x".to_vec(), b"y".to_vec()]
        );
        assert_eq!(media_name(b"/a/filt", b"filt"), Some(&b"filt"[..]));
        assert_eq!(media_name(b"/a/sound.ogg", b"ogg"), Some(&b"sound"[..]));
        assert_eq!(media_name(b"/a/sound.ogg", b"filt"), None);
    }

    #[test]
    fn scripts_and_themes() {
        assert_eq!(script_executables(6), [b"kodi".as_slice()]);
        assert_eq!(
            script_executables(12),
            [b"pdftoppm".as_slice(), b"pdfinfo".as_slice()]
        );
        assert!(script_executables(0).is_empty());
        assert_eq!(themes_url(b""), DEFAULT_THEMES_URL);
        assert_eq!(themes_url(b"u"), b"u");
        assert_eq!(
            theme_folder_names(b"My Theme", b"https://a/x.zip"),
            [
                b"x.zip".to_vec(),
                b"x.zip-master".to_vec(),
                b"My Theme".to_vec()
            ]
        );
        assert_eq!(theme_install_folder(b"/u", b"/t", b"/m"), b"/u");
        assert_eq!(theme_install_folder(b"", b"/t", b"/m"), b"/t");
        assert_eq!(theme_install_folder(b"", b"", b"/m"), b"/m/themes");
        assert_eq!(
            theme_extracted_folder(b"/tmp", b"x", b"main", true),
            b"/tmp/x-main"
        );
        assert_eq!(
            theme_extracted_folder(b"/tmp", b"x", b"main", false),
            b"/tmp/x"
        );
        assert_eq!(
            theme_uninstall_folder(b"/themes", b"x", false),
            b"/themes/x"
        );
        assert_eq!(
            theme_uninstall_folder(b"/themes", b"x", true),
            b"/themes/x-master"
        );
        assert!(!wifi_needs_connect(b"", b"a"));
        assert!(!wifi_needs_connect(b"a", b"a"));
        assert!(wifi_needs_connect(b"a", b"b"));
        assert!(!led_colors_allowed(b"rainbow", 1, 0, 0));
        assert!(led_colors_allowed(b"rainbow", 0, 0, 0));
        assert!(led_colors_allowed(b"", 1, 0, 0));
        assert!(!led_enabled(b"0"));
        assert!(led_enabled(b"1") && led_enabled(b""));
        assert_eq!(led_setting_color(b""), [255, 0, 165]);
        assert_eq!(led_setting_color(b"1 2 3"), [1, 2, 3]);
    }
    #[test]
    fn addresses() {
        assert_eq!(ip_address(b""), b"NOT CONNECTED");
        assert_eq!(ip_address(b"192.168.1.2"), b"192.168.1.2");
        assert!(!ip_connected(b"NOT CONNECTED"));
        assert!(ip_connected(b"192.168.1.2"));
    }

    #[test]
    fn modes_and_pads() {
        assert_eq!(
            led_mode_command(b"rainbow"),
            Some(b"batocera-led-handheld rainbow &".to_vec())
        );
        assert_eq!(
            led_mode_command(b"pulse"),
            Some(b"batocera-led-handheld pulse &".to_vec())
        );
        assert_eq!(led_mode_command(b"static"), None);
        assert!(led_mode_is_effect(b"chroma"));
        assert!(!led_mode_is_effect(b"static"));

        let (tree, error) = Tree::parse(
            b"<pads><pad device='/dev/a' id='2' name='Pad' battery='80' status='ok'/>              <other/><pad id=' 12x'/></pads>"
                .to_vec(),
            false,
        );
        assert!(error.is_none());
        let root = tree.child(0, b"pads");
        let pads = pads_info(&tree, root);
        assert_eq!(pads.len(), 2);
        assert_eq!(pads[0].device, b"/dev/a");
        assert_eq!(pads[0].id, 2);
        assert_eq!(pads[0].name, b"Pad");
        assert_eq!(pads[0].battery, 80);
        assert_eq!(pads[0].status, b"ok");
        assert_eq!(pads[0].path, b"");
        assert_eq!(pads[1].id, 0);
        assert_eq!(pads[1].battery, 0);
        assert!(pads_info(&tree, 0).is_empty());
    }
}
