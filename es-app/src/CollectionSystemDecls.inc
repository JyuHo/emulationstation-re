
// type						name            long name                 default sort					  theme folder               isCustom     displayIfEmpty
{ AUTO_ALL_GAMES, "all", _("all games"), FileSorts::FILENAME_ASCENDING, "auto-allgames", false, true },
    { AUTO_LAST_PLAYED, "recent", _("last played"), FileSorts::LASTPLAYED_ASCENDING, "auto-lastplayed", false, true },
    { AUTO_FAVORITES, "favorites", _("favorites"), FileSorts::FILENAME_ASCENDING, "auto-favorites", false, true },
    { AUTO_AT2PLAYERS, "2players", _("2 players"), FileSorts::FILENAME_ASCENDING, "auto-at2players", false, true },
    { AUTO_AT4PLAYERS, "4players", _("4 players"), FileSorts::FILENAME_ASCENDING, "auto-at4players", false, true },
    { AUTO_NEVER_PLAYED, "neverplayed", _("never played"), FileSorts::FILENAME_ASCENDING, "auto-neverplayed", false, true },
    { AUTO_RETROACHIEVEMENTS, "retroachievements", _("RetroAchievements"), FileSorts::FILENAME_ASCENDING, "auto-retroachievements", false, true },

    // Arcade meta
    { AUTO_ARCADE, "arcade", _("arcade"), FileSorts::FILENAME_ASCENDING, "arcade", false, true },
    { AUTO_VERTICALARCADE, "vertical", _("vertical arcade"), FileSorts::FILENAME_ASCENDING, "auto-verticalarcade", false, true },
    { AUTO_LIGHTGUN, "lightgun", _("lightgun games"), FileSorts::FILENAME_ASCENDING, "auto-lightgun", false, true },
    { AUTO_WHEEL, "wheel", _("wheel games"), FileSorts::FILENAME_ASCENDING, "auto-wheel", false, true },
    { AUTO_TRACKBALL, "trackball", _("trackball games"), FileSorts::FILENAME_ASCENDING, "auto-trackball", false, true },
    { AUTO_SPINNER, "spinner", _("spinner games"), FileSorts::FILENAME_ASCENDING, "auto-spinner", false, true },

// Custom collection
{
	CUSTOM_COLLECTION, myCollectionsName, _("collections"), FileSorts::FILENAME_ASCENDING, "custom-collections", true, true
}
