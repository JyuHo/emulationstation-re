//! Choosing the media of the screensaver: the games that have a video or an image, the custom
//! folders of the settings, and the random pick that removes what it used.

use super::{contains, Host, Level, ScreenSaver};
use crate::path;
use std::collections::HashSet;

impl ScreenSaver {
    /// Counts the games that have a media, and fills the matching list the first time.
    /// `video` selects the videos, otherwise the images.
    pub fn count_game_list_nodes(&mut self, host: &impl Host, video: bool) -> usize {
        if video && self.media.games_with_videos_loaded {
            return self.media.games_with_videos.len();
        }

        if !video && self.media.games_with_images_loaded {
            return self.media.games_with_images.len();
        }

        let mut node_count = 0usize;

        if video {
            self.media.games_with_videos_loaded = true;
            self.media.games_with_videos.clear();
        } else {
            self.media.games_with_images_loaded = true;
            self.media.games_with_images.clear();
        }

        let mut seen = HashSet::new();

        for system in host.systems() {
            // We only want nodes from game systems that are not collections
            if !system.is_game_system
                || system.is_collection
                || system.has_image_viewer_platform
                || system.has_ignore_platform
            {
                continue;
            }

            for game in host.files_recursive(system.id) {
                if !seen.insert(game) {
                    continue;
                }

                if video {
                    if !host.game_video_path(game).is_empty() {
                        self.media.games_with_videos.push(game);
                        node_count += 1;
                    }
                } else if !host.game_image_path(game).is_empty() {
                    self.media.games_with_images.push(game);
                    node_count += 1;
                }
            }
        }

        node_count
    }

    /// The path of a game's media, if the file is there. It also remembers the game and its system.
    pub fn select_game_media(&mut self, host: &impl Host, game: usize, video: bool) -> Vec<u8> {
        let path = if video {
            host.game_video_path(game)
        } else {
            host.game_image_path(game)
        };
        if !host.exists(&path) {
            return Vec::new();
        }

        self.system_name = host.game_source_system_full_name(game);
        self.game_name = host.game_source_system_name(game);
        self.current_game = Some(game);

        path
    }

    /// Picks a random game among those that have the media, and drops it from the list.
    pub fn pick_random_game_media(&mut self, host: &impl Host, video: bool) -> Vec<u8> {
        self.current_game = None;

        let count = self.count_game_list_nodes(host, video);
        if count == 0 {
            return Vec::new();
        }

        let count = count as i32;
        if count <= 0 {
            return Vec::new();
        }

        let mut index = (host.random(count) % count) as usize;

        loop {
            let len = if video {
                self.media.games_with_videos.len()
            } else {
                self.media.games_with_images.len()
            };
            if len == 0 || index >= len {
                break;
            }

            let game = if video {
                self.media.games_with_videos[index]
            } else {
                self.media.games_with_images[index]
            };
            let path = self.select_game_media(host, game, video);

            if video {
                self.media.games_with_videos.remove(index);
            } else {
                self.media.games_with_images.remove(index);
            }

            if !path.is_empty() {
                let empty = if video {
                    self.media.games_with_videos.is_empty()
                } else {
                    self.media.games_with_images.is_empty()
                };
                if empty {
                    if video {
                        self.media.games_with_videos_loaded = false;
                        host.log(
                            Level::Debug,
                            b"VideoScreenSaver::pickRandomGameMedia - All videos used, resetting list.",
                        );
                    } else {
                        self.media.games_with_images_loaded = false;
                        host.log(
                            Level::Debug,
                            b"ImageScreenSaver::pickRandomGameMedia - All images used, resetting list.",
                        );
                    }
                }
                return path;
            }

            // move index one step backward with wrap-around
            let remaining = if video {
                self.media.games_with_videos.len()
            } else {
                self.media.games_with_images.len()
            };
            // The old code divided by zero here when the last media was missing.
            if remaining == 0 {
                break;
            }
            index = (index + remaining - 1) % remaining;
        }

        Vec::new()
    }

    /// Picks a random file of the custom image or video folder, or the screenshots folder.
    pub fn pick_random_custom_image(&mut self, host: &impl Host, video: bool) -> Vec<u8> {
        let mut path = Vec::new();

        let dir_setting: &[u8] = if video {
            b"SlideshowScreenSaverVideoDir"
        } else {
            b"SlideshowScreenSaverImageDir"
        };
        let mut image_dir = host.setting_string(dir_setting);
        if image_dir.is_empty() {
            image_dir = host.screenshot_path();
        }

        if host.is_directory(&image_dir) {
            let filter_setting: &[u8] = if video {
                b"SlideshowScreenSaverVideoFilter"
            } else {
                b"SlideshowScreenSaverImageFilter"
            };
            let image_filter = host.setting_string(filter_setting);
            let recurse_setting: &[u8] = if video {
                b"SlideshowScreenSaverVideoRecurse"
            } else {
                b"SlideshowScreenSaverRecurse"
            };
            let recurse = host.setting_bool(recurse_setting);
            let dir_content = host.dir_content(&image_dir, recurse);
            let mut matching_files = Vec::new();

            for file in dir_content {
                if host.is_regular_file(&file) {
                    // If the image filter is empty, or the file extension is in the filter string,
                    // add it to the matching files list
                    if image_filter.is_empty()
                        || contains(&image_filter, path::extension(&file, true))
                    {
                        matching_files.push(file);
                    }
                }
            }

            let file_count = matching_files.len();
            if file_count > 0 {
                let random_index = host.random(file_count as i32);
                if random_index >= 0 {
                    if let Some(file) = matching_files.get(random_index as usize) {
                        path = file.clone();
                    }
                }
            } else {
                host.log(
                    Level::Error,
                    b"Slideshow Screensaver - No image files found\n",
                );
            }
        } else {
            let mut message = b"Slideshow Screensaver - Image directory does not exist: ".to_vec();
            message.extend_from_slice(&image_dir);
            message.push(b'\n');
            host.log(Level::Error, &message);
        }

        path
    }
}
