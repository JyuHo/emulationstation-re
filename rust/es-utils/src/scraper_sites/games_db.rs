//! `TheGamesDB`: its games have the numbers of their genres and of their companies, whose names are asked apart.

use super::{unreadable, warn_of_unknown, with_usual_extension, Pictures, Query, Sites};
use crate::disk::to_path;
use crate::files::read_text;
use crate::games_db;
use crate::host::{Level, Sent};
use crate::http::{IN_PROGRESS, SUCCESS};
use crate::platform_services::Service;
use crate::scraper_host::{Given, Host};
use crate::scraper_requests::Dependencies;
use crate::scraper_search_run::{Ask, Found, Next, Search, Site};
use crate::text::remove_parenthesis;

/// The names of `TheGamesDB`, that are asked once and then kept in the cache of ES.
#[derive(Default)]
pub(super) struct Names<'a> {
    names: games_db::Names,
    sent: [Option<Box<dyn Sent + 'a>>; 3],
}

impl Sites<'_> {
    pub(super) fn games_db<'s>(&'s self, query: &Query, search: &mut Search<'s>) {
        let host = self.host;
        self.state().names.prepare(host);
        let name = if query.typed.is_empty() {
            remove_parenthesis(query.display_name)
        } else {
            Vec::new()
        };
        let platforms = query.numbers(Service::GamesDb);
        let key = host.given(Given::GamesDbKey);
        let request = games_db::search_request(&key, query.typed, &name, &platforms);
        if !request.is_by_id {
            let text = "TheGamesDB scraper warning - no support for platform ";
            warn_of_unknown(host, text, query.platforms, &platforms);
        }
        search.ask(Ask::new(request.url), GamesDb(self));
    }
}

impl<'a> Names<'a> {
    /// Reads the names that are kept, and asks for the other ones.
    fn prepare(&mut self, host: &'a dyn Host) {
        if self.names.is_complete() {
            return;
        }
        for (resource, sent) in games_db::RESOURCES.iter().zip(&mut self.sent) {
            if !load(&mut self.names, resource, host) && sent.is_none() {
                let key = host.given(Given::GamesDbKey);
                let url = games_db::resource_url(resource.endpoint.as_bytes(), &key);
                *sent = Some(Ask::new(url).send(host));
            }
        }
    }

    /// False while an answer is not there.
    fn receive(&mut self, host: &dyn Host) -> bool {
        for (resource, place) in games_db::RESOURCES.iter().zip(&mut self.sent) {
            if let Some(sent) = place.take_if(|sent| sent.status() != IN_PROGRESS) {
                save(&mut self.names, resource, &*sent, host);
            }
        }
        self.sent.iter().all(Option::is_none)
    }
}

fn names_file(host: &dyn Host, resource: &games_db::Resource) -> Vec<u8> {
    let folder = games_db::resources_dir(&host.given(Given::CacheFolder));
    [&folder[..], b"/", resource.file.as_bytes()].concat()
}

fn load(names: &mut games_db::Names, resource: &games_db::Resource, host: &dyn Host) -> bool {
    let file = names_file(host, resource);
    if !host.disk().has(&file) {
        return false;
    }
    let content = read_text(to_path(&file));
    let Err(error) = names.read(resource.kind, &content) else {
        return true;
    };
    let pieces: [&[u8]; 4] = [
        b"TheGamesDBJSONRequest - Cannot use ",
        &file,
        b":\n\t",
        error.as_bytes(),
    ];
    host.log(Level::Error, &pieces.concat());
    false
}

fn save(
    names: &mut games_db::Names,
    resource: &games_db::Resource,
    sent: &dyn Sent,
    host: &dyn Host,
) {
    let name = resource.file;
    if sent.status() != SUCCESS {
        let start = format!("Resource request for {name} failed:\n\t");
        host.log(Level::Error, &[start.as_bytes(), &sent.error()].concat());
        return;
    }
    let content = sent.content();
    if let Err(error) = names.read(resource.kind, &content) {
        let line = format!("TheGamesDBJSONRequest - Wrong answer for {name}:\n\t{error}");
        host.log(Level::Error, line.as_bytes());
        return;
    }
    let _ = host.disk().write(&names_file(host, resource), &content); // asked again next time
}

struct GamesDb<'s, 'a>(&'s Sites<'a>);

impl GamesDb<'_, '_> {
    /// Waits for the names of the developers, the publishers and the genres.
    fn wait_for_names(&self, host: &dyn Host) {
        if self.0.state().names.names.is_complete() {
            return;
        }
        for _ in 0..games_db::resource_wait_iterations() {
            if self.0.state().names.receive(host) {
                return;
            }
            host.sleep(games_db::RESOURCE_POLL_MS.unsigned_abs());
        }
        host.log(Level::Error, b"Timed out while waiting for resources\n");
    }
}

impl<'s> Site<'s> for GamesDb<'s, '_> {
    /// The pictures of each game have a request of their own.
    fn look(&mut self, host: &'s dyn Host, answer: &[u8], more: &mut Dependencies) {
        for (id, url) in games_db::dependencies(answer, &host.given(Given::GamesDbKey)) {
            more.add(&id, &url);
        }
    }

    fn read(
        &mut self,
        host: &'s dyn Host,
        answers: &Dependencies,
        found: &mut Vec<Found>,
    ) -> Result<Next, Vec<u8>> {
        const NAME: &str = "TheGamesDBJSONRequest";
        let answer = answers.response(b"");
        let wrong = match games_db::check(answer) {
            Ok(()) => None,
            Err(games_db::Problem::Unreadable(why)) => return Err(unreadable(host, NAME, why)),
            Err(games_db::Problem::NoGames) => Some("Response had no game data.\n"),
            Err(games_db::Problem::NoCovers) => Some("Response had no usable boxart data.\n"),
        };
        if let Some(wrong) = wrong {
            host.log(Level::Warning, format!("{NAME} - {wrong}").as_bytes());
            return Ok(Next::Ends);
        }
        self.wait_for_names(host);
        let games = games_db::games(answer, &self.0.state().names.names);
        for game in games {
            let images = answers.response(game.id.to_string().as_bytes());
            let images = games_db::images(images, game.id);
            let cover = Some((&b"boxart"[..], &game.cover[..]));
            let cover = cover.filter(|(_, url)| !url.is_empty());
            let images = images.iter().map(|(kind, url)| (&kind[..], &url[..]));
            let medias: Vec<_> = cover.into_iter().chain(images).collect();
            let wanted = Pictures::wanted(host);
            let settings = games_db::MediaSettings {
                image_source: &wanted.image,
                thumb_source: &wanted.thumbnail,
                logo_source: &wanted.logo,
                scrape_title_shot: host.is_on("ScrapeTitleShot"),
                scrape_fanart: host.is_on("ScrapeFanart"),
                scrape_box_back: host.is_on("ScrapeBoxBack"),
            };
            let result = games_db::result(&game, &medias, &settings, host.genres(), host);
            if let Some(result) = result {
                found.push(Found {
                    scraper: "TheGamesDB",
                    fields: result.fields,
                    medias: with_usual_extension(result.medias),
                    ..Found::default()
                });
            }
        }
        Ok(Next::Ends)
    }

    /// A refusal of the site is JSON, not a text to show.
    fn error(&self, host: &dyn Host, _status: i32, text: &[u8]) -> Option<Vec<u8>> {
        let message = games_db::refusal(text)?;
        Some(host.translate(&String::from_utf8_lossy(&message)))
    }
}
