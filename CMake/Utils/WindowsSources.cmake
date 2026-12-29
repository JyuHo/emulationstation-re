# A file that only works on Linux has its Windows version at the same place in src/windows:
# src/Paths.cpp -> src/windows/Paths.cpp. On Windows, this puts the second one in the list instead.
# The other arguments are files (from src) with nothing on Windows: they leave the list.
function(es_windows_sources LIST_NAME)
    if(NOT WIN32)
        return()
    endif()

    set(ES_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/src)
    set(ES_RESULT)
    foreach(ES_FILE ${${LIST_NAME}})
        cmake_path(ABSOLUTE_PATH ES_FILE BASE_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} NORMALIZE)
        cmake_path(RELATIVE_PATH ES_FILE BASE_DIRECTORY ${ES_ROOT} OUTPUT_VARIABLE ES_NAME)
        if(ES_NAME IN_LIST ARGN)
            continue()
        endif()
        if(EXISTS ${ES_ROOT}/windows/${ES_NAME})
            set(ES_FILE ${ES_ROOT}/windows/${ES_NAME})
        endif()
        list(APPEND ES_RESULT ${ES_FILE})
    endforeach()
    set(${LIST_NAME} ${ES_RESULT} PARENT_SCOPE)
endfunction()
