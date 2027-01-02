//! The sites of the scrapers: what each of them is asked for a game, and what its answers give.

mod arcade_db;
mod games_db;
mod hfs_db;
mod igdb;
mod screen_scraper;
mod steam;
mod steam_grid;
#[cfg(test)]
mod tests;

use crate::host::Level;
use crate::metadata::Id;
use crate::path;
use crate::platform_services::{numbers, Service};
use crate::platforms::{self, Platform};
use crate::scraper::Kind;
use crate::scraper_flow::token_fresh;
use crate::scraper_host::Host;
use crate::scraper_search_run::{Ask, Search};
use crate::settings_page::{tr, Label};
use std::sync::{Mutex, MutexGuard, PoisonError};

const WRONG_ACCOUNT: Label = tr("INVALID CREDENTIALS");

/// What the scrapers use of the file of a game.
pub trait GameFile {
    /// Whether it names other files, as the discs of a `.m3u`.
    fn is_list(&self) -> bool;
    /// The first one of these files
    fn first_of_list(&self) -> Option<Vec<u8>>;
    /// The MD5 of a file, or of what its archive has
    fn md5(&self, path: &[u8], is_in_archive: bool) -> Vec<u8>;
    /// Keeps the MD5 with the game.
    fn keep_md5(&self, md5: &[u8]);
}

/// The game to look for.
pub struct Query<'a> {
    /// The player waits for the answer.
    pub is_manual: bool,
    /// The name that the player typed, or nothing
    pub typed: &'a [u8],
    pub path: &'a [u8],
    /// The one of its file, or the one of `MAME`
    pub display_name: &'a [u8],
    /// The one that the lists show
    pub name: &'a [u8],
    /// The one of the list of games
    pub stored_name: &'a [u8],
    pub md5: &'a [u8],
    pub crc: &'a [u8],
    /// The ones of its system
    pub platforms: &'a [u32],
    pub file: &'a dyn GameFile,
}

impl Query<'_> {
    /// The name of the file, if the player typed nothing
    fn stem(&self) -> &[u8] {
        if self.typed.is_empty() {
            path::stem(self.path)
        } else {
            b""
        }
    }

    fn has(&self, platform: Platform) -> bool {
        has(self.platforms, platform)
    }

    /// The numbers of the platforms at a site, or nothing for the ones that it does not know
    fn numbers(&self, service: Service) -> Vec<&'static [u8]> {
        let numbers = |platform: &u32| numbers(service, *platform).unwrap_or_default().as_bytes();
        self.platforms.iter().map(numbers).collect()
    }
}

fn has(platforms: &[u32], platform: Platform) -> bool {
    platforms.contains(&(platform as u32))
}

/// Whether a site knows the games of a system.
pub fn supports(kind: Kind, system: &[u8], platforms: &[u32]) -> bool {
    let has = |platform| has(platforms, platform);
    let knows = |service| {
        let mut platforms = platforms.iter();
        platforms.any(|platform| numbers(service, *platform).is_some_and(|text| !text.is_empty()))
    };
    match kind {
        Kind::ScreenScraper => knows(Service::ScreenScraper),
        Kind::GamesDb => knows(Service::GamesDb),
        Kind::HfsDb => knows(Service::HfsDb),
        Kind::Igdb => knows(Service::Igdb),
        Kind::ArcadeDb => {
            let (arcade, neogeo) = (has(Platform::Arcade), has(Platform::Neogeo));
            crate::arcade_db::supports_platform(
                true,
                system,
                arcade,
                neogeo,
                has(Platform::LcdGames),
            )
        }
        Kind::Steam | Kind::SteamGridDb => {
            crate::steam::supports_platform(has(Platform::Pc), has(Platform::Moonlight))
        }
    }
}

/// The pictures that the player wants.
struct Pictures {
    pub image: Vec<u8>,
    pub thumbnail: Vec<u8>,
    pub logo: Vec<u8>,
}

impl Pictures {
    pub fn wanted(host: &dyn Host) -> Self {
        Pictures {
            image: host.text("ScrapperImageSrc"),
            thumbnail: host.text("ScrapperThumbSrc"),
            logo: host.text("ScrapperLogoSrc"),
        }
    }
}

/// The key that a site gives for half an hour.
#[derive(Default)]
struct Token {
    text: Vec<u8>,
    used: i64,
}

impl Token {
    /// The token, asked again when it is too old. Nothing if the site refuses it.
    fn get(&mut self, host: &dyn Host, ask: impl FnOnce() -> Option<Vec<u8>>) -> Option<Vec<u8>> {
        if self.text.is_empty() || !token_fresh(host.time(), self.used) {
            self.text = ask().unwrap_or_default();
        }
        if self.text.is_empty() {
            return None;
        }
        self.used = host.time();
        Some(self.text.clone())
    }
}

#[derive(Default)]
struct State<'a> {
    igdb: Token,
    hfs_db: Token,
    names: games_db::Names<'a>,
}

/// The sites, and what they keep between two searches.
pub struct Sites<'a> {
    host: &'a dyn Host,
    state: Mutex<State<'a>>,
}

fn without_account(host: &dyn Host, is_manual: bool) -> Result<(), Vec<u8>> {
    if is_manual {
        Ok(()) // all the sites are asked: this one is only left out
    } else {
        Err(host.translate(WRONG_ACCOUNT.text))
    }
}

/// Logs an answer that is not JSON, and gives the text for the player.
fn unreadable(host: &dyn Host, request: &str, why: &str) -> Vec<u8> {
    let text = format!("{request} - Error parsing JSON. \n\t{why}").into_bytes();
    host.log(Level::Error, &text);
    text
}

impl<'a> Sites<'a> {
    pub fn new(host: &'a dyn Host) -> Self {
        Sites {
            host,
            state: Mutex::default(),
        }
    }

    fn state(&self) -> MutexGuard<'_, State<'a>> {
        self.state.lock().unwrap_or_else(PoisonError::into_inner)
    }

    /// How many games can be searched at the same time, or why the site refuses.
    pub fn threads(&self, kind: Kind) -> Result<i32, Vec<u8>> {
        match kind {
            Kind::ScreenScraper => self.screen_scraper_threads(),
            Kind::ArcadeDb => Ok(4),
            _ => Ok(1),
        }
    }

    /// Sends the requests for a game. The error is for the player.
    pub fn search<'s>(&'s self, kind: Kind, query: &Query) -> Result<Search<'s>, Vec<u8>> {
        let host = self.host;
        let mut search = Search::new(host, query.is_manual);
        match kind {
            Kind::ScreenScraper => self.screen_scraper(query, &mut search),
            Kind::GamesDb => self.games_db(query, &mut search),
            Kind::HfsDb => self.hfs_db(query, &mut search)?,
            Kind::Igdb => self.igdb(query, &mut search)?,
            Kind::ArcadeDb => {
                let url = crate::arcade_db::search_url(query.typed, query.stem());
                search.ask(Ask::new(url), arcade_db::ArcadeDb);
            }
            Kind::Steam => steam::search(host, query, &mut search),
            Kind::SteamGridDb => {
                if !steam_grid::search(host, query, &mut search) {
                    without_account(host, query.is_manual)?;
                }
            }
        }
        Ok(search)
    }
}

/// Logs the platforms that a site does not know.
fn warn_of_unknown(host: &dyn Host, text: &str, platforms: &[u32], numbers: &[&[u8]]) {
    for (platform, _) in platforms
        .iter()
        .zip(numbers)
        .filter(|(_, numbers)| numbers.is_empty())
    {
        let line = [text, platforms::name(*platform)].concat();
        host.log(Level::Warning, line.as_bytes());
    }
}

/// The files of these medias have the extension of their address.
fn with_usual_extension<T: AsRef<[u8]>>(medias: Vec<(Id, T)>) -> Vec<(Id, Vec<u8>, Vec<u8>)> {
    let medias = medias.into_iter();
    medias
        .map(|(id, url)| (id, url.as_ref().to_vec(), Vec::new()))
        .collect()
}
