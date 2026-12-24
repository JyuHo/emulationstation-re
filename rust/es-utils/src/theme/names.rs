//! The elements of the themes and the kinds of their properties.

use super::value::Kind::{self, Bool, Color, Float, Pair, Path, Rect, Text};
use std::borrow::Cow;

/// The names of the properties, by kind.
pub type Properties = &'static [(Kind, &'static [&'static str])];

#[rustfmt::skip]
const ELEMENTS: &[(&str, Properties)] = &[
    ("splash", &[
        (Color, &["backgroundColor"]),
    ]),
    ("control", &[
        (Rect, &["clipRect"]),
        (Pair, &["pos", "size", "scaleOrigin", "rotationOrigin", "offset"]),
        (Float, &["x", "y", "h", "w", "scale", "rotation", "opacity", "zIndex", "offsetX", "offsetY"]),
        (Bool, &["visible", "clipChildren"]),
    ]),
    ("stackpanel", &[
        (Pair, &["pos", "size"]),
        (Text, &["orientation"]),
        (Float, &["x", "y", "h", "w", "separator", "opacity", "zIndex"]),
        (Bool, &["reverse", "visible", "clipChildren"]),
    ]),
    ("rectangle", &[
        (Rect, &["padding"]),
        (Pair, &["pos", "size"]),
        (Text, &["gradientType"]),
        (Color, &["color", "colorEnd", "borderColor", "innerShadowColor", "outerShadowColor"]),
        (Float, &[
            "x", "y", "h", "w", "borderSize", "roundCorners", "innerShadowSize", "outerShadowSize",
            "opacity", "zIndex",
        ]),
        (Bool, &["visible", "clipChildren"]),
    ]),
    ("screenshader", &[
        (Rect, &["clipRect"]),
        (Pair, &["pos", "size"]),
        (Path, &["path"]),
        (Float, &["zIndex"]),
        (Bool, &["visible"]),
    ]),
    ("shader", &[]),
    ("image", &[
        (Rect, &["padding", "clipRect"]),
        (Pair, &[
            "pos", "size", "scaleOrigin", "offset", "maxSize", "minSize", "origin", "rotationOrigin",
            "reflexion",
        ]),
        (Path, &["path", "default"]),
        (Text, &["gradientType", "horizontalAlignment", "verticalAlignment", "onclick"]),
        (Color, &["color", "colorEnd"]),
        (Float, &[
            "x", "y", "h", "w", "scale", "offsetX", "offsetY", "rotation", "roundCorners", "opacity",
            "saturation", "zIndex",
        ]),
        (Bool, &[
            "tile", "visible", "reflexionOnFrame", "flipX", "flipY", "autoFade", "linearSmooth",
            "shared",
        ]),
    ]),
    ("imagegrid", &[
        (Rect, &["padding"]),
        (Pair, &["pos", "size", "scaleOrigin", "margin", "autoLayout"]),
        (Path, &["gameImage", "folderImage", "logoBackgroundImage", "scrollSound"]),
        (Text, &[
            "imageSource", "scrollDirection", "scrollbarAlignment", "groupBy", "groupsAtStart",
            "groupsAtEnd", "sortBy", "centerSelection",
        ]),
        (Color, &["scrollbarColor"]),
        (Float, &[
            "x", "y", "h", "w", "scale", "opacity", "cellProportion", "autoLayoutSelectedZoom",
            "zIndex", "showVideoAtDelay", "scrollbarSize", "scrollbarCorner", "groupHeight",
            "groupSpacing",
        ]),
        (Bool, &["animateSelection", "groupBands", "sortDescending", "scrollLoop"]),
    ]),
    ("gridtile", &[
        (Rect, &["padding"]),
        (Pair, &["size", "backgroundCornerSize", "reflexion"]),
        (Path, &["backgroundImage"]),
        (Text, &["selectionMode", "imageSizeMode"]),
        (Color, &["imageColor", "backgroundColor", "backgroundCenterColor", "backgroundEdgeColor"]),
    ]),
    ("clock", &[]),
    ("networkIcon", &[
        (Path, &["networkIcon", "planemodeIcon"]),
    ]),
    ("webimage", &[
        (Text, &["path"]),
    ]),
    ("batteryText", &[]),
    ("batteryIcon", &[
        (Path, &["incharge", "full", "at75", "at50", "at25", "empty"]),
    ]),
    ("text", &[
        (Rect, &["clipRect", "padding"]),
        (Pair, &[
            "pos", "size", "offset", "scaleOrigin", "origin", "rotationOrigin", "reflexion",
            "glowOffset",
        ]),
        (Path, &["fontPath"]),
        (Text, &[
            "text", "alignment", "verticalAlignment", "value", "multiLine", "autoScroll", "onclick",
        ]),
        (Color, &["backgroundColor", "color", "extraTextColor", "glowColor"]),
        (Float, &[
            "offsetX", "offsetY", "x", "y", "h", "w", "scale", "opacity", "rotation", "fontSize",
            "lineSpacing", "letterSpacing", "glowSize", "autoScrollDelay", "autoScrollSpeed", "zIndex",
        ]),
        (Bool, &[
            "emptyTextDefaults", "forceUppercase", "reflexionOnFrame", "singleLineScroll", "visible",
        ]),
    ]),
    ("textlist", &[
        (Pair, &["pos", "size", "scaleOrigin", "rotationOrigin", "origin", "glowOffset"]),
        (Path, &["selectorImagePath", "fontPath", "scrollSound"]),
        (Text, &["selectorGradientType", "alignment", "scrollbarAlignment"]),
        (Color, &[
            "selectorColor", "selectorColorEnd", "selectedColor", "primaryColor", "secondaryColor",
            "scrollbarColor", "glowColor", "extraTextColor", "extraTextSelectedColor",
        ]),
        (Float, &[
            "x", "y", "h", "w", "scale", "opacity", "rotation", "selectorHeight", "selectorOffsetY",
            "fontSize", "horizontalMargin", "lineSpacing", "lines", "scrollbarSize", "scrollbarCorner",
            "glowSize", "zIndex",
        ]),
        (Bool, &["selectorImageTile", "forceUppercase"]),
    ]),
    ("container", &[
        (Rect, &["padding"]),
        (Pair, &["pos", "size", "origin", "scaleOrigin"]),
        (Float, &["x", "y", "h", "w", "scale", "opacity", "zIndex"]),
        (Bool, &["visible", "clipChildren"]),
    ]),
    ("ninepatch", &[
        (Rect, &["padding"]),
        (Pair, &["pos", "size", "scaleOrigin", "rotationOrigin", "cornerSize"]),
        (Path, &["path"]),
        (Color, &["color", "centerColor", "edgeColor", "animateColor"]),
        (Float, &["x", "y", "h", "w", "scale", "opacity", "rotation", "animateColorTime", "zIndex"]),
        (Bool, &["visible"]),
    ]),
    ("datetime", &[
        (Pair, &["pos", "size", "scaleOrigin", "origin", "rotationOrigin"]),
        (Path, &["fontPath"]),
        (Text, &["alignment", "value", "format"]),
        (Color, &["backgroundColor", "color"]),
        (Float, &[
            "x", "y", "h", "w", "scale", "opacity", "rotation", "fontSize", "lineSpacing",
            "letterSpacing", "zIndex",
        ]),
        (Bool, &["forceUppercase", "displayRelative", "visible"]),
    ]),
    ("rating", &[
        (Rect, &["clipRect", "padding"]),
        (Pair, &["pos", "size", "offset", "scaleOrigin", "origin", "rotationOrigin"]),
        (Path, &["filledPath", "unfilledPath"]),
        (Text, &["horizontalAlignment"]),
        (Color, &["color", "unfilledColor"]),
        (Float, &[
            "offsetX", "offsetY", "x", "y", "h", "w", "scale", "opacity", "value", "rotation", "zIndex",
        ]),
        (Bool, &["visible"]),
    ]),
    ("sound", &[
        (Path, &["path"]),
    ]),
    ("gameextras", &[
        (Path, &["path"]),
    ]),
    ("controllerActivity", &[
        (Pair, &["pos", "size"]),
        (Path, &[
            "imagePath", "gunPath", "wheelPath", "networkIcon", "planemodeIcon", "incharge", "full",
            "at75", "at50", "at25", "empty",
        ]),
        (Text, &["horizontalAlignment"]),
        (Color, &["color", "activityColor", "hotkeyColor"]),
        (Float, &["itemSpacing", "zIndex"]),
        (Bool, &["visible"]),
    ]),
    ("batteryIndicator", &[
        (Pair, &["pos", "size"]),
        (Path, &[
            "imagePath", "networkIcon", "planemodeIcon", "incharge", "full", "at75", "at50", "at25",
            "empty",
        ]),
        (Text, &["horizontalAlignment"]),
        (Color, &["color", "activityColor", "hotkeyColor"]),
        (Float, &["itemSpacing", "zIndex"]),
        (Bool, &["visible"]),
    ]),
    ("helpsystem", &[
        (Pair, &["pos", "origin", "glowOffset"]),
        (Path, &[
            "fontPath", "iconUpDown", "iconLeftRight", "iconUpDownLeftRight", "iconA", "iconB", "iconX",
            "iconY", "iconL", "iconR", "iconStart", "iconSelect", "iconF1",
        ]),
        (Color, &["textColor", "iconColor", "glowColor"]),
        (Float, &["glowSize", "fontSize"]),
    ]),
    ("video", &[
        (Rect, &["clipRect", "padding"]),
        (Pair, &[
            "pos", "size", "offset", "scaleOrigin", "origin", "rotationOrigin", "maxSize", "minSize",
        ]),
        (Path, &["default", "path", "defaultSnapshot"]),
        (Text, &["effect", "snapshotSource", "onclick"]),
        (Color, &["color"]),
        (Float, &[
            "x", "y", "h", "w", "offsetX", "offsetY", "scale", "opacity", "rotation", "zIndex", "delay",
            "roundCorners", "loops", "saturation",
        ]),
        (Bool, &[
            "visible", "enabled", "audio", "linearSmooth", "showSnapshotNoVideo", "showSnapshotDelay",
        ]),
    ]),
    ("carousel", &[
        (Pair, &["size", "pos", "origin", "logoRotationOrigin", "logoSize", "logoPos"]),
        (Path, &["scrollSound"]),
        (Text, &["type", "gradientType", "logoAlignment", "defaultTransition"]),
        (Color, &["color", "colorEnd"]),
        (Float, &[
            "logoScale", "logoRotation", "maxLogoCount", "minLogoOpacity", "transitionSpeed",
            "scaledLogoSpacing", "zIndex", "systemInfoDelay",
        ]),
        (Bool, &["systemInfoCountOnly"]),
    ]),
    ("gamecarousel", &[
        (Pair, &["size", "pos", "origin", "logoRotationOrigin", "logoSize", "logoPos"]),
        (Path, &["scrollSound"]),
        (Text, &["type", "gradientType", "logoAlignment", "defaultTransition", "imageSource"]),
        (Color, &["color", "colorEnd"]),
        (Float, &[
            "logoScale", "logoRotation", "maxLogoCount", "minLogoOpacity", "transitionSpeed",
            "scaledLogoSpacing", "zIndex",
        ]),
    ]),
    ("menuText", &[
        (Path, &["fontPath"]),
        (Text, &["selectorGradientType"]),
        (Color, &["separatorColor", "selectorColor", "selectorColorEnd", "selectedColor", "color"]),
        (Float, &["fontSize"]),
    ]),
    ("menuTextSmall", &[
        (Path, &["fontPath"]),
        (Color, &["color"]),
        (Float, &["fontSize"]),
    ]),
    ("menuGroup", &[
        (Path, &["fontPath"]),
        (Text, &["alignment"]),
        (Color, &["backgroundColor", "separatorColor", "color"]),
        (Float, &["fontSize", "lineSpacing"]),
        (Bool, &["visible"]),
    ]),
    ("menuBackground", &[
        (Pair, &["cornerSize"]),
        (Path, &["path", "fadePath"]),
        (Text, &["scrollbarAlignment"]),
        (Color, &["color", "centerColor", "scrollbarColor"]),
        (Float, &["scrollbarSize", "scrollbarCorner"]),
    ]),
    ("menuIcons", &[
        (Path, &[
            "iconSystem", "iconUpdates", "iconControllers", "iconGames", "iconUI", "iconSound",
            "iconNetwork", "iconScraper", "iconAdvanced", "iconQuit",
        ]),
    ]),
    ("menuGrid", &[
        (Color, &["separatorColor"]),
    ]),
    ("menuSwitch", &[
        (Path, &["pathOn", "pathOff"]),
    ]),
    ("menuTextEdit", &[
        (Path, &["active", "inactive"]),
    ]),
    ("menuSlider", &[
        (Path, &["path"]),
    ]),
    ("menuButton", &[
        (Pair, &["cornerSize"]),
        (Path, &["path", "filledPath"]),
    ]),
];

/// They have all the properties of another one.
const BASES: &[(&str, &str)] = &[
    ("clock", "text"),
    ("batteryText", "text"),
    ("batteryIcon", "image"),
    ("networkIcon", "image"),
    ("webimage", "image"),
];

/// They are always added to the view, even without `extra`.
const EXTRAS: &[&str] = &[
    "stackpanel",
    "container",
    "screenshader",
    "clock",
    "networkIcon",
    "webimage",
    "batteryText",
    "batteryIcon",
    "rectangle",
];
const VIEWS: &[&str] = &[
    "system",
    "basic",
    "detailed",
    "grid",
    "video",
    "gamecarousel",
    "menu",
    "screen",
    "splash",
];
const FEATURES: &[&str] = &[
    "video",
    "carousel",
    "gamecarousel",
    "z-index",
    "visible",
    "manufacturer",
];
/// They have a component for each of their items.
const WITH_ITEMS: &[&str] = &["imagegrid", "carousel", "gamecarousel", "textlist"];

fn has(list: &[&str], name: &[u8]) -> bool {
    list.iter().any(|known| known.as_bytes() == name)
}

fn get<T: Copy>(list: &[(&str, T)], name: &[u8]) -> Option<T> {
    let mut list = list.iter();
    list.find(|(known, _)| known.as_bytes() == name)
        .map(|(_, value)| *value)
}

pub fn is_extra(element: &[u8]) -> bool {
    has(EXTRAS, element)
}

pub fn is_view(name: &[u8]) -> bool {
    has(VIEWS, name)
}

pub fn is_feature(name: &[u8]) -> bool {
    has(FEATURES, name)
}

pub fn has_items(element: &[u8]) -> bool {
    has(WITH_ITEMS, element)
}

/// `None` if there is no such element.
pub fn properties(element: &[u8]) -> Option<Properties> {
    get(ELEMENTS, element)
}

pub fn kind(properties: Properties, name: &[u8]) -> Option<Kind> {
    let mut properties = properties.iter();
    properties
        .find(|(_, names)| has(names, name))
        .map(|(kind, _)| *kind)
}

/// The name of a property. It only takes memory if no element has it.
pub fn known(name: &[u8]) -> Cow<'static, [u8]> {
    let names = ELEMENTS.iter().flat_map(|(_, properties)| *properties);
    let mut names = names.flat_map(|(_, names)| *names);
    match names.find(|known| known.as_bytes() == name) {
        Some(known) => known.as_bytes().into(),
        None => name.to_vec().into(),
    }
}

/// The kind of a property that the element has from its base.
pub fn inherited(element: &[u8], name: &[u8]) -> Option<Kind> {
    let base = get(BASES, element)?.as_bytes();
    kind(properties(base)?, name)
}
