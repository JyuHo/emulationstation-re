//! `HfsDB`: its key is given for an account too.

use super::{unreadable, without_account, Pictures, Query, Sites};
use crate::hfs_db;
use crate::host::Level;
use crate::platform_services::Service;
use crate::platforms::Platform;
use crate::scraper_host::{Given, Host};
use crate::scraper_requests::Dependencies;
use crate::scraper_search_run::{Ask, Found, Next, Search, Site};

impl Sites<'_> {
    pub(super) fn hfs_db<'s>(
        &'s self,
        query: &Query,
        search: &mut Search<'s>,
    ) -> Result<(), Vec<u8>> {
        let host = self.host;
        let token = self.state().hfs_db.get(host, || {
            let request = hfs_db::token_request(&host.given(Given::HfsDbLogin))?;
            let ask = Ask {
                content: request.body,
                headers: vec![request.authorization],
                ..Ask::new(request.url.into())
            };
            Some(hfs_db::token(&ask.wait(host).ok()?))
        });
        let Some(token) = token else {
            return without_account(host, query.is_manual);
        };
        let is_arcade = query.has(Platform::Arcade);
        let platforms = if is_arcade {
            Vec::new()
        } else {
            query.numbers(Service::HfsDb)
        };
        for url in hfs_db::search_urls(query.typed, query.stem(), &platforms, is_arcade) {
            let site = HfsDb {
                is_arcade,
                stops_after_first: hfs_db::stops_after_first(&url),
            };
            let ask = Ask {
                headers: vec![hfs_db::authorization(&token)],
                ..Ask::new(url)
            };
            search.ask(ask, site);
        }
        Ok(())
    }
}

struct HfsDb {
    is_arcade: bool,
    stops_after_first: bool,
}

impl<'a> Site<'a> for HfsDb {
    fn read(
        &mut self,
        host: &'a dyn Host,
        answers: &Dependencies,
        found: &mut Vec<Found>,
    ) -> Result<Next, Vec<u8>> {
        const NAME: &str = "HfsDBRequest";
        let answer = answers.response(b"");
        let wrong = match hfs_db::check(answer) {
            Ok(()) => None,
            Err(hfs_db::Problem::Unreadable(why)) => return Err(unreadable(host, NAME, why)),
            Err(hfs_db::Problem::NoGames) => Some("Response had no game data.\n"),
            Err(hfs_db::Problem::WrongGames) => Some("Response results is not an array.\n"),
        };
        if let Some(wrong) = wrong {
            host.log(Level::Warning, format!("{NAME} - {wrong}").as_bytes());
            return Ok(Next::Ends);
        }
        let language = hfs_db::language(&host.given(Given::Language));
        let language = String::from_utf8_lossy(&language);
        for game in hfs_db::games_stopping(answer, &language, self.stops_after_first) {
            let wanted = Pictures::wanted(host);
            let settings = hfs_db::MediaSettings {
                image_source: &wanted.image,
                thumb_source: &wanted.thumbnail,
                logo_source: &wanted.logo,
                scrape_title_shot: host.is_on("ScrapeTitleShot"),
                scrape_videos: host.is_on("ScrapeVideos"),
                scrape_manual: host.is_on("ScrapeManual"),
                scrape_fanart: host.is_on("ScrapeFanart"),
                scrape_box_back: host.is_on("ScrapeBoxBack"),
            };
            if let Some(result) = hfs_db::result(&game, self.is_arcade, &settings, host) {
                found.push(Found {
                    scraper: "HfsDB",
                    fields: result.fields,
                    medias: result.medias,
                    ..Found::default()
                });
            }
        }
        Ok(Next::Ends)
    }
}
