# set up the external libraries that aren't popular enough to be found on most 
# package managers are included with the project (in the 'external' folder)

add_subdirectory("nanosvg")
if (NOT USE_SYSTEM_PUGIXML)
  add_subdirectory("pugixml" EXCLUDE_FROM_ALL)
endif()

add_subdirectory("id3v2lib" EXCLUDE_FROM_ALL)
add_subdirectory("libcheevos")
add_subdirectory("audio_decoders")

# Vendored code: its warnings are not ours to fix
target_compile_options(id3v2lib PRIVATE -w)
target_compile_options(libcheevos PRIVATE -w)
if(WIN32)
    target_compile_definitions(libcheevos PRIVATE HAVE_FSEEKO)   # else its libFLAC hides the one of MinGW
endif()
