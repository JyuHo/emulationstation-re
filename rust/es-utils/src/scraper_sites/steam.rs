//! `Steam`: a launcher that names its app is described at once, any other game of a PC is looked for by its name.

use super::steam_grid::{is_available, Lookups, Wanted};
use super::Query;
use crate::disk::to_path;
use crate::files;
use crate::metadata::Id;
use crate::path;
use crate::scraper_host::{Given, Host};
use crate::scraper_requests::Dependencies;
use crate::scraper_search_run::{Ask, Found, Next, Search, Site};
use crate::steam::{self as rules, Artwork, ResultGame};
use crate::steam_game::{games, Game};
use crate::steam_grid::{store_lookups, Kind, Lookup};

/// The answer with the apps that a search found
const ITEMS: &[u8] = b"items";

/// The app that a file launches, or 0.
fn launched(file: &[u8]) -> u32 {
    let extension = path::extension(file, true);
    if !rules::is_launcher(extension) {
        return 0;
    }
    let is_small =
        |info: std::fs::Metadata| info.is_file() && info.len() <= rules::MAX_LAUNCHER_SIZE;
    let content = if std::fs::metadata(to_path(file)).is_ok_and(is_small) {
        files::read_text(to_path(file))
    } else {
        Vec::new()
    };
    rules::launcher_app_id(extension, path::stem(file), &content)
}

/// What to ask the sites for the file of a game.
pub(super) fn of_file(query: &Query) -> rules::Query {
    if !query.typed.is_empty() {
        return rules::query(query.typed, b"", b"", 0);
    }
    let app = launched(query.path);
    let name = if app == 0 { b"" } else { query.name };
    rules::query(b"", path::stem(query.path), name, app)
}

fn ask(address: Vec<u8>) -> Ask {
    Ask {
        is_verified: rules::REQUEST_OPTIONS.verify_ssl,
        is_compressed: rules::REQUEST_OPTIONS.accept_compressed,
        ..Ask::new(address)
    }
}

/// Sends the requests: the search by name is for the apps that the store does not know any more.
pub(super) fn search<'a>(host: &'a dyn Host, query: &Query, search: &mut Search<'a>) {
    let game = of_file(query);
    let site = |title: &[u8], apps: Vec<u32>| Steam {
        title: title.to_vec(),
        is_manual: query.is_manual,
        apps,
        games: Vec::new(),
        pictures: Lookups::default(),
    };
    if game.app_id != 0 {
        let address = rules::items_url(&[game.app_id], &host.given(Given::Language));
        search.ask_patiently(ask(address), site(b"", vec![game.app_id]));
    }
    if !game.title.is_empty() {
        let address = rules::search_url(&game.title);
        search.ask(ask(address), site(&game.title, Vec::new()));
    }
}

struct Steam<'a> {
    /// Nothing for an app that is known
    title: Vec<u8>,
    is_manual: bool,
    apps: Vec<u32>,
    games: Vec<Game>,
    pictures: Lookups<'a>,
}

fn artwork(game: &Game) -> Artwork<'_> {
    Artwork {
        screenshot: &game.screenshot,
        box_art: &game.cover,
        logo: &game.logo,
        fanart: &game.fan_art,
    }
}

impl<'a> Steam<'a> {
    /// `SteamGridDB` has the pictures that the store does not, or all of them if the player likes them better.
    fn ask_steam_grid(&mut self, host: &'a dyn Host) {
        if !is_available(host) {
            return;
        }
        let games = self.games.iter();
        let games: Vec<_> = games.map(|game| (game.app_id, artwork(game))).collect();
        let is_preferred = host.is_on("SteamGridDBPreferred");
        for lookup in store_lookups(&games, &Wanted::new(host).of_site(), is_preferred) {
            let store = (lookup.action == Lookup::Probe).then_some(lookup.current_url);
            let (game, kind) = (lookup.game, lookup.kind);
            self.pictures
                .add(host, game, kind, &lookup.reference, store);
        }
    }

    fn give(&self, host: &dyn Host, found: &mut Vec<Found>) {
        let wanted = Wanted::new(host);
        for (place, game) in self.games.iter().enumerate() {
            let picture = |kind, store| self.pictures.picture(place, kind, store);
            let artwork = Artwork {
                screenshot: &game.screenshot,
                box_art: picture(Kind::Cover, &game.cover),
                logo: picture(Kind::Logo, &game.logo),
                fanart: picture(Kind::FanArt, &game.fan_art),
            };
            let mut medias = rules::artwork_urls(&artwork, &wanted.of_steam());
            if let Some(video) = rules::result_video(&game.video, host.is_on("ScrapeVideos")) {
                medias.push((Id::Video, video.to_vec(), b".mp4".to_vec()));
            }
            let game = ResultGame {
                name: &game.name,
                description: &game.description,
                developer: &game.developer,
                publisher: &game.publisher,
                genre: &game.genre,
                release_date: &game.release_date,
                players: &game.players,
                rating: game.rating.unwrap_or(-1.0),
            };
            found.push(Found {
                scraper: "Steam",
                fields: rules::result_fields(&game, host.is_on("ScrapeRatings"), host.genres()),
                medias,
                ..Found::default()
            });
        }
    }
}

impl<'a> Site<'a> for Steam<'a> {
    /// A search only names the apps.
    fn look(&mut self, host: &'a dyn Host, answer: &[u8], more: &mut Dependencies) {
        if self.title.is_empty() {
            return;
        }
        let language = host.given(Given::Language);
        let (apps, address) =
            rules::search_dependencies(answer, &self.title, self.is_manual, &language);
        self.apps = apps;
        if let Some(address) = address {
            more.add(ITEMS, &address);
        }
    }

    fn read(
        &mut self,
        host: &'a dyn Host,
        answers: &Dependencies,
        found: &mut Vec<Found>,
    ) -> Result<Next, Vec<u8>> {
        let id = if self.title.is_empty() { b"" } else { ITEMS };
        self.games = games(answers.response(id), &self.apps);
        self.ask_steam_grid(host);
        if !self.pictures.is_empty() {
            return Ok(Next::GoesOn);
        }
        self.give(host, found);
        Ok(Next::Ends)
    }

    fn update(&mut self, host: &'a dyn Host, found: &mut Vec<Found>) -> Next {
        if !self.pictures.update(host) {
            return Next::GoesOn;
        }
        self.give(host, found);
        Next::Ends
    }
}
