# Mirrors the output copy of the project templates: files no longer in SRC are deleted from DST.
# (copy_directory_if_different only copies; otherwise a deleted template file would be carried into every new project.)
# Usage: cmake -DSRC=<source folder> -DDST=<output folder> -P PruneStale.cmake
if(NOT SRC OR NOT DST OR NOT IS_DIRECTORY "${DST}")
    return()
endif()
# Folders too (so that a moved / deleted folder does not stay empty and get copied into every new
# project)
file(GLOB_RECURSE stale RELATIVE "${DST}" LIST_DIRECTORIES true "${DST}/*")
foreach(f IN LISTS stale)
    if(NOT EXISTS "${SRC}/${f}" AND EXISTS "${DST}/${f}")
        if(IS_DIRECTORY "${DST}/${f}")
            file(REMOVE_RECURSE "${DST}/${f}")
        else()
            file(REMOVE "${DST}/${f}")
        endif()
        message(STATUS "Removed stale template file: ${f}")
    endif()
endforeach()
