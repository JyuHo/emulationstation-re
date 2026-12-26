//! What the scraper asks the chosen site for.

use super::{choice, group, list, own, raw, switch, tr, Action, Need, Row};
use crate::scraper::Media;

pub const ROWS: &[Row] = &[
    group(tr("SETTINGS")),
    own(Action::ImageSource),
    own(Action::BoxSource),
    own(Action::LogoSource),
    list(
        tr("PREFERED REGION"),
        "ScraperRegion",
        &[
            choice(tr("AUTO"), ""),
            choice(raw("EUROPE"), "eu"),
            choice(raw("USA"), "us"),
            choice(raw("JAPAN"), "jp"),
            choice(raw("WORLD"), "wor"),
        ],
    )
    .needs(&[Need::Media(Media::Region)]),
    switch(tr("OVERWRITE NAMES"), "ScrapeNames"),
    switch(tr("OVERWRITE DESCRIPTIONS"), "ScrapeDescription"),
    switch(tr("OVERWRITE MEDIAS"), "ScrapeOverWrite"),
    switch(tr("PREFER STEAMGRIDDB ARTWORK"), "SteamGridDBPreferred")
        .about(tr(
            "Box, logo and fan art. Needs an API key in the accounts.",
        ))
        .needs(&[Need::Site("Steam")]),
    group(tr("SCRAPE FOR")),
    switch(tr("SHORT NAME"), "ScrapeShortTitle").needs(&[Need::Media(Media::ShortTitle)]),
    switch(tr("COMMUNITY RATING"), "ScrapeRatings").needs(&[Need::Media(Media::Ratings)]),
    switch(tr("VIDEO"), "ScrapeVideos").needs(&[Need::Media(Media::Video)]),
    switch(tr("FAN ART"), "ScrapeFanart").needs(&[Need::Media(Media::FanArt)]),
    switch(tr("BEZEL (16:9)"), "ScrapeBezel").needs(&[Need::Media(Media::Bezel)]),
    switch(tr("BOX BACKSIDE"), "ScrapeBoxBack").needs(&[Need::Media(Media::BoxBack)]),
    switch(tr("MAP"), "ScrapeMap").needs(&[Need::Media(Media::Map)]),
    switch(tr("MANUAL"), "ScrapeManual").needs(&[Need::Media(Media::Manual)]),
    switch(tr("PADTOKEY SETTINGS"), "ScrapePadToKey").needs(&[Need::Media(Media::PadToKey)]),
    group(tr("MANUAL SCRAPE")),
    own(Action::IncludedScrapers),
];
