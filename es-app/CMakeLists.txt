project("emulationstation")

set(ES_HEADERS	
    ${CMAKE_CURRENT_SOURCE_DIR}/src/EmulationStation.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/FileData.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GameTree.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GameLauncher.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GameLaunchInput.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GameLauncherFiles.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/LaunchGameOptions.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GamePads.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/HotkeyExitWatcher.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PadToKey.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileTag.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/FileSorts.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/MetaData.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/MetaDataInternal.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformId.h    
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SystemConfigAdditions.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SystemConfigFile.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SystemConfigMerge.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SystemData.h    
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataSortHost.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Gamelist.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/EmulatorChoices.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GameVersions.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/Genres.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/FileFilterIndex.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SystemScreenSaver.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/CollectionSystemManager.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/NetworkThread.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/ContentInstaller.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/WifiSlots.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/CatalogInstaller.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/CatalogInstallerUtils.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/CatalogPaths.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/bezels/TheBezelProject.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/bezel/GameBezel.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/bezel/X11BezelOverlay.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/updates/Release.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/updates/SelfUpdater.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/updates/UpdateChannel.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/UpdateOffer.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/system/SystemServices.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/system/SystemServicesInternal.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/EmulatorCatalog.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/CatalogSystemConfig.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ThreadedScraper.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThreadedHasher.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThreadedBluetooth.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemRandomPlaylist.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/LangParser.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/LedColor.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/KeyboardMapping.h	
	${CMAKE_CURRENT_SOURCE_DIR}/src/services/HttpServerThread.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/services/HttpServerThreadInternal.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/services/HttpApi.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/services/WebGamesHost.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/services/WebAnswer.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/services/WebRequests.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/RetroAchievements.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/RetroAchievementsData.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/RetroAchievementsInternal.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/RetroAchievementsGameModel.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/RetroAchievementsModel.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/SaveState.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateRepository.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateConfigFile.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateLayouts.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/CustomFeatures.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/CustomFeaturesResult.h

    # GuiComponents    
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/ScraperSearchComponent.h    

    # Guis    
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMetaDataEd.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/MetadataListChoices.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGameScraper.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GameActions.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGameOptions.h    
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGamelistOptions.h    
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGeneralScreensaverOptions.h 
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenu.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuInternal.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuPages.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiSettings.h    
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/UiTextsHost.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/KeyMappingSigns.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/OnlineTexts.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiScraperStart.h		
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiHashStart.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGamelistFilter.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiCollectionSystemsOptions.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/CollectionsPageLists.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiLoading.h # batocera
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiInstallerPage.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/InstallerChoices.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/InstallerRow.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/InstallerTexts.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiThemeInstaller.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiBezelInstaller.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiEmulatorCatalog.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/EmulatorCatalogRows.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiNetPlay.h # batocera
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/NetPlayGame.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiNetPlaySettings.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/LaunchFollower.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/LaunchLock.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/online/OnlineAvatar.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/online/OnlineCanvas.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/online/OnlineColor.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/online/OnlineFilter.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/online/OnlineKeyboard.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/online/OnlineKey.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/online/OnlineNextKey.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/online/OnlinePage.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/online/OnlineProfile.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnline.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineChallenges.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/OnlineChallengeRows.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineProfile.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineRanking.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineKey.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineVersus.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/Versus.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusMatch.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusMeeting.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusAgreement.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusSocket.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusTunnel.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusTunnelGame.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusJoin.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusJoinHost.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusReferee.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusServerAddress.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusMailbox.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusProgram.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusNews.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusPlayers.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusOffer.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusPresence.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusProgress.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusQuickMatch.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusRanking.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusRelays.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusSearch.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusServer.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusWait.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusCartridges.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusFiles.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusAppText.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusGames.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusGamesFiles.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusGamesHost.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusHttp.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusPlay.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiVersus.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineOpponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiVersusSearch.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/challenges/Challenge.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/challenges/ChallengeGamesHost.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/challenges/ChallengePlay.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/challenges/ChallengeRanking.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/challenges/ChallengeServer.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/challenges/Challenges.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiChallenge.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiChallengeText.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiChallengesSettings.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineServices.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineSettings.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiScraperAccounts.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiServiceList.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/online/ServiceState.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRetroAchievements.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/AchievementPages.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRetroAchievementsSettings.h	
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRommSettings.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRommSettingsSwitches.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/SettingsRowRomm.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRommSettingsText.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRommPairing.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRommDownload.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRommSaves.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRommBios.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommConfig.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommUrl.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommClient.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommJson.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommAuth.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommMedia.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommPlatforms.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommCatalog.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommCatalogConvert.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommWork.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommMediaCache.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommMediaCacheInternal.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSync.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSyncInternal.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSyncRunInternal.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommDownloader.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommDownloaderInternal.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommFetchPlan.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommCollections.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommCollectionsData.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommFirmwareList.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommPlaySessions.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSaveLayout.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSaveLayoutInternal.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSaves.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSavesInternal.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommBios.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommBiosData.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiSystemInformation.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/SystemInformationRows.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiBluetoothDevices.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiBluetoothDeviceOptions.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiWifi.h # batocera
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiImageViewer.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiVideoViewer.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/ViewerDocument.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiImageViewerZoom.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiBios.h # batocera	
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiControllersSettings.h # batocera
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGyroCalibration.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiKeyMappingEditor.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiKeyMappingEditorEntry.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiKeyMappingEditorMetrics.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiKeyboardLayout.h	
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGameAchievements.h		
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiSaveState.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiFileBrowser.h	
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiFavoriteMusicSelector.h	

    # Scrapers
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/Scraper.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScraperKeyFormat.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScraperKeys.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/GamesDBData.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/GamesDBResult.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/GamesDBJSONScraper.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/GamesDBJSONScraperResources.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/GamesDBJSONContext.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ArcadeDBData.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ArcadeDBJSONScraper.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/HfsDBData.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/HfsDBScraper.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/HfsDBInternal.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/IGDBData.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/IGDBScraper.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/SteamRequest.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/SteamScraper.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/SteamScraperCommon.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/SteamGridDBArtwork.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/SteamGridDBData.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/SteamGridDBScraper.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/SteamStoreData.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScreenScraper.h    

    # Views
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/BasicGameListView.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/CarouselGameListView.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/DetailedGameListView.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/IGameListView.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/ISimpleGameListView.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/ListPopup.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/GridGameListView.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/VideoGameListView.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/DetailedContainer.h	
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/GameNameFormatter.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/GameMedia.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/GameBadges.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/GameFacts.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/GamePictures.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/SystemView.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/StartingGame.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/SystemViewDrawnExtras.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/ViewController.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/UIModeController.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/SystemViewHosts.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/ViewControllerLaunchHosts.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/ViewControllerLaunchBiosHost.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/ViewControllerSaveStateHost.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/DetailedContainerHosts.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/GameNameFormatterHost.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/GameFactsHost.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/GameListViewHosts.h

    ${CMAKE_CURRENT_SOURCE_DIR}/src/ApiSystem.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ApiSystemXml.h # batocera
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ZaparooSupport.h
)

set(ES_SOURCES
    # first: the longest file to compile, so that a parallel build starts it early
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenu.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuInternal.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuEntryPoints.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuQuit.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuQuitSong.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuRows.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuFacts.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuUpdates.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/UpdateOffer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuDeveloper.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuDeveloperTools.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuFolders.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuSystem.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuSystemRegion.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuSystemMisc.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuSystemAudio.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuSound.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuUI.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuGames.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuGameDefaults.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuGamesEmulators.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuFeatures.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuFeaturesControls.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuFeaturesOptions.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuFeaturesGroups.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuTheme.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuThemeSubsets.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuThemeGamelist.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuThemeApply.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuThemeFiles.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuDecorations.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuConfiguration.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuConfigurationRows.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuConfigurationOptions.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuNetwork.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMenuWifi.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/FileData.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataPathsHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataInternal.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataMedia.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataMediaHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataFlags.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataLaunch.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataLaunchCodes.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataLaunchGame.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataLaunchPrepare.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataContent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataContentHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataEmulator.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataEmulatorHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataEmulatorViews.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataHash.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataMisc.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataFolder.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataFolderHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataFolderObjectsHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataFolderSettingsHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataFolderItemsHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataVersions.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataGameVersionHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataFolderWalk.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataFolderChildren.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileDataCollection.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GameLauncher.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GameLauncherSelectionHost.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GameLaunchInput.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GameLauncherFiles.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GamePads.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/HotkeyExitWatcher.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ControlCenter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ControlCenterInternal.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ControlCenterCapture.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ControlCenterX11.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ControlCenterSaveStates.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ControlCenterMelonDS.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ControlCenterMelonDSStates.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ControlCenterShow.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ControlCenterHeld.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ControlCenterHide.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PadToKey.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PadToKeyEmit.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PadToKeyKeyboard.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PadToKeyMouse.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PadToKeyPads.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PadToKeyPoll.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileTag.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/FileSorts.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SystemStart.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/MainInternal.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/MainArgs.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/MainArgsSystem.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/MainFolders.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/MainNoGames.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/MainStartup.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/MainVideo.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/MainLoop.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/MetaData.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/MetaDataTables.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/MetaDataXml.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/MetaDataImport.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformId.cpp    
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SystemConfigAdditions.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SystemConfigFile.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SystemConfigMerge.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SystemData.cpp    
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataLoad.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataLoadConfig.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataLoadSystem.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataIndex.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataFeatures.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataFeatureChecks.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataFeatureChecksHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataTheme.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataEmulator.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataEmulatorHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataCounts.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataGroupFolders.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataGroupMembers.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataGroups.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataSelectionHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataSelectionSettingsHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataSettings.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataProperty.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataPropertyHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataPropertyRules.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataPropertyStats.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataSystems.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataSort.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemDataSortHost.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Gamelist.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GameVersions.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GamelistGames.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GamelistInternal.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GamelistWrite.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GamelistLoad.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GamelistRemoteMedia.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GamelistRemoteMedia.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GamelistNode.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GamelistWrite.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GamelistRecovery.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GamelistMaintenance.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GamelistCleanup.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/Genres.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/GenresHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/GenresQuery.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/GenresConvert.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/GameGenre.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/FileFilterIndex.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileFilterIndexDecls.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileFilterIndexDisplay.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileFilterIndexDisplayHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileFilterIndexFilters.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileFilterIndexKeys.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileFilterIndexManage.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileFilterIndexShow.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileFilterIndexText.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/FileFilterIndexTraits.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CollectionFilter.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CollectionFilterCreate.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CollectionFilterLoad.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CollectionFilterSave.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ScreenSaverHost.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ScreenSaverHostFiles.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ScreenSaverHostGames.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ScreenSaverHostActions.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SystemScreenSaver.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SystemScreenSaverInternal.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SystemScreenSaverStart.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SystemScreenSaverMedia.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GameScreenSaverBase.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/GameScreenSaverDecorations.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ImageScreenSaver.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/VideoScreenSaver.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/CollectionSystemManager.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CollectionSystemAuto.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CollectionSystemConfig.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CollectionSystemCore.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CollectionSystemLifecycle.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CollectionSystemSort.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CollectionSystemCustom.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CollectionSystemDecls.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CollectionSystemDecls.inc
	${CMAKE_CURRENT_SOURCE_DIR}/src/CollectionSystemDisplay.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CollectionSystemInternal.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/CollectionSystemMetadata.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CollectionSystemNames.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CollectionSystemPaths.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/GamesFolder.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CollectionSystemRefresh.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CollectionSystemSave.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CollectionSystemReload.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CollectionSystemToggle.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CollectionSystemView.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/NetworkThread.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ContentInstaller.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ContentInstallerVisualCpp.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/WifiSlots.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/CatalogInstaller.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/CatalogInstallerArchive.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/CatalogInstallerCoreInstall.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/CatalogInstallerCoreUninstall.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/CatalogInstallerEmulatorInstall.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/CatalogInstallerEmulatorUninstall.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/CatalogInstallerProcess.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/CatalogInstallerShortcut.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/CatalogInstallerCoreFile.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/CatalogInstallerTar.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/CatalogInstallerVisualCpp.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/CatalogInstallerPrograms.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/CatalogInstallerState.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/CatalogInstallerUtils.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/CatalogPaths.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/CatalogAdapters.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/bezels/TheBezelProject.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/bezel/GameBezel.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/bezel/X11BezelOverlay.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/updates/Release.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/updates/SelfUpdater.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/updates/SelfUpdaterRelease.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/updates/UpdateChannel.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/system/SystemServices.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/system/SystemServicesAnswers.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/system/SystemServicesWifi.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/system/SystemServicesBluetooth.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/system/SystemServicesTime.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/system/SystemServicesKeyboard.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/WaylandUtil.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/system/SystemServicesAudio.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/EmulatorCatalog.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/InstalledFolder.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/CatalogInstallerMoved.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/CatalogSystemConfig.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ThreadedScraper.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThreadedHasher.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThreadedBluetooth.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemRandomPlaylist.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SystemRandomPlaylistHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/LangParser.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/KeyboardMappingLoad.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/KeyboardMappingSave.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/KeyboardMappingQuery.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/KeyboardMappingUpdate.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/KeyboardMappingViews.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/services/HttpServerThread.cpp	
	${CMAKE_CURRENT_SOURCE_DIR}/src/services/HttpServerThreadSystem.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/services/HttpServerThreadGames.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/services/HttpServerThreadActions.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/services/HttpServerThreadGamelist.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/services/HttpApi.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/services/WebGamesHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/services/WebAnswer.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/services/WebRequests.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/services/HttpApiAchievements.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/RetroAchievements.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/RetroAchievementsData.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/RetroAchievementsDataSummary.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/RetroAchievementsGame.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/RetroAchievementsRunningGame.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/RetroAchievementsUser.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/RetroAchievementsInfo.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/RetroAchievementsInfoOutput.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/RetroAchievementsInfoRust.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/RetroAchievementsHashTable.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/RetroAchievementsHashLibrary.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/RetroAchievementsAccount.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/RommPageText.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/RommSwitchesSort.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/RommSwitchesState.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SaveState.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateConfigHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateStateHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateSettersHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateRuntimeHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateFilesHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateRepository.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateRepositoryScan.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateRepositoryQuery.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateRepositorySlots.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateRepositoryDefaults.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateSelection.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateConfig.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateLayouts.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateConfigMatch.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/N64Identity.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/GameIdentity.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/UinputKeyboard.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/StateHotkey.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateConfigFile.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateConfigRegistry.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateGameKey.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CustomFeatures.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CustomFeature.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CustomFeatureHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CustomFeaturesHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CustomFeaturesFiles.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CustomFeaturesLoader.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CustomFeaturesResult.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/EmulatorFeatures.cpp

    # GuiComponents    
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/ScraperSearchComponent.cpp	
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/ScraperSearchAsync.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/ScraperSearchAsync.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/ScraperSearchResults.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/ScraperSearchUpdate.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/ScraperSearchUpdateHost.cpp

    # Guis    
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMetaDataEd.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMetaDataEdButtons.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMetaDataEdClose.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMetaDataEdFetch.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMetaDataEdFrame.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMetaDataEdInput.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMetaDataEdLists.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMetaDataEdRows.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMetaDataEdSave.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMetaDataEdSaveRust.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMetaDataEdTexts.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMetaDataEdValues.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGameScraper.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGameOptions.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGameOptionsVersions.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGameOptionsCollections.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGameOptionsCollectionDialog.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGameOptionsDelete.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GameActionsLaunch.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGameOptionsGameActions.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGameOptionsHeader.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGameOptionsInput.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GameActionsMedia.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGameOptionsAchievements.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGameOptionsMetaData.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GameActionsEdit.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGameOptionsFacts.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGameOptionsRows.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGameOptionsSize.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGameOptionsZaparoo.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGamelistOptions.cpp    
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGamelistOptionsCollectionActions.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGamelistOptionsCollectionDelete.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGamelistOptionsJumpRow.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGamelistOptionsSortRow.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGamelistOptionsCollections.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGamelistOptionsDestructor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGamelistOptionsFilter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGamelistOptionsInput.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGamelistOptionsJump.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGamelistOptionsNavigation.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGamelistOptionsView.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGamelistOptionsFacts.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGamelistOptionsRows.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGeneralScreensaverOptions.cpp    
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiSettings.cpp    
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiSettingsPart.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiSettingsPartChange.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiSettingsPartChoices.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiSettingsPartRows.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiSettingsPartText.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiSettingsRows.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/SettingsRow.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/SettingsRowAfter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/SettingsRowNeed.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/SettingsRowRomm.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/SettingsRowScript.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/SettingsRowSound.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/SettingsRowValue.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiSettingsTextRows.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiScraperStart.cpp		
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiScraperStartScrapePage.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiScraperStartSearches.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiScraperStartSettingsPage.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiHashStart.cpp	
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGamelistFilter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiCollectionSystemsOptions.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiCollectionSystemsOptionsDisplay.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiCollectionSystemsOptionsCollections.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/CollectionsPageHelpers.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/CollectionsCustomHelpers.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiScraperStartHost.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiCollectionSystemsOptionsCreation.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiCollectionSystemsOptionsSave.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiInstallerPage.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/InstallerChoices.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/InstallerRow.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiThemeInstaller.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiBezelInstaller.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiEmulatorCatalog.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiEmulatorCatalogList.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiEmulatorCatalogOpen.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiNetPlay.cpp # batocera
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiNetPlayEntry.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiNetPlayEntry.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiNetPlayRequest.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiNetPlayList.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiNetPlayLan.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiNetPlayLaunch.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/NetPlayGame.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiNetPlaySettings.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/LaunchFollower.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/LaunchLock.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/online/OnlineAvatar.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/online/OnlineCanvas.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/online/OnlineCanvasPicture.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/online/OnlineCanvasText.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/online/OnlineFilter.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/online/OnlineFilterSelection.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/online/OnlineKeyboard.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/online/OnlineKey.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/online/OnlineNextKey.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/online/OnlinePage.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/online/OnlinePageFilter.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/online/OnlineProfile.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnline.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlinePanelList.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineDraw.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineChallenges.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineChallengesFilter.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineChallengesData.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineChallengesDraw.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineChallengesRanking.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineChallengesScores.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineProfile.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineProfileActions.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineKey.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineKeyActions.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineKeyDraw.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineKeyReplace.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineProfileDraw.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineProfileMove.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineRankingDraw.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineRanking.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineVersus.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineVersusFilter.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineVersusActions.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineVersusRanking.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineVersusDraw.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/Versus.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusCartridges.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusFiles.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusFilesText.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusGames.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusGamesFiles.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusGamesHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusGamesLoad.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusGamesFind.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusHttp.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusMeeting.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusAgreement.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusSocket.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusTunnel.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusTunnelGame.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusJoin.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusJoinHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusReferee.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusServerAddress.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusMailbox.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusProgram.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusNews.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusPlayers.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusOffer.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusPresence.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusProgress.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusQuickMatch.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusRanking.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusRelays.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusSearch.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusServer.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusWait.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/versus/VersusPlay.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiVersus.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiVersusHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiVersusJoin.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineOpponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineOpponentDraw.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineOpponentQuestion.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiVersusSearch.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/challenges/Challenge.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/challenges/ChallengeGames.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/challenges/ChallengeGamesHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/challenges/ChallengePlay.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/challenges/ChallengeRanking.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/challenges/ChallengeServer.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/challenges/ChallengeServerRequest.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/challenges/Challenges.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/challenges/ChallengesLoad.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiChallenge.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiChallengeScores.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiChallengeText.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiChallengesSettings.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineButtons.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineServices.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiOnlineSettings.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiScraperAccounts.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiServiceList.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/online/ServiceState.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRetroAchievements.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/AchievementPages.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRetroAchievementsSettings.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRommSettings.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRommSettingsActions.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRommSettingsConnection.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRommSettingsLibrary.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRommSettingsMedia.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRommSettingsRows.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRommSettingsSwitches.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRommSettingsPairing.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRommSettingsServer.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRommSettingsSwitch.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRommPairing.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRommDownload.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRommSaves.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRommBios.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommConfig.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommUrl.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommClient.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommJson.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommAuth.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommMedia.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommPlatforms.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommCatalog.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommCatalogConvert.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommCatalogPrepare.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommCatalogSnapshot.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommCatalogInject.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommWork.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommMediaCache.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommMediaCacheViewed.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommMediaCachePlan.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommMediaCacheDemand.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommMediaCacheDemandQueue.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommMediaCacheDemandPlan.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommMediaCacheApply.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommMediaCacheWorker.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSync.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSyncData.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSyncFetch.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSyncMedia.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSyncMediaSelect.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSyncRecord.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSyncSnapshot.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSyncStoredMedia.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSyncStoredMedia.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommDownloader.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommDownloaderState.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommDownloaderBatocera.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommDownloaderGame.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommDownloaderPlace.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommFetchPlan.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommCollections.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommCollectionsData.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommFirmwareList.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommPlaySessions.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSaveLayout.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSaveLayoutLocal.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSaveLayoutZip.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSaveLayoutPlace.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSaves.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSavesRefs.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSavesUpload.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSavesDownload.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSavesSync.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSavesBatch.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommBios.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommBiosData.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiSystemInformation.cpp	
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/SystemInformationRows.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiBluetoothDevices.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiBluetoothDeviceOptions.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiWifi.cpp # batocera
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiImageViewer.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiImageViewerZoom.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/ViewerDocument.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiVideoViewer.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiBios.cpp # batocera	
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiControllersSettings.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiControllersSettingsPlayers.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiControllersSettingsSetup.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiControllersSettingsGyro.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGyroCalibration.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiKeyMappingEditor.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiKeyMappingEditorActions.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiKeyMappingEditorEntry.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiKeyMappingEditorEntryLayout.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiKeyMappingEditorInput.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiKeyMappingEditorLayout.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiKeyMappingEditorList.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiKeyMappingEditorSetup.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiKeyboardLayout.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiGameAchievements.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiSaveState.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiSaveStateTiles.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiControlCenter.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiControlCenterInput.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiControlCenterLayout.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiControlCenterRender.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiControlCenterSystemInfo.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiControlCenterSystemInfo.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiRenderDemo.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiFileBrowser.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiFavoriteMusicSelector.cpp

    # Scrapers
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/Scraper.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScraperRegistry.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScraperHasMedia.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScraperMediaSupported.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScraperSearchHandle.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScraperHttpRequest.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScraperResolveHandle.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScraperResolvePlan.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScraperImageDownload.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScraperImageFinish.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScraperResizeImage.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScraperMediaPath.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScraperParams.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScraperKeyFormat.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScraperKeys.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/GamesDBData.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/GamesDBResult.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/GamesDBJSONScraper.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/GamesDBJSONScraperResources.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/GamesDBResourcesInit.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/GamesDBJSONContext.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/GamesDBJSONRefusal.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/GamesDBJSONRequest.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ArcadeDBData.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ArcadeDBJSONScraper.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/HfsDBData.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/HfsDBScraper.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/HfsDBPlatforms.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/HfsDBResult.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScraperDate.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/HfsDBRequest.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/IGDBData.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/IGDBScraper.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/SteamRequest.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/SteamScraper.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/SteamScraperCommon.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/SteamScraperHost.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/SteamScraperResult.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/SteamGridDBArtwork.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/SteamGridDBData.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/SteamGridDBScraper.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/SteamStoreData.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScreenScraperScraper.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScreenScraperGame.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScreenScraperConfig.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScreenScraperConfigUrls.cpp

    # Views
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/BasicGameListView.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/CarouselGameListView.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/DetailedGameListView.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/IGameListView.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/ISimpleGameListView.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/ISimpleGameListViewNavigation.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/ISimpleGameListViewInput.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/ISimpleGameListViewActions.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/ISimpleGameListViewLetters.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/ISimpleGameListViewOnAction.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/GameMedia.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/ISimpleGameListViewHelp.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/ISimpleGameListViewPrompts.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/ISimpleGameListViewPlaceholder.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/GridGameListView.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/VideoGameListView.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/DetailedContainer.cpp	
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/DetailedContainerDestructor.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/DetailedContainerComponents.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/DetailedContainerLabels.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/DetailedContainerTheme.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/DetailedContainerFolder.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/DetailedContainerControls.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/DetailedContainerAppearance.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/DetailedContainerIcons.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/DetailedContainerMedia.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/DetailedContainerText.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/DetailedContainerStoryboard.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/DetailedContainerStoryboardActivate.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/DetailedContainerStoryboardComponents.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/DetailedContainerStoryboardDisable.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/DetailedContainerHost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/GameNameFormatter.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/GameBadges.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/GameFacts.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/gamelist/GamePictures.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/SystemView.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/SystemViewTheme.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/SystemViewThemeElements.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/SystemViewInput.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/SystemViewNavigation.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/SystemViewCursor.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/SystemViewVisible.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/SystemViewCursorMove.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/SystemViewRender.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/SystemViewScene.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/SystemViewDrawnExtras.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/SystemViewExtras.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/SystemViewHelp.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/ViewController.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/ViewControllerNavigate.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/ViewControllerLaunch.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/ViewControllerLaunchRun.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/ViewControllerVersions.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/ViewControllerLists.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/ViewControllerListsCreate.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/ViewControllerInput.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/ViewControllerStage.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/views/ViewControllerReload.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/views/UIModeController.cpp

    ${CMAKE_CURRENT_SOURCE_DIR}/src/ApiSystem.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ApiSystemXml.cpp # batocera
	${CMAKE_CURRENT_SOURCE_DIR}/src/ApiSystemInternal.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/ApiSystemScripts.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/ApiSystemWifi.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ApiSystemDisplay.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ApiSystemLed.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ApiSystemLedColours.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ApiSystemLedbright.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ApiSystemLedMode.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ApiSystemTheme.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ApiSystemPackages.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ApiSystemArchive.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ApiSystemPdf.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ApiSystemInfo.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ApiSystemBios.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ApiSystemExternal.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ApiSystemInput.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ApiSystemDrives.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ApiSystemMisc.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ApiSystemCommands.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ApiSystemPrograms.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ZaparooSupport.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/BuildInfo.cpp
)

#-------------------------------------------------------------------------------
# define target
include_directories(${COMMON_INCLUDE_DIRS} ${CMAKE_CURRENT_SOURCE_DIR}/src)
es_windows_sources(ES_SOURCES)
if(WIN32)
    # LayeredWindow.cpp takes its place
    list(REMOVE_ITEM ES_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/bezel/X11BezelOverlay.cpp)
    list(APPEND ES_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/src/windows/ApiSystemWindows.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/windows/RegistryValue.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/windows/WindowsLayout.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/windows/WindowsLayoutHost.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/windows/SystemInformationGraphics.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/windows/SystemInformationValues.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/windows/bezel/BezelPicture.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/windows/bezel/GameBezelTick.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/windows/bezel/LayeredWindow.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/windows/updates/SelfUpdateInstall.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/windows/updates/UpdateInstallerHelper.cpp)
    enable_language(RC)
    # Windows then looks for the libraries in runtime/, where packaging/windows/gather.sh puts them with runtime.manifest
    option(ES_LIBS_FOLDER "Windows: the libraries are in runtime/, not next to ES" OFF)
    if(ES_LIBS_FOLDER)
        set(ES_LIBS_DEPENDENCY "  <dependency><dependentAssembly>
    <assemblyIdentity type=\"win32\" name=\"runtime\" version=\"1.0.0.0\"/>
  </dependentAssembly></dependency>\n")
    endif()
    set(ES_MANIFEST ${CMAKE_CURRENT_BINARY_DIR}/emulationstation.manifest)
    configure_file(${CMAKE_SOURCE_DIR}/packaging/windows/emulationstation.manifest ${ES_MANIFEST} @ONLY)
    configure_file(${CMAKE_SOURCE_DIR}/packaging/windows/emulationstation.rc emulationstation.rc @ONLY)
    set_property(SOURCE ${CMAKE_CURRENT_BINARY_DIR}/emulationstation.rc PROPERTY OBJECT_DEPENDS ${ES_MANIFEST})
    list(APPEND ES_SOURCES ${CMAKE_CURRENT_BINARY_DIR}/emulationstation.rc)
endif()
# (WIN32: without a console window behind ES)
add_executable(emulationstation WIN32 ${ES_SOURCES} ${ES_HEADERS})

# Xlib's Window typedef clashes with ES's Window class, which the PCH brings in.
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/src/bezel/X11BezelOverlay.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ControlCenterX11.cpp
    PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
set_property(SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/src/BuildInfo.cpp APPEND PROPERTY
    COMPILE_DEFINITIONS ES_VERSION_STRING="${ES_VERSION_RESOLVED}")
target_link_libraries(emulationstation ${COMMON_LIBRARIES} es-core es-launcher ${ES_X11_LIBRARIES})
if(ES_PCH)
    target_precompile_headers(emulationstation PRIVATE ${ES_PRECOMPILED_HEADERS})
endif()

# libes-launcher.so is installed in the lib folder of the same prefix; outside the default
# library paths (/usr/local/lib on some systems) the executable still finds it
set_target_properties(emulationstation PROPERTIES INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}")

# Wayland layer-shell overlay helper: a small separate process, like Batocera's overlay. It is
# optional and only built when libwayland-client and libpng are available.
find_package(PNG QUIET)
if(PKG_CONFIG_FOUND)
	pkg_check_modules(WAYLAND_CLIENT QUIET wayland-client)
endif()
if(PNG_FOUND AND WAYLAND_CLIENT_FOUND)
	add_executable(es-bezel-overlay
		${CMAKE_CURRENT_SOURCE_DIR}/src/bezel/wayland/WaylandBezelOverlay.cpp
		${CMAKE_CURRENT_SOURCE_DIR}/src/utils/WaylandUtil.cpp
		${CMAKE_CURRENT_SOURCE_DIR}/src/bezel/wayland/wlr-layer-shell-unstable-v1-client-protocol.h
		${CMAKE_CURRENT_SOURCE_DIR}/src/bezel/wayland/wlr-layer-shell-unstable-v1-client-protocol-inline.h
		${CMAKE_CURRENT_SOURCE_DIR}/src/bezel/wayland/wlr-layer-shell-unstable-v1-protocol.c
		${CMAKE_CURRENT_SOURCE_DIR}/src/bezel/wayland/xdg-shell-protocol.c)
	target_include_directories(es-bezel-overlay PRIVATE
		${CMAKE_CURRENT_SOURCE_DIR}/src/bezel/wayland ${WAYLAND_CLIENT_INCLUDE_DIRS})
	target_link_libraries(es-bezel-overlay PRIVATE es-rust PNG::PNG ${WAYLAND_CLIENT_LIBRARIES})
	target_compile_definitions(es-bezel-overlay PRIVATE _GNU_SOURCE)
	target_compile_options(es-bezel-overlay PRIVATE -Wall -Wextra)
	set_target_properties(es-bezel-overlay PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
	install(TARGETS es-bezel-overlay RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
	target_compile_definitions(emulationstation PRIVATE ES_HAVE_WAYLAND_BEZEL)
	message("-- Wayland bezel overlay helper enabled")
else()
	message("-- Wayland bezel overlay helper disabled (libwayland-client or libpng not found)")
endif()

# Keep the executable at the top of the build folder, next to the compiled translations
# (locale/) and a link to the resources, so that it runs from there without installing.
set_target_properties(emulationstation PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
# (Windows only lets an administrator make links: they are copied there)
if(WIN32)
    set(ES_LINK_FOLDER copy_directory)
    set(ES_LINK_FILE copy_if_different)
else()
    set(ES_LINK_FOLDER create_symlink)
    set(ES_LINK_FILE create_symlink)
endif()
add_custom_command(TARGET emulationstation POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E ${ES_LINK_FOLDER} ${CMAKE_SOURCE_DIR}/resources ${CMAKE_BINARY_DIR}/resources
    COMMAND ${CMAKE_COMMAND} -E ${ES_LINK_FILE} ${CMAKE_SOURCE_DIR}/features/es_features.cfg ${CMAKE_BINARY_DIR}/es_features.cfg
    COMMAND ${CMAKE_COMMAND} -E ${ES_LINK_FILE} ${CMAKE_SOURCE_DIR}/controllers/es_input_batocera.cfg ${CMAKE_BINARY_DIR}/es_input_batocera.cfg
    COMMAND ${CMAKE_COMMAND} -E ${ES_LINK_FILE} ${CMAKE_SOURCE_DIR}/config/rom_folders.txt ${CMAKE_BINARY_DIR}/rom_folders.txt
    VERBATIM)

#-------------------------------------------------------------------------------
# unit tests: cmake -DES_TESTS=ON, then ctest

if(ES_TESTS)
    enable_testing()

    file(GLOB ES_JSON_SOURCES ${CMAKE_SOURCE_DIR}/es-core/src/utils/Json*.cpp)
    set(ES_STRINGUTIL_SOURCES
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/StringUtil.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/StringUtilBasics.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/StringUtilCompare.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/StringUtilExtract.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/StringUtilFormat.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/StringUtilHtml.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/StringUtilKorean.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/StringUtilMisc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/StringUtilNumbers.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/StringUtilFloats.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/StringUtilUnicode.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/StringUtilCursor.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/StringUtilUnicodeTables.cpp)

    add_executable(es-app-catalog-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/catalog_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/EmulatorCatalog.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/InstalledFolder.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/CatalogSystemConfig.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/CatalogPaths.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlNode.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/Sha256.cpp
        ${ES_STRINGUTIL_SOURCES})
    target_include_directories(es-app-catalog-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/es-core/src
        ${CMAKE_SOURCE_DIR}/external)
    target_link_libraries(es-app-catalog-tests PRIVATE pugixml es-rust)
    target_compile_options(es-app-catalog-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-app-catalog-tests COMMAND es-app-catalog-tests)

    add_executable(es-app-challenge-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/challenge_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/challenges/Challenge.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/online/OnlineFilter.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/online/OnlineFilterSelection.cpp)
    target_include_directories(es-app-challenge-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-app-challenge-tests PRIVATE es-rust)
    target_compile_options(es-app-challenge-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-app-challenge-tests COMMAND es-app-challenge-tests)

    add_executable(es-app-versus-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/versus_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/versus/Versus.cpp)
    target_include_directories(es-app-versus-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-app-versus-tests PRIVATE es-rust)
    target_compile_options(es-app-versus-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-app-versus-tests COMMAND es-app-versus-tests)

    add_executable(es-app-versus-files-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/versus_files_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/versus/Versus.cpp)
    target_include_directories(es-app-versus-files-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-app-versus-files-tests PRIVATE es-rust)
    target_compile_options(es-app-versus-files-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-app-versus-files-tests COMMAND es-app-versus-files-tests)

    add_executable(es-app-versus-cartridge-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/versus_cartridge_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/versus/Versus.cpp)
    target_include_directories(es-app-versus-cartridge-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-app-versus-cartridge-tests PRIVATE es-rust)
    target_compile_options(es-app-versus-cartridge-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-app-versus-cartridge-tests COMMAND es-app-versus-cartridge-tests)

    add_executable(es-app-custom-features-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/custom_features_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/CustomFeatures.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/CustomFeaturesHost.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/CustomFeaturesFiles.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/CustomFeaturesLoader.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/CustomFeaturesResult.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/EmulatorFeatures.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlNode.cpp
        ${ES_STRINGUTIL_SOURCES})
    target_include_directories(es-app-custom-features-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-app-custom-features-tests PRIVATE es-rust)
    add_test(NAME es-app-custom-features-tests COMMAND es-app-custom-features-tests)

    add_executable(es-app-scraper-key-format-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/scraper_key_format_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScraperKeyFormat.cpp)
    target_include_directories(es-app-scraper-key-format-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(es-app-scraper-key-format-tests PRIVATE es-rust)
    target_compile_options(es-app-scraper-key-format-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-app-scraper-key-format-tests COMMAND es-app-scraper-key-format-tests)

    add_executable(es-app-steam-store-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/steam_store_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/SteamStoreData.cpp)
    target_include_directories(es-app-steam-store-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-app-steam-store-tests PRIVATE es-rust)
    target_compile_options(es-app-steam-store-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-app-steam-store-tests COMMAND es-app-steam-store-tests)

    add_executable(es-app-steamgriddb-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/steamgriddb_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/SteamGridDBData.cpp)
    target_include_directories(es-app-steamgriddb-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-app-steamgriddb-tests PRIVATE es-rust)
    target_compile_options(es-app-steamgriddb-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-app-steamgriddb-tests COMMAND es-app-steamgriddb-tests)

    add_executable(es-app-romm-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/romm_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommBiosData.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommPlatforms.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommUrl.cpp
        ${ES_STRINGUTIL_SOURCES})
    target_include_directories(es-app-romm-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-app-romm-tests PRIVATE es-rust)
    target_compile_options(es-app-romm-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-app-romm-tests COMMAND es-app-romm-tests)

    add_executable(es-app-update-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/update_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/updates/Release.cpp)
    target_include_directories(es-app-update-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-app-update-tests PRIVATE es-rust)
    target_compile_options(es-app-update-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-app-update-tests COMMAND es-app-update-tests)

    add_executable(es-app-update-channel-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/update_channel_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/updates/Release.cpp)
    target_include_directories(es-app-update-channel-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-app-update-channel-tests PRIVATE es-rust)
    target_compile_options(es-app-update-channel-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-app-update-channel-tests COMMAND es-app-update-channel-tests)

    add_executable(es-app-update-search-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/update_search_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/updates/Release.cpp)
    target_include_directories(es-app-update-search-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-app-update-search-tests PRIVATE es-rust)
    target_compile_options(es-app-update-search-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-app-update-search-tests COMMAND es-app-update-search-tests)

    add_executable(es-app-system-services-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/system_services_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/system/SystemServices.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/system/SystemServicesAnswers.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/system/SystemServicesWifi.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/system/SystemServicesBluetooth.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/system/SystemServicesTime.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/system/SystemServicesKeyboard.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/system/SystemServicesAudio.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/utils/WaylandUtil.cpp
        ${ES_JSON_SOURCES}
        ${ES_STRINGUTIL_SOURCES})
    target_include_directories(es-app-system-services-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-app-system-services-tests PRIVATE es-rust)
    target_compile_options(es-app-system-services-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-app-system-services-tests COMMAND es-app-system-services-tests)

    add_executable(es-app-wayland-util-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/wayland_util_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/utils/WaylandUtil.cpp)
    target_include_directories(es-app-wayland-util-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_compile_options(es-app-wayland-util-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-app-wayland-util-tests COMMAND es-app-wayland-util-tests)

    add_executable(es-app-http-file-access-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/http_file_access_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/services/HttpFileAccess.cpp
        ${ES_STRINGUTIL_SOURCES})
    target_include_directories(es-app-http-file-access-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-app-http-file-access-tests PRIVATE es-rust)
    target_compile_options(es-app-http-file-access-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-app-http-file-access-tests COMMAND es-app-http-file-access-tests)

    add_executable(es-app-savestate-selection-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/savestate_selection_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateSelection.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateConfig.cpp)
    target_include_directories(es-app-savestate-selection-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(es-app-savestate-selection-tests PRIVATE es-rust)
    target_compile_options(es-app-savestate-selection-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-app-savestate-selection-tests COMMAND es-app-savestate-selection-tests)

    add_executable(es-app-state-indexing-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/state_indexing_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateConfig.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateLayouts.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateConfigMatch.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/GameIdentity.cpp)
    target_include_directories(es-app-state-indexing-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-app-state-indexing-tests PRIVATE es-rust)
    target_compile_options(es-app-state-indexing-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-app-state-indexing-tests COMMAND es-app-state-indexing-tests)

    add_executable(es-app-duckstation-state-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/duckstation_state_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateConfig.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateLayouts.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateConfigMatch.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/GameIdentity.cpp)
    target_include_directories(es-app-duckstation-state-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-app-duckstation-state-tests PRIVATE es-rust)
    target_compile_options(es-app-duckstation-state-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-app-duckstation-state-tests COMMAND es-app-duckstation-state-tests)

    add_executable(es-app-psp-state-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/psp_state_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateConfig.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateLayouts.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateConfigMatch.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/GameIdentity.cpp)
    target_include_directories(es-app-psp-state-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-app-psp-state-tests PRIVATE es-rust)
    target_compile_options(es-app-psp-state-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-app-psp-state-tests COMMAND es-app-psp-state-tests)

    add_executable(es-core-image-tests
        ${CMAKE_SOURCE_DIR}/es-core/tests/image_io_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/tests/image_io_stubs.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/ImageIO.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/ImageIOStb.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/ImageIOSize.cpp)
    target_include_directories(es-core-image-tests PRIVATE
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-core-image-tests PRIVATE es-rust SDL3::SDL3 SDL3_image::SDL3_image)
    add_test(NAME es-core-image-tests COMMAND es-core-image-tests)

    add_executable(es-core-math-tests
        ${CMAKE_SOURCE_DIR}/es-core/tests/math_misc_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp)
    target_include_directories(es-core-math-tests PRIVATE
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-core-math-tests PRIVATE es-rust)
    add_test(NAME es-core-math-tests COMMAND es-core-math-tests)

    add_executable(es-core-math-clamp-tests
        ${CMAKE_SOURCE_DIR}/es-core/tests/math_clamp_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp)
    target_include_directories(es-core-math-clamp-tests PRIVATE
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-core-math-clamp-tests PRIVATE es-rust)
    add_test(NAME es-core-math-clamp-tests COMMAND es-core-math-clamp-tests)

    add_executable(es-core-shell-escape-tests
        ${CMAKE_SOURCE_DIR}/es-core/tests/shell_escape_tests.cpp
        ${ES_STRINGUTIL_SOURCES})
    target_include_directories(es-core-shell-escape-tests PRIVATE
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-core-shell-escape-tests PRIVATE es-rust)
    target_compile_options(es-core-shell-escape-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-core-shell-escape-tests COMMAND es-core-shell-escape-tests)

    add_executable(es-core-unicode-tests
        ${CMAKE_SOURCE_DIR}/es-core/tests/unicode_tests.cpp
        ${ES_STRINGUTIL_SOURCES})
    target_include_directories(es-core-unicode-tests PRIVATE
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_compile_options(es-core-unicode-tests PRIVATE -Wall -Wextra)
    target_link_libraries(es-core-unicode-tests PRIVATE es-rust)
    add_test(NAME es-core-unicode-tests COMMAND es-core-unicode-tests)

    add_executable(es-core-date-and-path-tests
        ${CMAKE_SOURCE_DIR}/es-core/tests/date_and_path_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemPath.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemRelative.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtil.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtilDateTime.cpp
        ${ES_STRINGUTIL_SOURCES})
    target_include_directories(es-core-date-and-path-tests PRIVATE
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-core-date-and-path-tests PRIVATE es-rust)
    add_test(NAME es-core-date-and-path-tests COMMAND es-core-date-and-path-tests)

    add_executable(es-core-replace-and-delete-tests
        ${CMAKE_SOURCE_DIR}/es-core/tests/replace_and_delete_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemArchive.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemCache.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemDirectory.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemPath.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemRelative.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemStat.cpp
        ${ES_STRINGUTIL_SOURCES})
    target_include_directories(es-core-replace-and-delete-tests PRIVATE
        ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_link_libraries(es-core-replace-and-delete-tests PRIVATE es-rust)
    add_test(NAME es-core-replace-and-delete-tests COMMAND es-core-replace-and-delete-tests)

    add_executable(es-core-damaged-values-tests
        ${CMAKE_SOURCE_DIR}/es-core/tests/damaged_values_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/Log.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/Paths.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsHost.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsLookup.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsSystem.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemArchive.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemCache.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemDirectory.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemFileIO.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemFormat.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemPath.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemRelative.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemStat.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/HtmlColor.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/MathExpr.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/MathExprMethods.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/MathExprServices.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtil.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtilDateTime.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/ZipFile.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_STRINGUTIL_SOURCES})
    target_include_directories(es-core-damaged-values-tests PRIVATE
        ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_link_libraries(es-core-damaged-values-tests PRIVATE SDL3::SDL3 es-rust)
    add_test(NAME es-core-damaged-values-tests COMMAND es-core-damaged-values-tests)

    add_executable(es-core-zip-tests
        ${CMAKE_SOURCE_DIR}/es-core/tests/zip_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemCache.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemDirectory.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemPath.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemRelative.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemStat.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/ZipFile.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_STRINGUTIL_SOURCES})
    target_include_directories(es-core-zip-tests PRIVATE
        ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_link_libraries(es-core-zip-tests PRIVATE es-rust)
    add_test(NAME es-core-zip-tests COMMAND es-core-zip-tests)

    add_executable(es-core-posted-functions-tests
        ${CMAKE_SOURCE_DIR}/es-core/tests/posted_functions_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PostedFunctions.cpp)
    target_include_directories(es-core-posted-functions-tests PRIVATE ${CMAKE_SOURCE_DIR}/es-core/src)
    add_test(NAME es-core-posted-functions-tests COMMAND es-core-posted-functions-tests)

    add_executable(es-core-http-request-tests
        ${CMAKE_SOURCE_DIR}/es-core/tests/http_request_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/HttpReq.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/Paths.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsHost.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsSystem.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsConfig.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsLookup.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemArchive.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemCache.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemDirectory.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemPath.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemRelative.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemStat.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/ZipFile.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_STRINGUTIL_SOURCES})
    target_include_directories(es-core-http-request-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-core-http-request-tests PRIVATE es-rust SDL3::SDL3)
    add_test(NAME es-core-http-request-tests COMMAND es-core-http-request-tests)

    add_executable(es-app-scraper-download-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/scraper_download_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScraperImageDownload.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScraperImageFinish.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/scrapers/ScraperResizeImage.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/HttpReq.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/Paths.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsHost.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsSystem.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsConfig.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsLookup.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemArchive.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemCache.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemDirectory.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemPath.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemRelative.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemStat.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/ZipFile.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_STRINGUTIL_SOURCES})
    target_include_directories(es-app-scraper-download-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-app-scraper-download-tests PRIVATE es-rust SDL3::SDL3 SDL3_image::SDL3_image)
    add_test(NAME es-app-scraper-download-tests COMMAND es-app-scraper-download-tests)

    add_executable(es-app-romm-client-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/romm_client_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommClient.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommUrl.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/HttpReq.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/Paths.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsHost.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsSystem.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsConfig.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsLookup.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemArchive.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemCache.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemDirectory.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemPath.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemRelative.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemStat.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/ZipFile.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_STRINGUTIL_SOURCES})
    target_include_directories(es-app-romm-client-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-app-romm-client-tests PRIVATE es-rust SDL3::SDL3)
    add_test(NAME es-app-romm-client-tests COMMAND es-app-romm-client-tests)

    # The same story played with the RomM code of v4.0.0, before its port to Rust, and with the one of ES. Both programs
    # have all of ES but its main(). Without "1 4" the test plays twelve stories instead of four
    if(NOT WIN32)
        set(ROMM_TESTS ${CMAKE_SOURCE_DIR}/rust/tests)
        set(ROMM_REFERENCE ${ROMM_TESTS}/reference/romm-v4.0.0)
        set(ES_OBJECTS $<FILTER:$<TARGET_OBJECTS:emulationstation>,EXCLUDE,/src/main[.]cpp>)
        # The files that the port did not change are not in the reference, and those that it added are not in v4.0.0
        file(GLOB ROMM_V4_SOURCES CONFIGURE_DEPENDS ${ROMM_REFERENCE}/romm/*.cpp)
        foreach(name RommBiosData RommClient RommCollectionsData RommFirmwareList RommMedia RommMediaCache
            RommMediaCachePlan RommPlatforms RommSaveLayoutPlace RommSaveLayoutZip RommSync RommSyncRecord RommUrl)
            list(APPEND ROMM_V4_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/romm/${name}.cpp)
        endforeach()

        add_executable(es-app-romm-scenario-v4 ${ROMM_TESTS}/romm_scenario.cpp ${ROMM_V4_SOURCES}
            $<FILTER:${ES_OBJECTS},EXCLUDE,/src/romm/>)
        target_include_directories(es-app-romm-scenario-v4 BEFORE PRIVATE ${ROMM_REFERENCE})
        add_executable(es-app-romm-scenario ${ROMM_TESTS}/romm_scenario.cpp ${ES_OBJECTS})
        foreach(scenario es-app-romm-scenario-v4 es-app-romm-scenario)
            target_compile_definitions(${scenario} PRIVATE $<TARGET_PROPERTY:emulationstation,COMPILE_DEFINITIONS>)
            target_include_directories(${scenario} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
                $<TARGET_PROPERTY:emulationstation,INCLUDE_DIRECTORIES>)
            target_link_libraries(${scenario} PRIVATE ${COMMON_LIBRARIES} es-core es-launcher ${ES_X11_LIBRARIES})
        endforeach()

        add_executable(es-app-romm-scenario-parity-tests ${ROMM_TESTS}/romm_scenario_parity_tests.cpp)
        add_test(NAME es-app-romm-scenario-parity-tests COMMAND es-app-romm-scenario-parity-tests
            $<TARGET_FILE:es-app-romm-scenario-v4> $<TARGET_FILE:es-app-romm-scenario> 1 4)
    endif()

    add_executable(es-core-full-disk-tests
        ${CMAKE_SOURCE_DIR}/es-core/tests/full_disk_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemArchive.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemCache.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemDirectory.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemPath.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemRelative.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemStat.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlNode.cpp
        ${ES_STRINGUTIL_SOURCES})
    target_include_directories(es-core-full-disk-tests PRIVATE
        ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_link_libraries(es-core-full-disk-tests PRIVATE es-rust)
    add_test(NAME es-core-full-disk-tests COMMAND es-core-full-disk-tests)

    add_executable(es-app-romm-save-files-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/romm_save_files_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSaveLayoutZip.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/romm/RommSaveLayoutPlace.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemArchive.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemCache.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemDirectory.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemFileIO.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemPath.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemRelative.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemStat.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtil.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtilDateTime.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/ZipFile.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_STRINGUTIL_SOURCES})
    target_include_directories(es-app-romm-save-files-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_link_libraries(es-app-romm-save-files-tests PRIVATE es-rust)
    add_test(NAME es-app-romm-save-files-tests COMMAND es-app-romm-save-files-tests)

    add_executable(es-core-game-end-tests
        ${CMAKE_SOURCE_DIR}/es-core/tests/game_end_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/PlatformGameEnd.cpp)
    target_include_directories(es-core-game-end-tests PRIVATE
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_compile_options(es-core-game-end-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-core-game-end-tests COMMAND es-core-game-end-tests)

    add_executable(es-core-game-stop-tests
        ${CMAKE_SOURCE_DIR}/es-core/tests/game_stop_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/PlatformGameEnd.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/PlatformGameStop.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/PlatformProcessTree.cpp)
    target_include_directories(es-core-game-stop-tests PRIVATE
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-core-game-stop-tests PRIVATE es-rust)
    target_compile_options(es-core-game-stop-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-core-game-stop-tests COMMAND es-core-game-stop-tests)

    add_executable(es-app-n64-state-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/n64_state_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateConfig.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateLayouts.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateConfigMatch.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/N64Identity.cpp)
    target_include_directories(es-app-n64-state-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-app-n64-state-tests PRIVATE es-rust)
    target_compile_options(es-app-n64-state-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-app-n64-state-tests COMMAND es-app-n64-state-tests)

    add_executable(es-app-n3ds-state-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/n3ds_state_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateConfig.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateLayouts.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/SaveStateConfigMatch.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/GameIdentity.cpp)
    target_include_directories(es-app-n3ds-state-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-app-n3ds-state-tests PRIVATE es-rust)
    target_compile_options(es-app-n3ds-state-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-app-n3ds-state-tests COMMAND es-app-n3ds-state-tests)

    add_executable(es-app-state-hotkey-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/state_hotkey_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/state_hotkey_stubs.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/StateHotkey.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/UinputKeyboard.cpp)
    target_include_directories(es-app-state-hotkey-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-app-state-hotkey-tests PRIVATE es-rust)
    target_compile_options(es-app-state-hotkey-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-app-state-hotkey-tests COMMAND es-app-state-hotkey-tests)
endif()

#-------------------------------------------------------------------------------
# set up CPack install stuff so `make install` does something useful

install(TARGETS emulationstation
    RUNTIME
    DESTINATION ${CMAKE_INSTALL_BINDIR})
# Desktop entry and icon, so ES-RE shows up in the applications menu.
install(FILES ${CMAKE_SOURCE_DIR}/packaging/emulationstation-re.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES ${CMAKE_SOURCE_DIR}/resources/splash.svg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
    RENAME emulationstation-re.svg)
install(DIRECTORY ${CMAKE_SOURCE_DIR}/resources
    DESTINATION ${CMAKE_INSTALL_DATADIR}/emulationstation)
# Default theme set, installed system-wide; users can install other themes.
install(DIRECTORY ${CMAKE_SOURCE_DIR}/themes/
    DESTINATION ${CMAKE_INSTALL_DATADIR}/emulationstation/themes)
# Options of each emulator in the per system and per game settings (checked by features/check_es_features.py).
# A user es_features.cfg in ~/.config/emulationstation replaces it; es_features_*.cfg files add to it.
install(FILES ${CMAKE_SOURCE_DIR}/features/es_features.cfg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/emulationstation)
# Batocera's controller mappings, used for a pad the player has not mapped (InputManager)
install(FILES ${CMAKE_SOURCE_DIR}/controllers/es_input_batocera.cfg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/emulationstation)
# Default systems, used when the user has no es_systems.cfg in ~/.config/emulationstation.
# The user copy and the system-wide ones in $XDG_CONFIG_DIRS take precedence.
install(FILES ${CMAKE_SOURCE_DIR}/config/es_systems.cfg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/emulationstation)
# Ports is an extra config, so it is merged even when the user has an
# es_systems_custom.cfg base.
install(FILES ${CMAKE_SOURCE_DIR}/config/es_systems_ports.cfg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/emulationstation)
# Emulators is also an extra config, merged even with an es_systems_custom.cfg base.
install(FILES ${CMAKE_SOURCE_DIR}/config/es_systems_emulators.cfg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/emulationstation)
# Standard system folders created in the folder of the games (Paths::installDefaultGames).
install(FILES ${CMAKE_SOURCE_DIR}/config/rom_folders.txt
    DESTINATION ${CMAKE_INSTALL_DATADIR}/emulationstation)
# Default port scripts, copied to ~/ROMs/ports on first start (OpenRA...).
install(DIRECTORY ${CMAKE_SOURCE_DIR}/ports/
    DESTINATION ${CMAKE_INSTALL_DATADIR}/emulationstation/ports
    FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
# Default emulator shortcuts, copied to ~/ROMs/emulators on first start.
install(DIRECTORY ${CMAKE_SOURCE_DIR}/emulators/
    DESTINATION ${CMAKE_INSTALL_DATADIR}/emulationstation/emulators
    FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE
    PATTERN "gamelist.xml" EXCLUDE)
install(FILES ${CMAKE_SOURCE_DIR}/emulators/gamelist.xml
    DESTINATION ${CMAKE_INSTALL_DATADIR}/emulationstation/emulators)

# Updates from the menu: es-re-update installs the latest release, pkexec runs it as root
# without a password for the active local session (polkit policy). ES_RELEASES_URL can be changed
# with -DES_RELEASES_URL=... (for example a local server that serves latest.json and the packages).
set(ES_RELEASES_URL "https://github.com/JyuHo/emulationstation-re/releases" CACHE STRING "Where the releases of EmulationStation-RE are published")
set(ES_UPDATE_HELPER "${CMAKE_INSTALL_FULL_LIBEXECDIR}/emulationstation-re/es-re-update")
configure_file(${CMAKE_SOURCE_DIR}/packaging/update/es-re-update.in
    ${CMAKE_CURRENT_BINARY_DIR}/es-re-update @ONLY)
configure_file(${CMAKE_SOURCE_DIR}/packaging/update/org.emulationstation-re.update.policy.in
    ${CMAKE_CURRENT_BINARY_DIR}/org.emulationstation-re.update.policy @ONLY)
target_compile_definitions(emulationstation PRIVATE
    ES_RELEASES_URL="${ES_RELEASES_URL}" ES_UPDATE_HELPER="${ES_UPDATE_HELPER}")
install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/es-re-update
    DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}/emulationstation-re)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.emulationstation-re.update.policy
    DESTINATION ${CMAKE_INSTALL_DATADIR}/polkit-1/actions)

# Debian package: configure with -DCMAKE_INSTALL_PREFIX=/usr, then `cpack` in the build folder,
# as the release workflow does.
# The library dependencies are found by dpkg-shlibdeps; the Arch package is in packaging/arch.
set(CPACK_PACKAGE_NAME "emulationstation-re")
set(CPACK_PACKAGE_VERSION "${ES_VERSION_RESOLVED}")
set(CPACK_PACKAGE_VENDOR "EmulationStation-RE")
set(CPACK_PACKAGE_CONTACT "EmulationStation-RE <https://github.com/JyuHo/emulationstation-re>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Graphical front-end for emulators with controller navigation")
set(CPACK_PACKAGE_DESCRIPTION "EmulationStation-RE is a Linux build of Batocera's EmulationStation, a graphical front-end for emulators designed for controller navigation.")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_SOURCE_DIR}/LICENSE.md")
set(CPACK_STRIP_FILES ON)

set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
# 1.2.0-beta1 becomes 1.2.0~beta1: for Debian, "-" is after 1.2.0 and "~" before it
string(REGEX REPLACE "^([0-9.]+)-([A-Za-z])" "\\1~\\2" CPACK_DEBIAN_PACKAGE_VERSION "${ES_VERSION_RESOLVED}")
set(CPACK_DEBIAN_PACKAGE_SECTION "games")
set(CPACK_DEBIAN_PACKAGE_PRIORITY "optional")
set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://github.com/JyuHo/emulationstation-re")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
# libvlc5 brings no plugin: vlc-plugin-base holds the MP4 demuxer and the H.264 decoder of the
# video previews. shlibdeps appends the libraries ES links to.
set(CPACK_DEBIAN_PACKAGE_DEPENDS "vlc-plugin-base")
# SDL loads the graphics library when ES starts, so shlibdeps does not see it
if(GLES3)
    string(APPEND CPACK_DEBIAN_PACKAGE_DEPENDS ", libegl1, libgles2")
else()
    string(APPEND CPACK_DEBIAN_PACKAGE_DEPENDS ", libegl1, libgl1, libopengl0")
endif()
# The same for RPM Fusion: vlc-plugin-ffmpeg holds the decoder and pulls the base plugins.
set(CPACK_RPM_PACKAGE_REQUIRES "vlc-plugin-ffmpeg")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS_PRIVATE_DIRS "${CMAKE_BINARY_DIR}/es-launcher") # libes-launcher.so ships in the package
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "fonts-droid-fallback, curl, pkexec, 7zip") # curl and pkexec: updates from the menu. 7zip: games in .7z archives
set(CPACK_DEBIAN_PACKAGE_CONFLICTS "emulationstation")

set(CPACK_GENERATOR "DEB")

include(CPack)
