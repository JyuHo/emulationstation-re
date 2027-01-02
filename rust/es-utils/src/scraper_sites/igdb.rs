//! `IGDB`: its key is given for the account of the player, and lasts half an hour.

use super::{unreadable, with_usual_extension, without_account, Query, Sites};
use crate::host::Level;
use crate::igdb;
use crate::platform_services::Service;
use crate::scraper_host::Host;
use crate::scraper_requests::Dependencies;
use crate::scraper_search_run::{Ask, Found, Next, Search, Site};

impl Sites<'_> {
    pub(super) fn igdb<'s>(
        &'s self,
        query: &Query,
        search: &mut Search<'s>,
    ) -> Result<(), Vec<u8>> {
        let host = self.host;
        let token = self.state().igdb.get(host, || {
            let id = host.text("IGDBClientID");
            let ask = Ask {
                content: igdb::token_request(&id, &host.text("IGDBSecret"))?,
                headers: igdb::token_headers().map(<[u8]>::to_vec).to_vec(),
                ..Ask::new(igdb::TOKEN_URL.into())
            };
            Some(igdb::token(&ask.wait(host).ok()?))
        });
        let Some(token) = token else {
            return without_account(host, query.is_manual);
        };
        let headers = igdb::request_headers(&host.text("IGDBClientID"), &token);
        let platforms = query.numbers(Service::Igdb);
        for content in igdb::search_queries(query.typed, query.stem(), &platforms) {
            let ask = Ask {
                content,
                headers: headers.clone(),
                ..Ask::new(igdb::API_URL.into())
            };
            search.ask(ask, Igdb);
        }
        Ok(())
    }
}

struct Igdb;

impl<'a> Site<'a> for Igdb {
    fn read(
        &mut self,
        host: &'a dyn Host,
        answers: &Dependencies,
        found: &mut Vec<Found>,
    ) -> Result<Next, Vec<u8>> {
        let answer = answers.response(b"");
        match igdb::check(answer) {
            Ok(()) => {}
            Err(igdb::Problem::Unreadable(why)) => {
                return Err(unreadable(host, "IGDBRequest", why))
            }
            Err(igdb::Problem::NoGames) => {
                host.log(Level::Warning, b"IGDBRequest - Response is not valid.\n");
                return Ok(Next::Ends);
            }
        }
        for game in igdb::games(answer) {
            let fields = igdb::result_fields(
                &game.name,
                &game.description,
                &game.developer,
                &game.publisher,
            );
            let has_fan_art = host.is_on("ScrapeFanart");
            let medias =
                igdb::result_media(&game.cover, &game.screenshot, &game.fan_art, has_fan_art);
            found.push(Found {
                scraper: "IGDB",
                fields: fields.map(|(id, text)| (id, text.to_vec())).to_vec(),
                medias: with_usual_extension(medias),
                ..Found::default()
            });
        }
        Ok(Next::Ends)
    }
}
