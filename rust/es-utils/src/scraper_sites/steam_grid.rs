//! `SteamGridDB`: only pictures, for the games that Steam does not have or whose store has other ones.

use super::{Pictures, Query, WRONG_ACCOUNT};
use crate::host::{Level, Sent};
use crate::path;
use crate::scraper_host::Host;
use crate::scraper_requests::Dependencies;
use crate::scraper_search_run::{Ask, Found, Next, Search, Site};
use crate::steam::{Artwork, ArtworkSettings};
use crate::steam_grid::{
    self as rules, ImageStep, Kind, ProbeStep, RequestOptions, WantedSettings,
};

const WRONG_KEY: i32 = 401;

fn with(options: RequestOptions, address: Vec<u8>, headers: Vec<Vec<u8>>) -> Ask {
    Ask {
        headers,
        is_verified: options.verify_ssl,
        is_compressed: options.accept_compressed,
        is_quiet: options.quiet_errors,
        ..Ask::new(address)
    }
}

/// A request with the key of the player.
fn ask(host: &dyn Host, address: Vec<u8>) -> Ask {
    let key = host.text("SteamGridDBAPIKey");
    let headers = vec![rules::authorization(&key)];
    with(rules::REQUEST_OPTIONS, address, headers)
}

pub(super) fn is_available(host: &dyn Host) -> bool {
    rules::is_available(&host.text("SteamGridDBAPIKey"))
}

/// The pictures that the player wants, as the rules of Steam and of this site take them.
pub(super) struct Wanted {
    pictures: Pictures,
    has_fan_art: bool,
}

impl Wanted {
    pub fn new(host: &dyn Host) -> Self {
        Wanted {
            pictures: Pictures::wanted(host),
            has_fan_art: host.is_on("ScrapeFanart"),
        }
    }

    pub fn of_steam(&self) -> ArtworkSettings<'_> {
        ArtworkSettings {
            image_source: &self.pictures.image,
            box_source: &self.pictures.thumbnail,
            logo_source: &self.pictures.logo,
            scrape_fanart: self.has_fan_art,
        }
    }

    pub fn of_site(&self) -> WantedSettings<'_> {
        WantedSettings {
            image_source: &self.pictures.image,
            thumb_source: &self.pictures.thumbnail,
            logo_source: &self.pictures.logo,
            scrape_fanart: self.has_fan_art,
        }
    }
}

/// The requests for a picture of a game.
struct Lookup<'a> {
    game: usize,
    kind: Kind,
    reference: String,
    /// Whether the store has its own one
    probe: Option<Box<dyn Sent + 'a>>,
    request: Option<Box<dyn Sent + 'a>>,
    address: Vec<u8>,
}

impl<'a> Lookup<'a> {
    fn ask(&mut self, host: &'a dyn Host) {
        let address = rules::images_url(self.kind, &self.reference);
        self.request = Some(ask(host, address).send(host));
    }

    /// Goes on. True once it ended.
    fn update(&mut self, host: &'a dyn Host) -> bool {
        if let Some(probe) = &self.probe {
            let step = rules::probe_step(probe.status());
            if step == ProbeStep::Wait {
                return false;
            }
            self.probe = None;
            if step == ProbeStep::Ask {
                self.ask(host);
            }
        }
        let Some(request) = &self.request else {
            return true;
        };
        let status = request.status();
        match rules::image_step(status) {
            ImageStep::Wait => return false,
            ImageStep::Found => self.address = rules::image(&request.content(), self.kind),
            ImageStep::Missing => {}
            ImageStep::Failed => {
                let reference = &self.reference;
                let line = format!("SteamGridDB: no picture for {reference}, status {status}");
                host.log(Level::Warning, line.as_bytes());
            }
        }
        self.request = None;
        true
    }
}

/// The pictures that are looked for, all at once.
#[derive(Default)]
pub(super) struct Lookups<'a>(Vec<Lookup<'a>>);

impl<'a> Lookups<'a> {
    /// `store`: the picture of the store, that is enough if it is there
    pub fn add(
        &mut self,
        host: &'a dyn Host,
        game: usize,
        kind: Kind,
        reference: &[u8],
        store: Option<Vec<u8>>,
    ) {
        let mut lookup = Lookup {
            game,
            kind,
            reference: String::from_utf8_lossy(reference).into_owned(),
            probe: store.map(|address| with(rules::PROBE_OPTIONS, address, Vec::new()).send(host)),
            request: None,
            address: Vec::new(),
        };
        if lookup.probe.is_none() {
            lookup.ask(host);
        }
        self.0.push(lookup);
    }

    pub fn is_empty(&self) -> bool {
        self.0.is_empty()
    }

    /// Goes on with all of them. True once they ended.
    pub fn update(&mut self, host: &'a dyn Host) -> bool {
        let mut is_ended = true;
        for lookup in &mut self.0 {
            is_ended &= lookup.update(host);
        }
        is_ended
    }

    /// The picture that was found, or the one of the store.
    pub fn picture<'b>(&'b self, game: usize, kind: Kind, store: &'b [u8]) -> &'b [u8] {
        let mut lookups = self.0.iter();
        let found = lookups.find(|lookup| {
            (lookup.game, lookup.kind) == (game, kind) && !lookup.address.is_empty()
        });
        found.map_or(store, |lookup| &lookup.address)
    }
}

/// Sends the requests. False without the key of the player.
pub(super) fn search<'a>(host: &'a dyn Host, query: &Query, search: &mut Search<'a>) -> bool {
    if !is_available(host) {
        return false;
    }
    let game = super::steam::of_file(query);
    let site = |app_reference: String, title: &[u8]| SteamGrid {
        app_reference,
        title: title.to_vec(),
        is_manual: query.is_manual,
        stored_name: query.stored_name.to_vec(),
        stem: path::stem(query.path).to_vec(),
        games: Vec::new(),
        pictures: Lookups::default(),
    };
    if game.app_id != 0 {
        let address = rules::game_url(game.app_id).into_bytes();
        let site = site(rules::app_reference(game.app_id), b"");
        search.ask(ask(host, address), site);
    }
    if !game.title.is_empty() {
        let address = rules::search_url(&game.title);
        search.ask(ask(host, address), site(String::new(), &game.title));
    }
    true
}

struct SteamGrid<'a> {
    /// The game, if its file names a Steam app
    app_reference: String,
    title: Vec<u8>,
    is_manual: bool,
    stored_name: Vec<u8>,
    stem: Vec<u8>,
    games: Vec<rules::Game>,
    pictures: Lookups<'a>,
}

impl<'a> Site<'a> for SteamGrid<'a> {
    fn read(
        &mut self,
        host: &'a dyn Host,
        answers: &Dependencies,
        _found: &mut Vec<Found>,
    ) -> Result<Next, Vec<u8>> {
        let (answer, app) = (answers.response(b""), self.app_reference.as_bytes());
        self.games = rules::games(answer, app, &self.title, self.is_manual);
        let references: Vec<_> = self.games.iter().map(|game| &game.reference[..]).collect();
        let wanted = Wanted::new(host);
        for (game, kind, reference) in rules::wanted_lookups(&references, &wanted.of_site()) {
            self.pictures.add(host, game, kind, reference, None);
        }
        Ok(if self.pictures.is_empty() {
            Next::Ends
        } else {
            Next::GoesOn
        })
    }

    fn update(&mut self, host: &'a dyn Host, found: &mut Vec<Found>) -> Next {
        if !self.pictures.update(host) {
            return Next::GoesOn;
        }
        let wanted = Wanted::new(host);
        for (place, game) in self.games.iter().enumerate() {
            let picture = |kind| self.pictures.picture(place, kind, b"");
            let artwork = Artwork {
                screenshot: b"",
                box_art: picture(Kind::Cover),
                logo: picture(Kind::Logo),
                fanart: picture(Kind::FanArt),
            };
            let (name, stem) = (&self.stored_name, &self.stem);
            let result = rules::result_plan(&game.name, name, stem, &artwork, &wanted.of_steam());
            let Some(result) = result else {
                continue;
            };
            let name = result.name.map(|name| (crate::metadata::Id::Name, name));
            found.push(Found {
                scraper: "SteamGridDB",
                keeps_game: true, // accepting the pictures keeps every text
                fields: name.into_iter().collect(),
                medias: result.medias,
                kept_name: result.kept_name.unwrap_or_default(),
                ..Found::default()
            });
        }
        Next::Ends
    }

    /// The answer is JSON, not a text to show.
    fn error(&self, host: &dyn Host, status: i32, _text: &[u8]) -> Option<Vec<u8>> {
        (status == WRONG_KEY).then(|| host.translate(WRONG_ACCOUNT.text))
    }
}
