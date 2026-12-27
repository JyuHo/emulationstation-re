project("core")

set(CORE_HEADERS	
	${CMAKE_CURRENT_SOURCE_DIR}/src/AsyncHandle.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/AudioManager.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/audio/AudioMixer.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/audio/AudioDecoder.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/FavoriteMusicManager.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/BindingManager.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/CECInput.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/GuiComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/HelpStyle.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/HttpReq.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/ImageIO.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/InputConfig.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/InputManager.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/SdlAxis.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/GunManager.h	
	${CMAKE_CURRENT_SOURCE_DIR}/src/Log.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/MameNames.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/gettext.h # batocera
	${CMAKE_CURRENT_SOURCE_DIR}/src/LocaleES.h # batocera
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SystemConf.h # batocera	
	${CMAKE_CURRENT_SOURCE_DIR}/src/PostedFunctions.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/PowerSaver.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/Settings.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/Sound.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/Splash.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThemeData.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThemeDataElements.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThemeElement.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThemeException.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThemeFileCache.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThemeVariables.h	
	${CMAKE_CURRENT_SOURCE_DIR}/src/VolumeControl.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/VolumeControlPulse.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/Window.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/MultiStateInput.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/TextToSpeech.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/Paths.h

	# Animations
	${CMAKE_CURRENT_SOURCE_DIR}/src/animations/Animation.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/animations/AnimationController.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/animations/LambdaAnimation.h

	# Playlists
	${CMAKE_CURRENT_SOURCE_DIR}/src/playlists/AnimatedGifPlaylist.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/playlists/M3uPlaylist.h

	# Theme animations
	${CMAKE_CURRENT_SOURCE_DIR}/src/anim/ThemeAnimation.h	
	${CMAKE_CURRENT_SOURCE_DIR}/src/anim/ThemeStoryboard.h	
	${CMAKE_CURRENT_SOURCE_DIR}/src/anim/StoryboardAnimator.h
	
	# GuiComponents
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/AnimatedImageComponent.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/AsyncNotificationComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/BatteryIndicatorComponent.h	
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/BatteryIconComponent.h	
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/BatteryTextComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/NetworkIconComponent.h	
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/PostProcessShaderComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/StackPanelComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/BusyComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ButtonComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ClockComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ControllerActivityComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/IExternalActivity.h	
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ComponentGrid.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ComponentList.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ComponentListRenderHelpers.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/DateTimeComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/DateTimeEditComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/HelpComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/GridTileComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/IList.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/IListNavigation.inl
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/IListRender.inl
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ImageComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ImageGridComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ImageGridSort.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ImageGridComponentCore.inl
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ImageGridComponentLayout.inl
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ImageGridComponentGroups.inl
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ImageGridGroupTemplate.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ImageGridComponentTiles.inl
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ImageGridComponentInput.inl
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ImageGridComponentView.inl
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/MenuComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/QrCodeComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/NinePatchComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/OptionListComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/OptionListComponent.inl
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ScrollableContainer.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/SliderComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/RatingComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/RectangleComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/SwitchComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/TextComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/TextEditComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/VideoComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/VideoVlcComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/VolumeInfoComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/MultiLineMenuEntry.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ScrollbarComponent.h	
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ComponentTab.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/WebImageComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/TextListComponent.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/TextListComponentConstructor.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/TextListComponentRender.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/TextListComponentInput.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/TextListComponentItems.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/TextListComponentRange.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/TextListComponentCursor.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/TextListComponentTheme.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/TextListComponentMouse.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/TextListComponentVisibility.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/TextListComponentSetters.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/CarouselComponent.h

	# Guis
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiDetectDevice.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiInputConfig.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMsgBox.h
        ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiInfoPopup.h # batocera
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiTextEditPopup.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiTextEditPopupKeyboard.h # batocera

	# Math
	${CMAKE_CURRENT_SOURCE_DIR}/src/math/Misc.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/math/Transform4x4f.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/math/Vector2f.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/math/Vector2i.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/math/Vector3f.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/math/Vector4f.h

	# Renderers
	${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/Renderer.h

	# Resources
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/Font.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/ResourceManager.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/TextureResource.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/TextureData.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/TextureDataManager.h

	# Utils
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/FileSystemUtil.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/FileSystemCache.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/FileSystemCache.inl
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/StringUtil.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/StringListLock.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/TextTyping.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/TimeUtil.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/ThreadPool.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/Platform.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/PlatformGameEnd.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/PlatformGameStop.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/PlatformProcessTree.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/zip_file.hpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/XmlFile.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/ZipFile.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/md5.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/Sha256.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/MathExpr.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/Delegate.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/Randomizer.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/VectorEx.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/HtmlColor.h
	${CMAKE_SOURCE_DIR}/external/stb/stb_image.h
	${CMAKE_SOURCE_DIR}/external/stb/stb_image_resize2.h
	${CMAKE_SOURCE_DIR}/external/qrcodegen/qrcodegen.hpp

	# Watchers
	${CMAKE_CURRENT_SOURCE_DIR}/src/watchers/WatchersManager.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/watchers/BatteryLevelWatcher.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/watchers/NetworkStateWatcher.h
)

set(CORE_SOURCES	
	${CMAKE_CURRENT_SOURCE_DIR}/src/AudioManager.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/AudioManagerLibrary.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/AudioManagerPlayback.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/AudioManagerTags.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/audio/AudioMixer.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/audio/AudioDecoder.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/FavoriteMusicManager.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/BindingManager.cpp	
	${CMAKE_CURRENT_SOURCE_DIR}/src/BindingManagerComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/BindingManagerExpression.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/CECInput.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/GuiComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/GuiComponentClip.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/GuiComponentMouse.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/GuiComponentAnimation.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/GuiComponentChildren.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/GuiComponentLayout.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/GuiComponentStoryboard.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/GuiComponentTheme.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/GuiComponentHelp.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/GuiComponentProperties.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/HelpStyle.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/HttpReq.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/HttpReqPerform.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/HttpReqUtils.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/HttpReqDecode.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ImageIO.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ImageIOStb.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ImageIOSize.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/InputConfig.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/InputManager.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/InputManagerDevices.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/InputManagerInit.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/InputManagerConfig.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/InputManagerConfigLoad.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/InputManagerEvents.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/InputManagerInternal.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/InputManagerPlayers.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/InputManagerPlayersMapping.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/InputManagerPlayersMisc.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/GunManager.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/GunManagerInput.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/GunManagerUdev.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/Log.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/MameNames.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/MameNamesDevices.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/MameNamesLifecycle.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/LocaleES.cpp # batocera	
	${CMAKE_CURRENT_SOURCE_DIR}/src/PowerSaver.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/Scripting.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/Settings.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SettingsDefaults.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/Sound.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/Splash.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SplashBindings.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SplashProgress.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/SplashRender.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThemeData.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThemeDataLoad.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThemeDataThemeSet.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThemeDataClone.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThemeDataMenu.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThemeDataMenuLoad.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThemeDataSubset.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThemeDataParse.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThemeDataParseSubset.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThemeDataParseView.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThemeDataParseFilter.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThemeDataParseCustom.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThemeDataElement.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThemeDataParseElement.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThemeDataView.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThemeDataElementMap.inc
	${CMAKE_CURRENT_SOURCE_DIR}/src/ThemeVariables.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/VolumeControl.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/VolumeControlPulse.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/Window.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/WindowInit.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/WindowUpdate.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/WindowInput.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/WindowShortcuts.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/WindowNotifications.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/WindowRender.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/WindowSplash.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/WindowRenderSinden.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/WindowHelp.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/WindowScreensaver.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/WindowThread.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/PostedFunctions.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/WindowTheme.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/WindowMouse.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/WindowStorage.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/MultiStateInput.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/TextToSpeech.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/Paths.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/PathsConfig.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/PathsLookup.cpp

	# Animations
	${CMAKE_CURRENT_SOURCE_DIR}/src/animations/AnimationController.cpp	
	
	# Theme animations
	${CMAKE_CURRENT_SOURCE_DIR}/src/anim/ThemeStoryboard.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/anim/ThemeStoryboardParser.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/anim/ThemeStoryboardClone.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/anim/ThemeStoryboardAnimation.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/anim/ThemeStoryboardValues.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/anim/ThemeStoryboardText.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/anim/ThemeStoryboardAttributes.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/anim/ThemeStoryboardSound.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/anim/ThemeStoryboardRepeat.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/anim/StoryboardAnimator.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/anim/StoryboardPending.cpp
	
	# Playlists
	${CMAKE_CURRENT_SOURCE_DIR}/src/playlists/AnimatedGifPlaylist.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/playlists/M3uPlaylist.cpp

	# GuiComponents
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/AnimatedImageComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/AsyncNotificationComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/BatteryIndicatorComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ImageGridGroupTemplate.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/BatteryIconComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/BatteryTextComponent.cpp		
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/NetworkIconComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/PostProcessShaderComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/StackPanelComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/BusyComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ButtonComponent.cpp	
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ClockComponent.cpp	
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ControllerActivityComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ControllerActivityComponentRender.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ControllerActivityComponentTheme.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/IExternalActivity.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ComponentGrid.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ComponentGridLayout.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ComponentGridNavigation.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ComponentList.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ComponentListFocus.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/ComponentListInput.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/ComponentListMouse.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/ComponentListMouseMove.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/ComponentListHitTest.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/ComponentListLayout.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/ComponentListRender.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/ComponentListRowBackground.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/ComponentListSeparators.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/ComponentListSelection.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/DateTimeComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/DateTimeEditComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/DateTimeEditComponentInput.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/HelpComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/GridTileComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/GridTileResize.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/GridTileRender.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/GridTileCreate.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/GridTileTheme.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/GridTileThemeItem.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/GridTileThemeMedia.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/GridTileThemeText.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/GridTileState.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/GridTileStoryboard.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/GridTileSelect.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ImageComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ImageComponentLayout.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ImageComponentLoad.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ImageComponentLoadImage.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ImageComponentPlaylist.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ImageComponentProperties.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ImageComponentRender.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ImageComponentResize.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ImageComponentVertices.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ImageComponentTheme.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/MenuComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/MenuComponentRows.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/MenuComponentTitle.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/MenuComponentLayout.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/MenuComponentButtons.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/QrCodeComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/NinePatchComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/NinePatchComponentGeometry.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/NinePatchComponentRender.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ScrollableContainer.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/SliderComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/SliderComponentInput.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/SliderComponentRender.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/RatingComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/RectangleComponent.cpp		
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/SwitchComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/TextComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/TextComponentCache.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/TextComponentProperties.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/TextComponentRender.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/TextComponentScroll.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/TextComponentSetters.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/TextComponentTheme.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/TextComponentUpdate.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/TextEditComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/TextEditComponentInput.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/TextEditComponentRender.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/VideoComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/VideoComponentPlayback.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/VideoComponentRender.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/VideoComponentTheme.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/VideoVlcComponent.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/VideoVlcSizing.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/VideoVlcVertex.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/VideoVlcRender.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/VideoVlcInit.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/VideoVlcLoop.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/VideoVlcPlayback.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/VideoVlcStop.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/VideoVlcTheme.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/VideoVlcState.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/VideoVlcProperties.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/VideoVlcPropertySet.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components/VideoVlcControls.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/VolumeInfoComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ScrollbarComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/MultiLineMenuEntry.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ComponentTab.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ComponentTabLayout.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/ComponentTabRender.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/WebImageComponent.cpp	
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/CarouselComponent.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/CarouselInput.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/CarouselCursor.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/CarouselUpdate.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/CarouselRender.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/CarouselLogos.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/components/CarouselTheme.cpp

	# Guis
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiDetectDevice.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiInputConfig.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiInputConfigButtons.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiInputConfigList.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiMsgBox.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiInfoPopup.cpp # batocera
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiTextEditPopup.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiTextEditPopupKeyboard.cpp # batocera
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiTextEditPopupKeyboardButtons.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiTextEditPopupKeyboardFinish.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiTextEditPopupKeyboardInput.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiTextEditPopupKeyboardKey.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiTextEditPopupKeyboardLayout.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiTextEditPopupKeyboardLayouts.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiTextEditPopupKeyboardSetup.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/GuiTextEditPopupKeyboardState.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/KeyboardLayoutFr.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/KeyboardLayoutKr.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guis/KeyboardLayoutUs.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SystemConf.cpp # batocera

	# Math
	${CMAKE_CURRENT_SOURCE_DIR}/src/math/Misc.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/math/Transform4x4f.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/math/Vector2f.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/math/Vector2i.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/math/Vector3f.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/math/Vector4f.cpp

	# Renderer
	${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/Renderer.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/RendererClip.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/RendererScreen.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/RendererWindow.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/Shader.cpp	
	${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/ShaderInternal.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/ShaderProgram.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/ShaderCompiler.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/ShaderReflection.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/ShaderSetters.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/ShaderCustomUniforms.cpp

	# Resources
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/Font.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/FontBidi.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/FontFaces.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/FontGlyph.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/FontInternal.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/FontMetrics.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/FontRender.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/FontShapedCache.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/FontShaping.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/FontTextCache.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/FontTextCacheSimple.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/FontTexture.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/FontTheme.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/ResourceManager.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/TextureResource.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/TextureResourceCache.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/TextureData.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/TextureDataSize.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/TextureDataImage.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/TextureDataLoad.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/TextureDataVideo.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/TextureDataManager.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/resources/TextureLoader.cpp

	# Utils
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/FileSystemUtil.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/FileSystemArchive.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/FileSystemDelete.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/FileSystemCache.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/FileSystemDirectory.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/FileSystemFileIO.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/FileSystemFormat.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/FileSystemHash.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/FileSystemPath.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/FileSystemRelative.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/FileSystemReplace.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/FileSystemStat.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/StringUtil.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/StringUtilBasics.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/StringUtilCompare.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/StringUtilExtract.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/StringUtilFormat.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/StringUtilHtml.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/StringUtilKorean.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/StringUtilKoreanData.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/StringUtilKoreanData.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/StringUtilKoreanInput.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/StringUtilMisc.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/StringUtilNumbers.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/StringUtilFloats.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/StringUtilUnicode.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/StringUtilCursor.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/StringUtilUnicodeTables.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/TextTyping.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/StringUtilInternal.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/StringListLock.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/TimeUtil.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/TimeUtilDateTime.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/ThreadPool.cpp	
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/Platform.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/PlatformCommands.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/PlatformGameEnd.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/PlatformGameStop.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/PlatformProcess.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/PlatformProcessTree.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/MathExpr.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/MathExprEvaluate.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/MathExprExtract.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/MathExprInternal.h
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/MathExprMethods.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/MathExprMethods.inc
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/MathExprParse.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/MathExprRPN.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/ZipFile.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/md5.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/md5_transform.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/Sha256.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/Randomizer.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/utils/HtmlColor.cpp
	${CMAKE_SOURCE_DIR}/external/qrcodegen/qrcodegen.cpp

	# Watchers
	${CMAKE_CURRENT_SOURCE_DIR}/src/watchers/WatchersManager.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/watchers/BatteryLevelWatcher.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/watchers/NetworkStateWatcher.cpp
)

LIST(APPEND CORE_HEADERS ${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/Renderer_GL3.h)
LIST(APPEND CORE_HEADERS ${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/RendererInternal.h)
LIST(APPEND CORE_HEADERS ${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/RendererGL3Internal.h)
LIST(APPEND CORE_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/Renderer_GL3.cpp)
LIST(APPEND CORE_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/RendererGL3Shared.cpp)
LIST(APPEND CORE_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/RendererGL3Textures.cpp)
LIST(APPEND CORE_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/RendererGL3Batch.cpp)
LIST(APPEND CORE_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/RendererGL3Draw.cpp)
LIST(APPEND CORE_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/RendererGL3State.cpp)
LIST(APPEND CORE_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/RendererGL3ShaderCache.cpp)
LIST(APPEND CORE_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/RendererGL3DefaultShaders.cpp)
LIST(APPEND CORE_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/RendererGL3PostProcess.cpp)
LIST(APPEND CORE_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/renderers/RendererGL3Stats.cpp)


include_directories(${COMMON_INCLUDE_DIRS})
add_library(es-core STATIC ${CORE_SOURCES} ${CORE_HEADERS})
# es-launcher: EvdevLayout, to read Batocera's es_input_batocera.cfg
target_link_libraries(es-core ${COMMON_LIBRARIES} es-launcher)
if(ES_PCH)
    target_precompile_headers(es-core PRIVATE ${ES_PRECOMPILED_HEADERS})
endif()
