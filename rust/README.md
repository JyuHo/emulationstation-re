# Rust in EmulationStation-RE

ES is moving from C++ to Rust one module at a time. At every step the program builds, passes its tests and
does the same things as before.

| Folder | Content |
|---|---|
| `es-utils` | The code itself: safe Rust, without anything of C++ in it |
| `es-launch` | The same for the launcher of games. It is under the LGPL, as `es-launcher`: files adapted from `batocera-launch` go there, and keep their notice |
| `es-ffi` | The C interface, the only place with `unsafe`. It builds `libes_rust.a` |
| `es-ffi/include/es_rust.h` | The same interface for C++, written by hand. Only the `.cpp` files that call Rust include it: a header that many files include takes one of its parts (`es_rust_text.h`, `es_rust_theme.h`...) or declares the structures it names, so that a new function does not rebuild all of ES |
| `tests` | Parity tests: the new code against the C++ code it replaced, kept in `tests/reference` |

CMake runs Cargo (`rust/CMakeLists.txt`) and links the library into ES. There are no outside crates, so the
build needs no network. Rust 1.85 is the oldest supported version, the one of Debian trixie.

## Porting a module

1. Choose code with few dependencies, and find who calls it.
2. Write it in `es-utils` with its unit tests.
3. Copy the C++ code to `tests/reference` under other class names, and write a parity test: random data, limits,
   errors, and names that are not UTF-8.
4. Turn the C++ class into a thin wrapper **with the same interface**, so that its callers do not change.
5. Run all the tests, and measure the speed if the code is used on large files or at every frame.

A module is done when the parity test passes. A difference with the old code is a bug, unless it is written down below.

### What the screen shows

For code that draws, `tests/screens/screens.py` starts ES without a screen, with a made-up library, presses keys and
writes 53 pictures: systems, the five views of the games, menus, texts, shapes and blur. Take them with the build
before the change and with the one after it, on the same computer, then compare them:

```sh
python3 rust/tests/screens/screens.py take <old build>/emulationstation /tmp/before
python3 rust/tests/screens/screens.py take <new build>/emulationstation /tmp/after
python3 rust/tests/screens/screens.py compare /tmp/before /tmp/after
```

It takes 20 seconds, and what differs is in red in `/tmp/after/differences`. `--theme <folder>` uses another theme.
It needs SDL3 and SDL3_image with their headers, and an OpenGL driver. The CI does not run it.

## Rules of the C interface

- Memory allocated on one side is never freed on the other.
- Rust keeps no pointer after a function returns.
- File names are bytes, not text: Linux allows names that are not UTF-8.
- A panic stops the program: it must never cross into C++.

## Ported

| Module | C++ class | Differences |
|---|---|---|
| MD5 | `MD5` | None |
| SHA-256 | `Utils::Sha256` | `hexDigest()` can be called twice; the second digest used to be wrong |
| Case of letters | `Utils::String::toLower`, `toUpper` | Letters of three bytes (Vietnamese, Greek with several accents, full-width) became invalid text, and 54 capitals had no lowercase (Russian Х to Я, Ё, some Greek and African letters): both are right now. `ı` gives `I`. Bytes that are not UTF-8 are left alone, and no longer change the letters after them |
| Texts | `trim`, `replace`, `shellQuote`, `shellEscape`, `startsWith`, `endsWith`, `removeParenthesis`, `split`, `splitAny`, `extractString(s)`, `removeHtmlTags` of `Utils::String` | None |
| Comparisons | `compareIgnoreCase`, `startsWithIgnoreCase`, `containsIgnoreCase`, `containsIgnoreCasePinyin` of `Utils::String` | `startsWithIgnoreCase` ignores the case of all letters: it missed half of those out of ASCII, such as the Russian ones. It is true for two equal texts, where it used to read after their end. A character cut by the end of a text is no longer read beyond it either |
| Numbers | `toInteger`, `toFloat`, `toDouble`, `fromHexString` of `Utils::String` | More than 18 decimals gave a wrong number |
| Characters | `chars2Unicode`, `unicode2Chars`, `nextCursor`, `prevCursor`, `moveCursor` of `Utils::String` | A character cut by the end of a text leaves the cursor at the end, no longer after it: such a text was wrapped at the wrong place. U+FFFF is written on three bytes, not four |
| Korean | `isKorean`, `getKoreanCharType`, `splitHangulSyllable`, `koreanTextInput` of `Utils::String` | What is not Korean is refused, where the old code stopped the program |
| Dates and durations | `timeToString`, `stringToTime`, `daysInMonth`, `daysInYear`, `Duration`, the clock of `secondsToString` of `Utils::Time` | A text that stops in the middle of a field, or before the end of a long format, no longer gives a wrong date read after its end: the field keeps its first value |
| Paths | `getGenericPath`, `getCanonicalPath`, `isAbsolute`, `getParent`, `getFileName`, `getStem`, `getExtension`, `changeExtension`, `getPathList`, `combine`, `resolveRelativePath`, `createRelativePath`, `removeCommonPath` of `Utils::FileSystem` | `roms/gba/x` is no longer taken for a file of `roms/gb`, which gave a wrong path in the gamelist. `..` works up to the first folder and above it (`/a/../../b` gave `/..b`), a folder named `...` is not `..`, and there is no limit of 32 folders, after which the old code wrote out of its memory. `combine` with `/..` keeps the root |
| Expressions of themes | `MathExpr::evaluate` | A number of 100 million or more that is not an `int`, such as the size of a large file, wrote out of its memory when it became a text. With `<<`, `>>`, `&` and `\|`, a number too large for an `int` becomes the nearest one: the result depended on the processor |
| Colors of themes | `parse`, `isHtmlColor` of `Utils::HtmlColor` | None. `#RRGGBB` is still not made opaque |
| Content of files | `readAllText`, `readAllLines`, `readAllBytes`, `writeAllText`, `copyFile`, `getFileCrc32`, `getFileSize`, the dates of files, `kiloBytesToString`, `megaBytesToString` of `Utils::FileSystem`, `ZipFile::computeCRC` | `readAllText` and `readAllLines` found nothing in a file of one or two bytes, such as a brightness below 10. `copyFile` tells when the copy failed, because the disk is full for example; it does not empty a file copied to itself, or create a file from a folder. Sizes of a PB and more no longer read past a table |
| ZIP and gzip | `Utils::Zip::ZipFile`, that used miniz | An entry never gives more bytes than its size: a damaged `.cbz` could write past the memory of its first page. When two names only differ by their case, each gives its own content. Names of more than 511 bytes are whole. A small archive followed by more than 4 KB of other data opens. Damaged gzip data, from the network for example, is refused at once: miniz could read it forever |
| What is on the disk | `exists`, `isDirectory`, `isRegularFile`, `isSymlink`, `isHidden`, `getDirContent`, `getDirectoryFiles` of `Utils::FileSystem`, and their cache | A folder is known to be listed only once all its files are: a thread could think that an image was missing while another one listed its folder. A link to a folder that contains it is followed once, not 40 times, and the target of a link reached through another one is right. Folders are found on the disks that do not tell the kind of their files. `/`, and a listed folder written with a `/` at its end, exist. A device is not a regular file |
| Changes of the disk | `createDirectory`, `removeFile`, `removeDirectory`, `renameFile`, `copyFile`, `deleteDirectoryFiles`, `getFileMd5`, `isImage`, `isVideo`, `isAudio`, `isSVG` of `Utils::FileSystem` | **Emptying a folder removes its links, no longer the files they lead to.** A file is replaced at once: it was removed first, and lost if the renaming failed. Links to folders and broken links are removed. The cache knows what is in a renamed folder. The MD5 of a folder is empty |
| Configuration of the system | reading and writing the file of `SystemConf` | The old file stays whole until the new one is complete: it was emptied first, and lost if the disk was full. The new file, that has the RetroAchievements password, is never readable by others, even for a moment |
| Web addresses | `Utils::Uri` | `argument` and `setArgument` replace `arguments`. An address without a `/` after the site, or without `https://`, stays right |
| XML | what `pugixml` reads with its default options | None. `pugixml` is only left in the tests, to check the Rust code |
| Arcade games | `MameNames` | None. A system that is there twice in `gamesdb.xml` keeps the games of both |
| Titles of music files | what `AudioManager::playSong` read, with `id3v2lib` | A damaged file no longer makes ES read or write past its memory. Accents of Latin-1 tags are right. The title of an ID3v1 tag has no ` - ` before it, a tag whose title is empty is not used, a tag with an extended header is read. `.669` titles start after the mark of the format, `.it` titles have up to 26 letters |
| Languages and regions of games | `LangInfo` | A system named `pc` is no longer japanese: its name was searched as a part of `pc88`. `(India)` is known: the old list had it with a wrong letter |
| Genres of games | reading `genres.xml` and finding a genre by its name in `Genres` | A name with spaces around it is found |
| File of the settings | reading and writing `es_settings.cfg` in `Settings` | The old file stays whole until the new one is complete: the settings were lost if the disk was full. If it cannot be written, ES tries again the next time. It is never readable by others, even for a moment |
| Files of the games | reading and writing `gamelist.xml` and the recovery files, through `utils/XmlDocument.h` | The old file stays whole until the new one is complete. A damaged gamelist is kept in `gamelist.xml.damaged` before it is replaced: the games after the error were lost. Cleaning a gamelist corrects the path of a missing image, it does not add a second one each time |
| Controllers | reading and writing `es_input.cfg`, `es_last_input.cfg` and `es_input_players.cfg`, through `utils/XmlDocument.h` | The old file stays whole until the new one is complete. A damaged one is kept in `es_input.cfg.damaged` before it is replaced: the controllers after the error were lost |
| Systems | reading `es_systems.cfg` and merging the `es_systems_*.cfg`, in `SystemConfigFile` | None |
| Emulator catalog | reading and writing the `es_systems_*.cfg` of the emulators that ES installs | An entry of the catalog that has no command gets it when its emulator is installed again: it was left without. The file keeps its owner and its rights, and a link stays a link |
| Emulator features | reading `es_features.cfg` and merging the `es_features_*.cfg` | A shared or global feature of an `es_features_*.cfg` replaces the one with the same value: the old one stayed, and was used |
| Small files | the saved filters of games, `es_savestates.cfg`, the relay servers of NetPlay, the snapshots of RomM, and what the scripts for controllers, hotkeys and keyboards write (`ApiSystemXml`) | The old file of a filter stays whole until the new one is complete |
| Scraper of ScreenScraper | reading its answers: the games, their genres and families, the choice of the language, of the region and of the medias, and the quota of the account. The requests stay in C++ | None. This code is only in the builds that have a developer login (`SCREENSCRAPER_DEV_LOGIN`) |
| Themes | reading the files of the themes and their storyboards, with `Utils::Xml::Document` (`ThemeData*`, `ThemeStoryboard*`) | A theme file that includes itself is ignored the second time: ES crashed. In a file cut in the middle of an element, this element is left out: a part of it was kept |
| Reading of themes | `ThemeData::loadFile`, `appendFile`, `clone`: variables, includes, subsets, filters, views, elements, storyboards (`theme.rs`). `ThemeData` keeps its interface | With `$language` or `$country` before `$system` in a path, only `$system` was replaced for the systems whose folder has another name (`msx`, `amiga500`...): their translated file was not found. A view made from itself no longer reads memory that was given back, and a storyboard replaced by an imported one no longer stays in memory. A property set twice with two kinds only keeps the last value. The components get a view when they first need it: the themes take about half of the memory |
| Values shown by the themes | `BindingManager::updateBindings`, `evaluateBindableExpression`: `{game:name}`, `{system:...}`... (`bindings.rs`). The objects that have the properties stay in C++ (`BindingObjects.cpp`) | A computed color whose red is 128 or more, such as white, was not kept: on a PC it became a half transparent black. The same goes for a computed number too large for an `int`. An expression with a `:` too many could grow without end, and close ES |
| Cemu | reading and writing `settings.xml` and the profiles of the controllers, in es-launcher | None. `libes-launcher.so` has its own copy of the Rust library, hidden from ES's |
| INI files | `IniFile` of es-launcher: the settings of most emulators | None |
| YAML files | `YamlFile` of es-launcher: the settings of RPCS3 and Vita3K | None |
| Files written by the launcher | `writeFileAtomically` of es-launcher | The old file stays whole until the new one is complete: a full disk emptied the settings of an emulator without an error. A link to a file stays a link |
| Decorations around the games | `find`, `overlayIn`, `childNoCase` of `decorations`, in es-launcher | None |
| EEPROM of the Xbox | `XemuEeprom` of es-launcher | The old file stays whole until the new one is complete: a full disk emptied it, and the key of the hard disk was lost |
| Numbers of the buttons of a pad | `EvdevLayout` of es-launcher, except the questions to the device | None |
| Controls of the pads | `Gamepad` of es-launcher: the controls of SDL, the hotkey and the environment of the emulators | None |
| Launch of a game | the description of a launch and the search of the programs, with the generators of Azahar, Cemu, Dolphin, DOSBox Staging, DuckStation, Eden, Fritchii, Hatari, melonDS, Mupen64Plus, openMSX, PCSX2, PPSSPP, Redream, RetroArch with its cores and the locked settings of the challenges, RPCS3, ScummVM, shadPS4, Stella, Supermodel, VICE, Vita3K, xemu, Xenia Edge and Ymir. `RustGenerator` of es-launcher calls them | The end of the message when a file cannot be written. Without a folder for the screenshots, that ES always gives, xemu, Mupen64Plus, Azahar, PCSX2, DuckStation, Eden and Fritchii start. openMSX takes a damaged `.zip` for a cartridge. A full disk no longer leaves a part of the hard disk of the Xbox, that every later game would have used. A size too large for an `int` in the `.info` of a decoration is refused: it became another number |
| JSON | what `rapidjson` reads and writes, through `utils/JsonDocument.h`. All of ES uses it: only the parity tests still need `rapidjson` | Half of a letter (`\uD800` alone) is replaced, where the whole text was refused or became wrong. A text with more than 500 levels is refused: it could stop the program. Decimal numbers are the closest ones |
| Scrapers of Steam and SteamGridDB | `SteamStore` and `SteamGridDB`: titles, searches, games and pictures. The requests stay in C++ | None |
| Scraper of TheGamesDB | `GamesDB`: the games, their pictures, and the names of the developers, publishers and genres. The requests and the choice of the pictures stay in C++ | An answer that is not as expected could stop the program. A game with a wrong field keeps the others, where it was left out. A picture without its folder or its name is left out |
| Scraper of HfsDB | `HfsDB`: the token, the games and their medias. The requests and the choice of the medias stay in C++ | An answer that is not as expected could stop the program. The log does not have the unknown details of the games any more |
| Scraper of ArcadeDB | `ArcadeDB`: the games and their medias. The requests and the choice of the medias stay in C++ | An answer that is not as expected could stop the program |
| Scraper of IGDB | `IGDB`: the token and the games. The requests stay in C++ | An answer that is not as expected could stop the program. A picture without its number is left out, where its address was wrong |
| RetroAchievements and list of the themes | the hashes of the official games in Rust; `RetroAchievementsData` and `ApiSystemTheme` read the other answers with `Utils::Json`. The requests stay in C++ | An answer that is not as expected could stop the program. Numbers that an `int` cannot hold are kept in the fields that are texts |
| RomM: answers and files | read and written with `Utils::Json`, through `romm/RommJson.h`. The requests stay in C++ | A number that is too large for its field is ignored, where it became another number. A list of stored media that is not as expected could stop the program |
| RomM: rules | a game of the server as ES keeps it: the file to download, the texts, the medias, what a game with several files is, the order of its discs, the packages of the PS3 and of the Switch. Also the addresses, dates and the texts of the requests | A date must have its exact form, with two digits for the hours of its time zone |
| RomM: platforms | the system of ES for a platform of the server | None |
| RomM: BIOS files, saves and play sessions | the report of the missing BIOS files and the file of the server for each, the names of the saves and of the states, the archive of a save, the file of the sessions and the request that sends them | A save that cannot be read is no longer sent empty. A save that cannot be put in its place no longer removes the old one. The save of a game with `..` in its name is put in its place |
| Challenges | the definitions, the referee of a run, the reading of the memory of the game through RetroArch, the history and the ranking. The menus and the requests are in C++ | Nothing before: they are new, see [Challenges](../docs/challenges.md) |
| Matches of two players | the definitions and the referee of a match. Nothing uses them in ES yet | Nothing before: they are new, see [Versus](../docs/versus.md) |
| Identifiers of games | `GameIdentity`, `N64Identity` and what they used: the names of the saved states of Dolphin, DuckStation, PCSX2, PPSSPP, Azahar and Mupen64Plus, from the header of the disc or of the cartridge | A file in a folder of more than one sector of the disc is found. A damaged disc of a PSP game no longer takes up to 4 GB of memory |
| Names of the saved states | the patterns of `es_savestates.cfg` and of the emulators that ES knows, to read the name of a file and to make one | None |
| Search of games | the text of the filters, with the initials of the Chinese names, and the order of the names that look like a text | None. Two names no longer need half a megabyte of memory to be compared |
| Keys for the buttons of a pad | reading and writing the `.keys` files, reading the `.p2k` ones, and the text of the menus. The changes of the editor stay in C++ | A line of a `.p2k` file without a button is left out: it was for the button "up" |
| Services of the system | what `nmcli`, `bluetoothctl`, `timedatectl`, `pactl` and `localectl` answer. C++ runs them | None |
| Access to the files by the web API | the password, the names of this computer, and the paths that leave their folder | None |
| The Bezel Project | its lists, the picture of a game, the addresses, and the files that are not games. The downloads stay in C++ | None |
| Rules of the emulator catalog | what this computer can install, the list of what ES installed, and which identifiers are safe | None |
| Files `es_systems*.cfg` | adding what the additional files change, and writing the ones of the installed emulators. `SystemData` still makes the systems | None |
| Files `es_features*.cfg` | adding what the additional files change, and reading the options of the emulators, of their cores and of their systems | None |
| Saved states | where each emulator writes them (`es_savestates.cfg`, or what ES knows without it), and the options that start a game with one | None |
| Media cache of RomM | what a synchronization downloads and removes, and the size that the medias can use | A size in the settings that is too large for a number is the largest one |
| Platforms | their names, the arcade systems, and their numbers at the scrapers and at RetroAchievements | None |
| Fields of the games | `MetaDataList`: what they are, their values, reading and writing them in `gamelist.xml`, and taking what a scraper found. Their translated names stay in C++ | Asking for the type of an unknown field no longer makes ES take it for the name of the game |
| Order of the games | the comparisons of `FileSorts`, and the favorites, the folders and the results of a search that come first. The names of the orders stay in C++ | An unknown order in the settings could stop the program. By times played or time played, a folder counts as a game never played: mixed with games, their order made no sense. By system and year, two systems whose names only differ by their case count as one. The ignored articles follow the language when it changes |
| Filters of the lists | `FileFilterIndex` and `CollectionFilter`: the values of the menu, those that are chosen, which games pass, and the files of the dynamic collections. The names of the filters stay in C++ | The filter "1 STAR" finds the games that have one star: it never found any. A list that is made again no longer keeps the values of the games it had before |
| Versions of a game | The groups of `FileDataVersions` and `GameVersions`: the parent of each game, also of the clones of arcade games, and the game that a list shows for its group. The tree of the games stays in C++ | None |
| Systems | What `es_systems.cfg` says of each system, its emulators and their cores (`SystemDataLoadSystem.cpp`), and the order of the menu (`CollectionSystemSort.cpp`). The folders of the games are read in C++ | Systems with the same hardware and the same year keep the order of the file: it could change |
| Collections | The games of the automatic collections, the names of those of the user and the content of their files, and what a list shows of a collection (`CollectionSystem*.cpp`). The systems that hold them stay in C++ | With ten collections of the same name, the next one no longer has a damaged name |
| Saved states of a game | What the name of a file tells (`SaveStateConfigMatch.cpp`, `SaveStateRepositoryScan.cpp`), and the numbers of the slots (`SaveStateRepositorySlots.cpp`). The files are found and moved in C++ | Once the states are numbered again, none has replaced another: with Azahar, that also has a slot 0, states were lost |
| What ES writes in `gamelist.xml` | The games that changed (`GamelistRecovery.cpp`), those that are gone (`GamelistMaintenance.cpp`), and the clean-up with the medias (`GamelistCleanup.cpp`). The games are read and the files are removed in C++ | The clean-up no longer removes the medias found since ES started, that are not in the list yet. The file of a game given to the emulators always has whole paths |
| Layout of the texts | `Font::sizeText`, `wrapText`, `getWrappedTextCursorOffset` and `needsShaping`: the size of a text, where its lines are cut and where its cursor is. The letters stay in FreeType and HarfBuzz | A paragraph that starts with a word longer than the lines, as those in Japanese or Chinese, no longer has an empty line before it |
| Pictures | The size at which the pictures and the drawings (SVG) are kept in memory, the gamma of the PNG files and the order of the rows (`ImageIO*`, `TextureDataImage.cpp`). SDL_image, stb and nanosvg still read them | None |
| Choice of the emulator | The emulator and the core that start a game, from the choices of the user and `es_systems.cfg`, their command, and which ones have a feature or NetPlay (`SystemDataEmulator.cpp`, `SystemDataFeatureChecks.cpp`, `FileDataEmulator.cpp`). The objects that hold them stay in C++ | None |
| Pictures on the screen | When a picture or a drawing is read again because it is shown larger, the limit it is read in and the memory it takes (`TextureDataSize.cpp`, `TextureData::getMemoryUsage`). Reading them and sending them to the graphics card stay in C++ | None |
| Animations of the themes | How far each one is (`StoryAnimation`), and the colors in between (`Renderer::mixColors`). Which ones start stays in C++, next to the components | The `bump` easing goes past the last value: a color no longer jumps to another one there |
| Places on the screen | `Transform4x4f`, the clip rectangles, the margins and the turns of the screen, its shape, the size of the texts and the round corners (`RendererClip.cpp`, `RendererScreen.cpp`) | A turn around another axis than Z was wrong. Nothing did one |
| Base of the components | `GuiComponent`: where it is, its size, turn, scale and opacity, the layout in the parent, the properties of the themes, `animateTo`, and the order of `updateBindings` (`component.rs`). The components, their children and `applyTheme` stay in C++ | None |
| Layout of pictures and videos | `resize`, `getSize`, `getMaxSizeInfo`, the corners, the colors, the alignment and the reflection of `ImageComponent` and `VideoVlcComponent` (`image_layout.rs`) | A video whose margins are larger than its place could be drawn out of its texture |
| Texts in their rectangle | one line or more, the "..." of a text that is too long, the texts that move, the colors of `TextComponent` and of the rows of `TextListComponent` (`text_box.rs`). The fonts stay in C++ | The selected row of a list could be left out for a frame, when a long name was back at its start |
| Frames, stars and bars of the lists | the nine parts and the colors of `NinePatchComponent` (`frame.rs`), the stars of `RatingComponent` (`rating.rs`), the place, the length and the time of `ScrollbarComponent` (`scrollbar.rs`) | The parts of a frame did not touch when its margins on the left and at the top were not the same |
| Controls of the menus | the values of `SliderComponent` and the choices of `SwitchComponent` (`slider.rs`), and the layout of `StackPanelComponent` (`stack_panel.rs`) | With the mouse, a slider that does not start at 0 did not follow the pointer, and could not reach its end when it starts below 0. With "Auto", the screen still showed the old value, and a button that is kept left it. The pictures of a reversed column were aligned on its height |
| Moves of the lists | the speed, the ends and the letters of `IList`, the rows that are seen, the mouse, and the moves of `CarouselComponent` (`list_scroll.rs`, `carousel.rs`). The lists of the games and of the systems: the place of their rows and of their texts, the bar, the mouse (`text_list.rs`) | None |
| Grids of pictures | the tiles, their size and their places, the scrolling, the loop and the mouse of `ImageGridComponent` (`grid.rs`), its groups and its bands (`grid_groups.rs`), the order of its tiles (`grid_order.rs`), its animations, its keys and the tiles to prepare (`grid_widget.rs`) | With the mouse, a grid that is a loop could not go over its ends, and nothing was selected near them. A new move stops the old one |
| Tables and rows of the menus | the columns, the rows, the cells, the lines and the moves of `ComponentGrid` (`table.rs`, `table_widget.rs`), and the components of a row of `ComponentList` or of a tab of `ComponentTab` (`menu_row.rs`). Their selection, their moves, the mouse and what is drawn around them (`menu_strip.rs`, `menu_strip_drawing.rs`) | |
| View of the systems | the transitions, the text of the information that goes and comes back, the extras to show and to load, and the moves by manufacturer or by hardware of `SystemView` (`system_stage.rs`, `system_view.rs`) | None |
| Buttons of the game lists | what the buttons, pressed or held, the help bar and the themes do in `ISimpleGameListView` (`list_actions.rs`) | None |
| Details of a game | the badges, the pictures to try for each place of the theme, the first games of a folder, the files of the theme for one game and the places of the texts in `DetailedContainer` (`game_details.rs`) | `md_boxback_only` was drawn twice, one over the other |
| Motion of the details of a game | the storyboards and the fades when the details come and go, and the details of the last games that still move, in `DetailedContainer` and `DetailedContainerHost` (`details_motion.rs`) | After a fast scrolling, going back to the game where it started kept the details of another game. In the video view, the extras of the theme did not follow the selected game |
| Names in the game lists | the names with what they are sorted by, the icons, the tags and the flags of `GameNameFormatter` (`game_name.rs`), and the jumps from a first letter to another (`letters.rs`) | The years were not shown with the games sorted by descending release date, and a game played for more than a day lost its days |
| Views of the lists of games | which view a system has, the transition and the places of the lists (`ViewController`), the pictures to try for a tile or before a video, that `GamePictures.cpp` looks for, and the number of players in one digit (`game_views.rs`) | None |
| Stage of the views | the camera of `ViewController`, the transitions between the views, the zoom on a game when it starts and the way back (`view_stage.rs`) | A slide or an instant change that replaced a fade left the screen dark |
| Inputs of the pads in ES | reading the mappings of SDL, the input that is used (`InputConfig`), the rest of the axes, and the pads of the players (`inputs.rs`), the configuration of a pad in the files, the names of its buttons, and the buttons that are held (`pad_config.rs`) | An axis that goes the other way in a mapping of SDL (`a2~`) was read as the axis 0 |
| Notifications of the window | how long the messages at the top of the screen stay, how they and the downloads appear and go, their places, and the time that the volume is shown (`notifications.rs`) | None |
| Window | the shortcuts of the keyboard, the pad that can use the menus, the help at the bottom, the frames per second, the pointer of the mouse, the picture of the battery and the waits of `PowerSaver` (`window.rs`). SDL, the drawing and the list of the open menus stay in C++ | None |
| Memory of the pictures | what a picture takes, which ones leave the memory first, what a picture is read from, the first page of a `.cbz` (`texture_memory.rs`, `TextureData`, `TextureDataManager`) | The memory of the first page of a `.cbz` was never given back |
| Command line | what each argument changes: `parseArgs` (`arguments.rs`). The help stays in C++ | `--vsync`, `--video`, `--videoduration` and `--max-vram` crashed when nothing came after them. The value of an option was also read as an option, as in `--splash-image --debug` |
| Drawing of the panel in a game | the shapes under and over its texts: `GuiControlCenter::render` (`side_panel_drawing.rs`) | None |
| Drawing of the systems | what the view of the systems draws and in which order: the extras of each layer, those that fade or move, the part of the screen of each system, the carousel and the information (`system_extras.rs`) | None |
| Size of the menus | the size of `MenuComponent`, of its title and of its buttons, and the icons that the theme does not have (`menu_layout.rs`), its tab and the rows around its list (`menu_widget.rs`). The components of a menu stay in C++ | None |
| Files of the choices of the themes | writing and reading `themesettings/<theme>.cfg` (`theme_files.rs`) | None |
| Options of the emulators | how each option of `es_features.cfg` is shown in the menus, what is written for it, and the value that it takes from the system (`feature_rows.rs`) | None |
| Window of a message | the size of `GuiMsgBox`, its picture, the place of its buttons and the one that is pressed to go back (`msg_box.rs`) | None |
| Games of the NetPlay lobby | finding the core and the game of the lobby on this computer (`netplay_games.rs`) | None |
| Choices of the menus | the names of the sound devices, and the lists of what is turned off: scrapers, file extensions (`menu_choices.rs`) | A Bluetooth sound card without a description had an empty name |
| State of the components | what `GuiComponent` keeps between two frames (`component_state.rs`): Rust owns it, and the C++ classes refer to its fields until they are gone | None |
| Tree of the components | what is in what, the order in which it is drawn (`es-ffi/component_tree.rs`). C++ still calls the children | None |
| Components written in Rust | `widget.rs`: what a component does and what it draws on; the bar of the lists (`scrollbar.rs`), the rectangles (`rectangle.rs`), the frames (`frame_widget.rs`), the pictures (`picture.rs`), the texts (`label.rs`), the picture of the videos (`film.rs`), the tables (`table_widget.rs`), the rows and the tabs of the menus (`menu_strip.rs`), the lists of the games (`text_list.rs`), and the carousels (`carousel_widget.rs`) | None |
| Brightness of the lights | the lights of the handheld consoles: `getLEDBrightness`, `setLEDBrightness` (`led_brightness.rs`) | ES closed when the color of the settings had six letters that are not a number |
| Files of the discs | the files named by a `.cue`, `.gdi`, `.ccd` or `.m3u`: `FileData::getContentFiles` (`disc_files.rs`) | A file saved with a mark at its start (BOM) lost its first disc |
| Tiles of the grids | the place of the picture, the label and the background, the way from a tile to the selected one (`grid_tile.rs`), its looks and what is between them (`tile_widget.rs`) | None |
| Carousel | the logos that are seen, their place, their size, their rotation and their opacity (`carousel_logos.rs`), its moves and the mouse (`carousel_widget.rs`) | None |
| Bars at the bottom of the screen | the prompts of the help that have room and their place, the place of the pads, the network and the battery (`status_bars.rs`) | From right to left, a click on the help did the action of the opposite prompt. The battery of a pad stayed at its old place when another pad came |
| Windows of RetroAchievements | the place of the rows, the bars and the summary (`achievements_window.rs`) | More achievements won than there are, from a wrong answer of the server, made a bar longer than its place |
| Keyboard on the screen | its keys, the moves between them and their colors (`screen_keyboard.rs`) | "Up" from a button of the mouse read out of the shorter row above |
| Keyboard to type a text | its keys in English, French and Korean, what they write, shift and alt, and the size of its window (`text_keyboard.rs`) | None |
| Field where a text is typed | the text, its cursor, typing (Korean too), the keys, and how the text follows the cursor (`text_field.rs`) | While a window opened, its field was drawn beside its place, over the keys |
| Field where a text is typed | the text, its cursor, typing (Korean too), the keys, and how the text follows the cursor (`text_field.rs`) | None |
| Pages of the settings | the rows of the interface, the BIOS, the savestates and the developer options: where their values are and what follows a change (`settings_page.rs`) | A switch made with its value was drawn off until it was moved |
| Panel shown over a game | the place of its rows, its thumbnails and its shortcuts (`side_panel.rs`), the memory of the machine and of its graphics card (`memory.rs`), the order of the save states and of the NetPlay lobby (`list_orders.rs`) | Two save states with the same date, or two games of the lobby that were each before the other, could make the sort read out of the list |
| Picture viewer and choice of a file | the zoom and the moves of a picture, the pages of the comic books (`image_viewer.rs`), the files to choose (`file_browser.rs`) | A theme or a comic book with `..` in its names could write files out of its folder. A comic book in PNG or WebP had no page, and the files with an extension in uppercase could not be chosen |
| Playing of the videos | when a video starts, pauses, stops and appears, its effects, the picture before it, the subtitles of the screensaver (`video.rs`, `VideoComponent*.cpp`) | VLC changed the state of the component from its own thread |
| Letters on the screen | their place in the textures and on the screen, the lines, the columns, the pictures in the texts, the gradients, the texts read from the right without FriBidi (`glyphs.rs`, `text_drawing.rs`, `Font*.cpp`) | The memory of the letters was never given back when their font was no longer used |
| Size of the window | the window and the screen in it, the monitor, the turned screens, what the graphics card is given for them (`display.rs`, `RendererWindow.cpp`) | None |
| Shaders of the themes | the code given to the driver, the `.glslp` files, the colors and the numbers that a theme gives, the part of the screen that an effect changes (`shaders.rs`, `ShaderCompiler.cpp`, `RendererGL3ShaderCache.cpp`, `RendererGL3PostProcess.cpp`) | A `.glslp` file can start with a BOM |
| Rectangles sent to the graphics card | which ones are drawn together, their place, their triangles, the place in the memory of the card, the size for the shaders (`quads.rs`, `RendererGL3Batch.cpp`) | None |
| Frames that do not change | the fingerprint of a frame, that tells whether the screen already shows it (`frame_probe.rs`, `Renderer.cpp`) | None |
| Mix of the sounds | the fades and the volume of the music, the voices and the limit of `Mixer`. The decoders and SDL stay in C++ | None |
| RomM: synchronization of the saves | the request that describes the saves of the device, and what to do of each answer of the server. The transfers stay in C++ | None |
| RomM: collections and BIOS files of the server | what the server tells of them, and the names of the collections in ES: shown, for a file, and free. The requests and the files of ES stay in C++ | None |
| Lights of the handheld consoles | which light a console has, the color of the settings and the order of the colors for each light. The files and the scripts stay in C++ | A color in `batocera.conf` that is not one no longer closes ES: the default one is used |
| Releases of ES | reading `latest.json` and comparing two versions | A version with a number too large could stop the program |
| Other files and answers in JSON | web API, emulator catalog, releases, keyboard files, NetPlay lobby, sound cards, discs of a game and pictures of the screensaver, read and written with `Utils::Json` | A file that is not as expected could stop the program. The web API gives the theme of a system once: it was there twice, and the second one was right |

`format` (C's `printf`), `join` and the other one-line functions of `Utils::String` stay in C++ until their callers move:
calling Rust for them would only add work. The time zone (`localtime`, `mktime`) and the translated texts of
`Utils::Time` stay in C++ too: they belong to the C library and to gettext. The
functions that expressions call (`MathExprMethods.inc`) are still in C++: the engine asks for them.
