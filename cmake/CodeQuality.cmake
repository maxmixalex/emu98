# Native code quality: same compile database as the configured build.
find_program(EMU98_CLANG_FORMAT NAMES clang-format-18 clang-format)
find_program(EMU98_CLANG_TIDY NAMES clang-tidy-18 clang-tidy)
file(GLOB_RECURSE EMU98_FORMAT_SOURCES CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/core/*.cpp" "${PROJECT_SOURCE_DIR}/core/*.hpp"
    "${PROJECT_SOURCE_DIR}/include/*.hpp"
    "${PROJECT_SOURCE_DIR}/frontend/*.cpp" "${PROJECT_SOURCE_DIR}/frontend/*.hpp"
    "${PROJECT_SOURCE_DIR}/tests/*.cpp" "${PROJECT_SOURCE_DIR}/tests/*.hpp")

# Only analyze translation units belonging to actual configured targets.
get_property(EMU98_TARGETS DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
set(EMU98_TIDY_SOURCES)
foreach(target IN LISTS EMU98_TARGETS)
    get_target_property(target_type "${target}" TYPE)
    if(target_type MATCHES "^(EXECUTABLE|STATIC_LIBRARY|SHARED_LIBRARY|OBJECT_LIBRARY)$")
        get_target_property(sources "${target}" SOURCES)
        foreach(source IN LISTS sources)
            if(source MATCHES "\\.cpp$")
                get_filename_component(source_path "${source}" ABSOLUTE
                    BASE_DIR "${PROJECT_SOURCE_DIR}")
                list(APPEND EMU98_TIDY_SOURCES "${source_path}")
            endif()
        endforeach()
    endif()
endforeach()
list(REMOVE_DUPLICATES EMU98_TIDY_SOURCES)

if(EMU98_CLANG_FORMAT)
    add_custom_target(format
        COMMAND "${EMU98_CLANG_FORMAT}" -i ${EMU98_FORMAT_SOURCES}
        COMMENT "Formatting Emu98 native sources" VERBATIM)
    add_custom_target(format-check
        COMMAND "${EMU98_CLANG_FORMAT}" --dry-run --Werror ${EMU98_FORMAT_SOURCES}
        COMMENT "Checking Emu98 native source formatting" VERBATIM)
else()
    message(STATUS "clang-format not found; format targets unavailable")
endif()
if(EMU98_CLANG_TIDY AND CMAKE_EXPORT_COMPILE_COMMANDS)
    add_custom_target(tidy
        COMMAND "${EMU98_CLANG_TIDY}" -p "${CMAKE_BINARY_DIR}" ${EMU98_TIDY_SOURCES}
        COMMENT "Analyzing Emu98 native code" VERBATIM)
else()
    message(STATUS "clang-tidy or compile database unavailable; tidy target unavailable")
endif()
