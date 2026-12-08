{ "splash", { { "backgroundColor", COLOR } } },

    { "control", { // Using "control" in themes.xml does create a new object. it does not change the original type of the control when overriding common properties for multiple elements
	                 { "pos", NORMALIZED_PAIR }, { "size", NORMALIZED_PAIR }, { "x", FLOAT }, { "y", FLOAT }, { "h", FLOAT }, { "w", FLOAT },

	                 { "scale", FLOAT }, { "scaleOrigin", NORMALIZED_PAIR },

	                 { "rotation", FLOAT }, { "rotationOrigin", NORMALIZED_PAIR },

	                 { "opacity", FLOAT }, { "zIndex", FLOAT }, { "visible", BOOLEAN }, { "offset", NORMALIZED_PAIR }, { "offsetX", FLOAT }, { "offsetY", FLOAT }, { "clipChildren", BOOLEAN }, { "clipRect", NORMALIZED_RECT } } },

    { "stackpanel", { { "pos", NORMALIZED_PAIR }, { "size", NORMALIZED_PAIR }, { "x", FLOAT }, { "y", FLOAT }, { "h", FLOAT }, { "w", FLOAT }, { "orientation", STRING },   // horizontal, vertical
	                    { "reverse", BOOLEAN }, { "separator", FLOAT }, { "opacity", FLOAT }, { "visible", BOOLEAN }, { "clipChildren", BOOLEAN }, { "zIndex", FLOAT } } },

    { "rectangle", { { "pos", NORMALIZED_PAIR }, { "size", NORMALIZED_PAIR }, { "x", FLOAT }, { "y", FLOAT }, { "h", FLOAT }, { "w", FLOAT }, { "color", COLOR }, { "colorEnd", COLOR }, { "gradientType", STRING }, { "borderColor", COLOR }, { "borderSize", FLOAT }, { "roundCorners", FLOAT }, { "innerShadowSize", FLOAT }, { "innerShadowColor", COLOR }, { "outerShadowSize", FLOAT }, { "outerShadowColor", COLOR }, { "opacity", FLOAT }, { "visible", BOOLEAN }, { "padding", NORMALIZED_RECT }, { "clipChildren", BOOLEAN }, { "zIndex", FLOAT } } },

    { "screenshader", { { "path", PATH }, { "pos", NORMALIZED_PAIR }, { "size", NORMALIZED_PAIR }, { "visible", BOOLEAN }, { "clipRect", NORMALIZED_RECT }, { "zIndex", FLOAT } } },

    { "shader", {} },

    { "image", { { "pos", NORMALIZED_PAIR }, { "size", NORMALIZED_PAIR },

	               { "x", FLOAT }, { "y", FLOAT }, { "h", FLOAT }, { "w", FLOAT }, { "scale", FLOAT }, { "scaleOrigin", NORMALIZED_PAIR },

	               { "padding", NORMALIZED_RECT },

	               { "offset", NORMALIZED_PAIR }, { "offsetX", FLOAT }, { "offsetY", FLOAT }, { "clipRect", NORMALIZED_RECT },

	               { "maxSize", NORMALIZED_PAIR }, { "minSize", NORMALIZED_PAIR }, { "origin", NORMALIZED_PAIR }, { "rotation", FLOAT }, { "rotationOrigin", NORMALIZED_PAIR }, { "path", PATH }, { "default", PATH }, { "tile", BOOLEAN }, { "color", COLOR }, { "colorEnd", COLOR }, { "gradientType", STRING },   // horizontal, vertical
	               { "visible", BOOLEAN }, { "reflexion", NORMALIZED_PAIR }, { "reflexionOnFrame", BOOLEAN }, { "horizontalAlignment", STRING },                                                                                                                                                                     // left, center, right
	               { "verticalAlignment", STRING },                                                                                                                                                                                                                                                                  // top, center, bottom
	               { "roundCorners", FLOAT }, { "opacity", FLOAT }, { "saturation", FLOAT }, { "flipX", BOOLEAN }, { "flipY", BOOLEAN }, { "autoFade", BOOLEAN },                                                                                                                                                    // fades when the image is loaded
	               { "onclick", STRING }, { "linearSmooth", BOOLEAN }, { "shared", BOOLEAN },                                                                                                                                                                                                                        // Tells if the image can be reused by other image components -> A shared image is stored to the size of the biggest one.
	               { "zIndex", FLOAT } } },

    { "imagegrid", { { "pos", NORMALIZED_PAIR }, { "size", NORMALIZED_PAIR },

	                   { "x", FLOAT }, { "y", FLOAT }, { "h", FLOAT }, { "w", FLOAT }, { "scale", FLOAT }, { "scaleOrigin", NORMALIZED_PAIR }, { "opacity", FLOAT },

	                   { "margin", NORMALIZED_PAIR }, { "padding", NORMALIZED_RECT },

	                   { "cellProportion", FLOAT },

	                   { "autoLayout", NORMALIZED_PAIR }, { "autoLayoutSelectedZoom", FLOAT }, { "animateSelection", BOOLEAN }, { "imageSource", STRING },                                   // image, thumbnail, marquee
	                   { "zIndex", FLOAT }, { "gameImage", PATH }, { "folderImage", PATH }, { "logoBackgroundImage", PATH }, { "showVideoAtDelay", FLOAT }, { "scrollDirection", STRING },   // horizontal, vertical, horizontalCenter, verticalCenter
	                   { "scrollSound", PATH },

	                   { "scrollbarColor", COLOR }, { "scrollbarSize", FLOAT }, { "scrollbarCorner", FLOAT }, { "scrollbarAlignment", STRING },   // left, right, outer left, outer right

	                   { "groupBy", STRING }, { "groupHeight", FLOAT }, { "groupSpacing", FLOAT }, { "groupBands", BOOLEAN }, { "groupsAtStart", STRING }, { "groupsAtEnd", STRING }, { "sortBy", STRING }, { "sortDescending", BOOLEAN },

	                   { "centerSelection", STRING },   // true, false, partial
	                   { "scrollLoop", BOOLEAN } } },

    { "gridtile", { { "size", NORMALIZED_PAIR }, { "padding", NORMALIZED_RECT }, { "imageColor", COLOR }, { "backgroundImage", PATH }, { "backgroundCornerSize", NORMALIZED_PAIR }, { "backgroundColor", COLOR }, { "backgroundCenterColor", COLOR }, { "backgroundEdgeColor", COLOR }, { "selectionMode", STRING },   // full, image
	                  { "imageSizeMode", STRING },                                                                                                                                                                                                                                                                     // size, minSize, maxSize
	                  { "reflexion", NORMALIZED_PAIR } } },

    { "clock", {} },   // Inherits text

    { "networkIcon", { // Inherits image
	                     { "networkIcon", PATH }, { "planemodeIcon", PATH } } },

    { "webimage", { // Inherits image
	                  { "path", STRING } } },

    { "batteryText", {} },   // Inherits text

    { "batteryIcon", { // Inherits image
	                     { "incharge", PATH }, { "full", PATH }, { "at75", PATH }, { "at50", PATH }, { "at25", PATH }, { "empty", PATH } } },

    { "text", { { "pos", NORMALIZED_PAIR }, { "size", NORMALIZED_PAIR },

	              { "offset", NORMALIZED_PAIR }, { "offsetX", FLOAT }, { "offsetY", FLOAT }, { "clipRect", NORMALIZED_RECT },

	              { "x", FLOAT }, { "y", FLOAT }, { "h", FLOAT }, { "w", FLOAT }, { "scale", FLOAT }, { "scaleOrigin", NORMALIZED_PAIR }, { "opacity", FLOAT },

	              { "origin", NORMALIZED_PAIR }, { "rotation", FLOAT }, { "rotationOrigin", NORMALIZED_PAIR }, { "text", STRING }, { "emptyTextDefaults", BOOLEAN },   // Allow localized substitution when text/value is empty/true/false/0 ( UNKNOWN / YES / NO / NONE ) - Default is false
	              { "backgroundColor", COLOR }, { "fontPath", PATH }, { "fontSize", FLOAT }, { "color", COLOR }, { "extraTextColor", COLOR },

	              { "alignment", STRING },                                                                                                                                                                                                                                                                  // left, center, right
	              { "verticalAlignment", STRING },                                                                                                                                                                                                                                                          // top, center, bottom
	              { "forceUppercase", BOOLEAN }, { "lineSpacing", FLOAT }, { "letterSpacing", FLOAT }, { "value", STRING }, { "reflexion", NORMALIZED_PAIR }, { "reflexionOnFrame", BOOLEAN }, { "glowColor", COLOR }, { "glowSize", FLOAT }, { "glowOffset", NORMALIZED_PAIR }, { "multiLine", STRING },   // auto, true, false
	              { "singleLineScroll", BOOLEAN }, { "autoScroll", STRING },                                                                                                                                                                                                                                // horizontal, vertical, none
	              { "autoScrollDelay", FLOAT }, { "autoScrollSpeed", FLOAT },

	              { "padding", NORMALIZED_RECT }, { "onclick", STRING }, { "visible", BOOLEAN }, { "zIndex", FLOAT } } },

    { "textlist", { { "pos", NORMALIZED_PAIR }, { "size", NORMALIZED_PAIR },

	                  { "x", FLOAT }, { "y", FLOAT }, { "h", FLOAT }, { "w", FLOAT }, { "scale", FLOAT }, { "scaleOrigin", NORMALIZED_PAIR }, { "opacity", FLOAT }, { "rotation", FLOAT }, { "rotationOrigin", NORMALIZED_PAIR },

	                  { "origin", NORMALIZED_PAIR }, { "selectorHeight", FLOAT }, { "selectorOffsetY", FLOAT }, { "selectorColor", COLOR }, { "selectorColorEnd", COLOR }, { "selectorGradientType", STRING },                                                              // horizontal, vertical
	                  { "selectorImagePath", PATH }, { "selectorImageTile", BOOLEAN }, { "selectedColor", COLOR }, { "primaryColor", COLOR }, { "secondaryColor", COLOR }, { "fontPath", PATH }, { "fontSize", FLOAT }, { "scrollSound", PATH }, { "alignment", STRING },   // left, center, right
	                  { "horizontalMargin", FLOAT }, { "forceUppercase", BOOLEAN }, { "lineSpacing", FLOAT }, { "lines", FLOAT },

	                  { "scrollbarColor", COLOR }, { "scrollbarSize", FLOAT }, { "scrollbarCorner", FLOAT }, { "scrollbarAlignment", STRING },   // left, right, outer left, outer right

	                  { "glowColor", COLOR }, { "glowSize", FLOAT }, { "glowOffset", NORMALIZED_PAIR },

	                  // extraText color is for texts located between [] or ()
	                  { "extraTextColor", COLOR }, { "extraTextSelectedColor", COLOR },

	                  { "zIndex", FLOAT } } },

    { "container", { { "pos", NORMALIZED_PAIR }, { "size", NORMALIZED_PAIR }, { "x", FLOAT }, { "y", FLOAT }, { "h", FLOAT }, { "w", FLOAT }, { "origin", NORMALIZED_PAIR }, { "visible", BOOLEAN }, { "scale", FLOAT }, { "opacity", FLOAT }, { "clipChildren", BOOLEAN }, { "scaleOrigin", NORMALIZED_PAIR }, { "padding", NORMALIZED_RECT }, { "zIndex", FLOAT } } },

    { "ninepatch", { { "pos", NORMALIZED_PAIR }, { "size", NORMALIZED_PAIR },

	                   { "x", FLOAT }, { "y", FLOAT }, { "h", FLOAT }, { "w", FLOAT }, { "scale", FLOAT }, { "scaleOrigin", NORMALIZED_PAIR }, { "opacity", FLOAT }, { "rotation", FLOAT }, { "rotationOrigin", NORMALIZED_PAIR },

	                   { "padding", NORMALIZED_RECT },

	                   { "path", PATH }, { "visible", BOOLEAN }, { "color", COLOR }, { "cornerSize", NORMALIZED_PAIR }, { "centerColor", COLOR }, { "edgeColor", COLOR }, { "animateColor", COLOR }, { "animateColorTime", FLOAT }, { "zIndex", FLOAT } } },

    { "datetime", { { "pos", NORMALIZED_PAIR }, { "size", NORMALIZED_PAIR },

	                  { "x", FLOAT }, { "y", FLOAT }, { "h", FLOAT }, { "w", FLOAT }, { "scale", FLOAT }, { "scaleOrigin", NORMALIZED_PAIR }, { "opacity", FLOAT },

	                  { "origin", NORMALIZED_PAIR }, { "rotation", FLOAT }, { "rotationOrigin", NORMALIZED_PAIR }, { "backgroundColor", COLOR }, { "fontPath", PATH }, { "fontSize", FLOAT }, { "color", COLOR }, { "alignment", STRING },   // left, center, right
	                  { "forceUppercase", BOOLEAN }, { "lineSpacing", FLOAT }, { "letterSpacing", FLOAT }, { "value", STRING }, { "format", STRING }, { "displayRelative", BOOLEAN }, { "visible", BOOLEAN }, { "zIndex", FLOAT } } },

    { "rating", { { "pos", NORMALIZED_PAIR }, { "size", NORMALIZED_PAIR },

	                { "offset", NORMALIZED_PAIR }, { "offsetX", FLOAT }, { "offsetY", FLOAT }, { "clipRect", NORMALIZED_RECT },

	                { "x", FLOAT }, { "y", FLOAT }, { "h", FLOAT }, { "w", FLOAT }, { "scale", FLOAT }, { "scaleOrigin", NORMALIZED_PAIR }, { "opacity", FLOAT },

	                { "value", FLOAT }, { "padding", NORMALIZED_RECT },

	                { "origin", NORMALIZED_PAIR }, { "rotation", FLOAT }, { "rotationOrigin", NORMALIZED_PAIR }, { "color", COLOR }, { "unfilledColor", COLOR }, { "filledPath", PATH }, { "unfilledPath", PATH }, { "horizontalAlignment", STRING },   // left, center, right
	                { "visible", BOOLEAN }, { "zIndex", FLOAT } } },
    { "sound", { { "path", PATH } } }, { "gameextras", { { "path", PATH } } }, { "controllerActivity", { { "pos", NORMALIZED_PAIR }, { "size", NORMALIZED_PAIR },

	                                                                                                       // Common
	                                                                                                       { "itemSpacing", FLOAT }, { "horizontalAlignment", STRING },   // left, center, right

	                                                                                                       // Controllers
	                                                                                                       { "imagePath", PATH }, { "gunPath", PATH }, { "wheelPath", PATH }, { "color", COLOR }, { "activityColor", COLOR }, { "hotkeyColor", COLOR },

	                                                                                                       // Wifi
	                                                                                                       { "networkIcon", PATH }, { "planemodeIcon", PATH },

	                                                                                                       // Battery
	                                                                                                       { "incharge", PATH }, { "full", PATH }, { "at75", PATH }, { "at50", PATH }, { "at25", PATH }, { "empty", PATH },

	                                                                                                       { "visible", BOOLEAN }, { "zIndex", FLOAT } } },
    { "batteryIndicator", { { "pos", NORMALIZED_PAIR }, { "size", NORMALIZED_PAIR },

	                          // Common
	                          { "itemSpacing", FLOAT }, { "horizontalAlignment", STRING },   // left, center, right

	                          // Controllers
	                          { "imagePath", PATH }, { "color", COLOR }, { "activityColor", COLOR }, { "hotkeyColor", COLOR },

	                          // Wifi
	                          { "networkIcon", PATH },

	                          // plane mode
	                          { "planemodeIcon", PATH },

	                          // Battery
	                          { "incharge", PATH }, { "full", PATH }, { "at75", PATH }, { "at50", PATH }, { "at25", PATH }, { "empty", PATH },

	                          { "visible", BOOLEAN }, { "zIndex", FLOAT } } },
    { "helpsystem", {
	                    { "pos", NORMALIZED_PAIR },
	                    { "origin", NORMALIZED_PAIR },
	                    { "textColor", COLOR },
	                    { "iconColor", COLOR },
	                    { "glowColor", COLOR },
	                    { "glowSize", FLOAT },
	                    { "glowOffset", NORMALIZED_PAIR },
	                    { "fontPath", PATH },
	                    { "fontSize", FLOAT },
	                    { "iconUpDown", PATH },
	                    { "iconLeftRight", PATH },
	                    { "iconUpDownLeftRight", PATH },
	                    { "iconA", PATH },
	                    { "iconB", PATH },
	                    { "iconX", PATH },
	                    { "iconY", PATH },
	                    { "iconL", PATH },
	                    { "iconR", PATH },
	                    { "iconStart", PATH },
	                    { "iconSelect", PATH },
	                    { "iconF1", PATH },
	                } },
    { "video", { // Common properties
	               { "pos", NORMALIZED_PAIR }, { "size", NORMALIZED_PAIR }, { "x", FLOAT }, { "y", FLOAT }, { "h", FLOAT }, { "w", FLOAT },

	               { "offset", NORMALIZED_PAIR }, { "offsetX", FLOAT }, { "offsetY", FLOAT }, { "clipRect", NORMALIZED_RECT },

	               { "scale", FLOAT }, { "scaleOrigin", NORMALIZED_PAIR },

	               { "padding", NORMALIZED_RECT },

	               { "opacity", FLOAT }, { "origin", NORMALIZED_PAIR }, { "rotation", FLOAT }, { "rotationOrigin", NORMALIZED_PAIR }, { "visible", BOOLEAN }, { "enabled", BOOLEAN }, { "zIndex", FLOAT },
	               // video properties
	               { "maxSize", NORMALIZED_PAIR }, { "minSize", NORMALIZED_PAIR }, { "default", PATH }, { "path", PATH }, { "delay", FLOAT }, { "effect", STRING }, { "roundCorners", FLOAT }, { "color", COLOR }, { "snapshotSource", STRING },   // image, thumbnail, marquee
	               { "defaultSnapshot", PATH }, { "loops", FLOAT },                                                                                                                                                                                // Number of loops to do -1 (default) is infinite
	               { "audio", BOOLEAN }, { "linearSmooth", BOOLEAN }, { "saturation", FLOAT }, { "onclick", STRING }, { "showSnapshotNoVideo", BOOLEAN }, { "showSnapshotDelay", BOOLEAN } } },

    { "carousel", { { "type", STRING },                                                                                                                                                                             // horizontal, vertical, horizontal_wheel, vertical_wheel
	                  { "size", NORMALIZED_PAIR }, { "pos", NORMALIZED_PAIR }, { "origin", NORMALIZED_PAIR }, { "color", COLOR }, { "colorEnd", COLOR }, { "gradientType", STRING },                                // horizontal, vertical
	                  { "logoScale", FLOAT }, { "logoRotation", FLOAT }, { "logoRotationOrigin", NORMALIZED_PAIR }, { "logoSize", NORMALIZED_PAIR }, { "logoPos", NORMALIZED_PAIR }, { "logoAlignment", STRING },   // left, top, right, bottom, center
	                  { "maxLogoCount", FLOAT }, { "defaultTransition", STRING },                                                                                                                                   // auto, instant, fade, slide, fade & slide
	                  { "minLogoOpacity", FLOAT }, { "transitionSpeed", FLOAT }, { "scaledLogoSpacing", FLOAT }, { "scrollSound", PATH }, { "zIndex", FLOAT }, { "systemInfoDelay", FLOAT }, { "systemInfoCountOnly", BOOLEAN } } },

    { "gamecarousel", { { "type", STRING },                                                                                                                                                                             // horizontal, vertical, horizontal_wheel, vertical_wheel
	                      { "size", NORMALIZED_PAIR }, { "pos", NORMALIZED_PAIR }, { "origin", NORMALIZED_PAIR }, { "color", COLOR }, { "colorEnd", COLOR }, { "gradientType", STRING },                                // horizontal, vertical
	                      { "logoScale", FLOAT }, { "logoRotation", FLOAT }, { "logoRotationOrigin", NORMALIZED_PAIR }, { "logoSize", NORMALIZED_PAIR }, { "logoPos", NORMALIZED_PAIR }, { "logoAlignment", STRING },   // left, top, right, bottom, center
	                      { "maxLogoCount", FLOAT }, { "defaultTransition", STRING },                                                                                                                                   // auto, instant, fade, slide, fade & slide
	                      { "minLogoOpacity", FLOAT }, { "transitionSpeed", FLOAT }, { "scaledLogoSpacing", FLOAT }, { "scrollSound", PATH }, { "zIndex", FLOAT }, { "imageSource", STRING } } },                       // image, thumbnail, marquee

    { "menuText", { { "fontPath", PATH }, { "fontSize", FLOAT }, { "separatorColor", COLOR }, { "selectorColor", COLOR }, { "selectorColorEnd", COLOR }, { "selectorGradientType", STRING },   // horizontal, selectorGradientType
	                  { "selectedColor", COLOR }, { "color", COLOR } } },
    { "menuTextSmall", { { "fontPath", PATH }, { "fontSize", FLOAT }, { "color", COLOR } } }, { "menuGroup", { { "fontPath", PATH }, { "fontSize", FLOAT }, { "lineSpacing", FLOAT }, { "alignment", STRING },   // left, center, right
	                                                                                                             { "backgroundColor", COLOR }, { "separatorColor", COLOR }, { "visible", BOOLEAN }, { "color", COLOR } } },
    { "menuBackground", { { "path", PATH }, { "fadePath", PATH }, { "color", COLOR }, { "centerColor", COLOR }, { "cornerSize", NORMALIZED_PAIR }, { "scrollbarColor", COLOR }, { "scrollbarSize", FLOAT }, { "scrollbarCorner", FLOAT }, { "scrollbarAlignment", STRING } } },   // left, right, outer left, outer right
    { "menuIcons", { { "iconSystem", PATH }, { "iconUpdates", PATH }, { "iconControllers", PATH }, { "iconGames", PATH }, { "iconUI", PATH }, { "iconSound", PATH }, { "iconNetwork", PATH }, { "iconScraper", PATH }, { "iconAdvanced", PATH }, { "iconQuit", PATH } } }, { "menuGrid", { { "separatorColor", COLOR } } }, { "menuSwitch", { { "pathOn", PATH }, { "pathOff", PATH } } }, { "menuTextEdit", { { "active", PATH }, { "inactive", PATH } } }, { "menuSlider", { { "path", PATH } } }, { "menuButton", { { "cornerSize", NORMALIZED_PAIR }, { "path", PATH }, { "filledPath", PATH } } },
