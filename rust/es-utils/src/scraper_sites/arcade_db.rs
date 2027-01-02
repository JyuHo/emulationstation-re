//! `ArcadeDB`: the arcade games, by the name of their file.

use super::{unreadable, Pictures};
use crate::arcade_db;
use crate::host::Level;
use crate::scraper_host::Host;
use crate::scraper_requests::Dependencies;
use crate::scraper_search_run::{Found, Next, Site};

pub(super) struct ArcadeDb;

impl<'a> Site<'a> for ArcadeDb {
    fn is_not_found(&self, status: i32) -> bool {
        matches!(status, 400 | 404)
    }

    fn read(
        &mut self,
        host: &'a dyn Host,
        answers: &Dependencies,
        found: &mut Vec<Found>,
    ) -> Result<Next, Vec<u8>> {
        const NAME: &str = "ArcadeDBJSONRequest";
        let answer = answers.response(b"");
        let wrong = match arcade_db::check(answer) {
            Ok(()) => None,
            Err(arcade_db::Problem::Unreadable(why)) => return Err(unreadable(host, NAME, why)),
            Err(arcade_db::Problem::WrongRelease) => Some("Response had wrong format.\n"),
            Err(arcade_db::Problem::NoGames) => Some("Response had no game data.\n"),
        };
        if let Some(wrong) = wrong {
            host.log(Level::Warning, format!("{NAME} - {wrong}").as_bytes());
            return Ok(Next::Ends);
        }
        for game in arcade_db::games(answer, host.is_on("ScrapeShortTitle")) {
            let wanted = Pictures::wanted(host);
            let settings = arcade_db::MediaSettings {
                image_source: &wanted.image,
                thumb_source: &wanted.thumbnail,
                logo_source: &wanted.logo,
                scrape_title_shot: host.is_on("ScrapeTitleShot"),
                scrape_videos: host.is_on("ScrapeVideos"),
            };
            let result = arcade_db::result(&game, &settings, host.genres(), host);
            found.push(Found {
                scraper: "ArcadeDB",
                fields: result.fields,
                medias: result.medias,
                ..Found::default()
            });
        }
        Ok(Next::Ends)
    }
}
