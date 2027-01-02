//! `ScreenScraper`: the games are found by the MD5 and the name of their file.

use super::{warn_of_unknown, GameFile, Pictures, Query, Sites};
use crate::disk::to_path;
use crate::files;
use crate::host::Level;
use crate::language::{prepare_name, Languages};
use crate::path;
use crate::platform_services::Service;
use crate::platforms::{extracts_hashes_from_archives, Platform};
use crate::scraper_host::{Given, Host};
use crate::scraper_requests::Dependencies;
use crate::scraper_search_run::{Ask, Found, Next, Search, Site};
use crate::screen_scraper::{self as rules, HashHost, MediaSettings, Problem, ResponseKind};

/// What ES and the player are for the site.
struct Account {
    login: Vec<u8>,
    program: Vec<u8>,
    user: Vec<u8>,
    password: Vec<u8>,
}

impl Account {
    fn new(host: &dyn Host) -> Self {
        Account {
            login: host.given(Given::ScreenScraperLogin),
            program: host.given(Given::Program),
            user: host.text("ScreenScraperUser"),
            password: host.text("ScreenScraperPass"),
        }
    }

    fn search(&self, query: &Query) -> Vec<u8> {
        let Account {
            login,
            program,
            user,
            password,
        } = self;
        if !query.typed.is_empty() {
            return rules::override_search_url(login, program, query.typed, user, password);
        }
        let name = path::file_name(query.path);
        let is_folder = to_path(query.path).is_dir();
        let display_name = query.display_name;
        rules::file_search_url(
            login,
            program,
            display_name,
            name,
            is_folder,
            user,
            password,
        )
    }
}

struct Hashes<'a> {
    file: &'a dyn GameFile,
    platforms: &'a [u32],
}

impl HashHost for Hashes<'_> {
    fn file_size(&mut self, path: &[u8]) -> u64 {
        files::info(to_path(&path::generic(path))).map_or(0, |info| info.size)
    }
    fn has_content_files(&mut self) -> bool {
        self.file.is_list()
    }
    fn first_content_file(&mut self) -> Option<Vec<u8>> {
        self.file.first_of_list()
    }
    fn extract_archives(&mut self) -> bool {
        extracts_hashes_from_archives(self.platforms)
    }
    fn hash_file(&mut self, path: &[u8], extract_archives: bool) -> Vec<u8> {
        self.file.md5(path, extract_archives)
    }
}

impl Sites<'_> {
    pub(super) fn screen_scraper<'s>(&'s self, query: &Query, search: &mut Search<'s>) {
        let host = self.host;
        let mut address = Account::new(host).search(query);
        if query.typed.is_empty() {
            let mut hashes = Hashes {
                file: query.file,
                platforms: query.platforms,
            };
            let (full, md5) =
                rules::file_query(&address, query.path, query.md5, query.crc, &mut hashes);
            address = full;
            if let Some(md5) = md5 {
                query.file.keep_md5(&md5);
            }
        }
        let platforms = query.numbers(Service::ScreenScraper);
        let text = "ScreenScraper: no support for platform ";
        warn_of_unknown(host, text, query.platforms, &platforms);
        let is_arcade = query.has(Platform::Arcade) || query.has(Platform::Neogeo);
        for address in rules::platform_requests(&address, &platforms).urls {
            let site = ScreenScraper {
                file_name: path::file_name(query.path).to_vec(),
                is_arcade,
            };
            search.ask(Ask::new(address), site);
        }
    }

    /// How many games the account of the player can ask for at the same time.
    pub(super) fn screen_scraper_threads(&self) -> Result<i32, Vec<u8>> {
        let account = Account::new(self.host);
        let address = rules::user_info_url(
            &account.login,
            &account.program,
            &account.user,
            &account.password,
        );
        match Ask::new(address).wait(self.host) {
            Ok(answer) => Ok(rules::usable_threads(&answer)),
            Err(error) => Err(rules::thread_error(&error)),
        }
    }
}

struct ScreenScraper {
    file_name: Vec<u8>,
    is_arcade: bool,
}

impl ScreenScraper {
    fn games(&self, host: &dyn Host, answer: &[u8], found: &mut Vec<Found>) -> Result<(), Problem> {
        let pictures = Pictures::wanted(host);
        let medias = rules::wanted_medias(&MediaSettings {
            image_source: &pictures.image,
            thumb_source: &pictures.thumbnail,
            logo_source: &pictures.logo,
            scrape_videos: host.is_on("ScrapeVideos"),
            scrape_fanart: host.is_on("ScrapeFanart"),
            scrape_box_back: host.is_on("ScrapeBoxBack"),
            scrape_manual: host.is_on("ScrapeManual"),
            scrape_map: host.is_on("ScrapeMap"),
            scrape_title_shot: host.is_on("ScrapeTitleShot"),
            scrape_bezel: host.is_on("ScrapeBezel"),
        });
        let locale = host.given(Given::Language);
        let name = prepare_name(&self.file_name, false, false, |_| Vec::new());
        let of_file = name.map_or_else(Languages::default, |name| Languages::parse(&name, &locale));
        let games = rules::games(
            answer,
            &rules::Search {
                file_languages: of_file.languages.join(",").as_bytes(),
                file_region: of_file.region.as_bytes(),
                locale: &locale,
                region: &host.text("ScraperRegion"),
                sources: medias.iter().map(|media| media.source).collect(),
                is_fast: host.is_on("FastScrap"),
                genres: host.genres(),
            },
        )?;
        let full_name = if self.is_arcade {
            host.arcade_name(path::stem(&self.file_name))
        } else {
            Vec::new()
        };
        for game in &games {
            let result = rules::result(
                game,
                &medias,
                host.is_on("ScrapeRatings"),
                host.is_on("ScrapePadToKey"),
                &full_name,
                host.genres(),
                host,
            );
            found.push(Found {
                scraper: "ScreenScraper",
                fields: result.fields,
                medias: result.medias,
                p2k: result.p2k,
                ..Found::default()
            });
        }
        Ok(())
    }
}

impl<'a> Site<'a> for ScreenScraper {
    fn read(
        &mut self,
        host: &'a dyn Host,
        answers: &Dependencies,
        found: &mut Vec<Found>,
    ) -> Result<Next, Vec<u8>> {
        let answer = answers.response(b"");
        match rules::response_kind(answer) {
            ResponseKind::Empty => return Ok(Next::Ends),
            ResponseKind::Html => return Err(answer.to_vec()), // shown without its tags
            ResponseKind::Content => {}
        }
        // without XML, the game is only not known
        let error = match self.games(host, answer, found) {
            Ok(()) => return Ok(Next::Ends),
            Err(Problem::Unreadable(error)) => error,
            Err(Problem::TooManyRequests) => String::new(),
        };
        let line = format!("ScreenScraperRequest - Error parsing XML.\n{error}");
        host.log(Level::Warning, line.as_bytes());
        Ok(Next::Ends)
    }
}
