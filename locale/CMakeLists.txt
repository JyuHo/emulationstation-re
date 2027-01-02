# Translations.
#  - "all" compiles each lang/<lang>/LC_MESSAGES/emulationstation2.po into the build tree
#    (<build>/locale/<lang>/LC_MESSAGES/emulationstation2.mo), next to the executable.
#  - "i18n-update" (run by hand) regenerates the .pot from the sources and merges it into the .po files.

set(ES_LOCALE_SRC ${CMAKE_SOURCE_DIR}/locale)
set(ES_POT ${ES_LOCALE_SRC}/emulationstation2.pot)
file(GLOB ES_PO_DIRS LIST_DIRECTORIES true ${ES_LOCALE_SRC}/lang/*)

set(ES_MO_FILES)
foreach(ES_PO_DIR ${ES_PO_DIRS})
	get_filename_component(ES_LANG ${ES_PO_DIR} NAME)
	set(ES_PO ${ES_PO_DIR}/LC_MESSAGES/emulationstation2.po)
	set(ES_MO ${CMAKE_BINARY_DIR}/locale/${ES_LANG}/LC_MESSAGES/emulationstation2.mo)

	# the options of features/es_features.cfg go into the same catalog
	set(ES_PO_FILES ${ES_PO})
	if(EXISTS ${ES_LOCALE_SRC}/features/${ES_LANG}.po)
		list(APPEND ES_PO_FILES ${ES_LOCALE_SRC}/features/${ES_LANG}.po)
	endif()

	add_custom_command(OUTPUT ${ES_MO}
		COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/locale/${ES_LANG}/LC_MESSAGES
		COMMAND ${MSGFMT_EXECUTABLE} -o ${ES_MO} ${ES_PO_FILES}
		DEPENDS ${ES_PO_FILES}
		VERBATIM)

	list(APPEND ES_MO_FILES ${ES_MO})
	install(FILES ${ES_MO} DESTINATION ${CMAKE_INSTALL_LOCALEDIR}/${ES_LANG}/LC_MESSAGES)
endforeach()

add_custom_target(i18n ALL DEPENDS ${ES_MO_FILES} COMMENT "Compiling translations")

if(XGETTEXT_EXECUTABLE AND MSGMERGE_EXECUTABLE)
	file(GLOB_RECURSE ES_I18N_SOURCES
		${CMAKE_SOURCE_DIR}/es-app/src/*.cpp ${CMAKE_SOURCE_DIR}/es-app/src/*.h
		${CMAKE_SOURCE_DIR}/es-core/src/*.cpp ${CMAKE_SOURCE_DIR}/es-core/src/*.h
		${CMAKE_SOURCE_DIR}/rust/es-utils/src/settings_page/*.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/option_menus/*.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/catalog_installer/*.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/scraper.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/scraper_list.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/scraper_search_run.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/scraper_sites/*.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/side_panel_state.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/collections_page.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/filter_menu.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/netplay_lobby.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/network_pages.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/installer_rows.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/romm_game_files.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/romm_library.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/romm_library_medias.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/romm_medias.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/romm_save_files.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/romm_save_sync.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/romm_page.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/theme_page.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/bezel_project.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/ui_finish.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/challenge_page.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/online_versus.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/inputs.rs ${CMAKE_SOURCE_DIR}/rust/es-utils/src/system_navigation.rs)   # Rust needs gettext 0.24

	set(ES_MERGE_COMMANDS)
	foreach(ES_PO_DIR ${ES_PO_DIRS})
		list(APPEND ES_MERGE_COMMANDS COMMAND ${MSGMERGE_EXECUTABLE} -q -U --no-fuzzy-matching ${ES_PO_DIR}/LC_MESSAGES/emulationstation2.po ${ES_POT})
	endforeach()

	add_custom_target(i18n-update
		COMMAND ${XGETTEXT_EXECUTABLE} --add-comments=TRANSLATION --no-location --keyword=_ --keyword=tr -o ${ES_POT} ${ES_I18N_SOURCES}
		COMMAND sed -i "/^\"POT-Creation-Date:/d" ${ES_POT}
		${ES_MERGE_COMMANDS}
		WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
		COMMENT "Updating emulationstation2.pot and the .po files"
		VERBATIM)
endif()
