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
# Only Makefile and Ninja generators emit the compilation database used here.
# Visual Studio may have clang-tidy installed but runs moc as a PRE_BUILD step.
if(EMU98_CLANG_TIDY AND CMAKE_EXPORT_COMPILE_COMMANDS AND CMAKE_GENERATOR MATCHES "Ninja|Makefiles")
    # Spread expensive Qt files over independent jobs. Bound peak memory
    # even with Ninja's default parallelism and keep the complete source list.
    add_custom_target(tidy)
    set(batch 0)
    foreach(source IN LISTS EMU98_TIDY_SOURCES)
        list(APPEND tidy_sources_${batch} "${source}")
        math(EXPR batch "(${batch} + 1) % 3")
    endforeach()
    foreach(batch RANGE 0 2)
        if(tidy_sources_${batch})
            add_custom_target(tidy-${batch}
                COMMAND "${EMU98_CLANG_TIDY}" -p "${CMAKE_BINARY_DIR}" ${tidy_sources_${batch}}
                COMMENT "Analyzing Emu98 native code (batch ${batch})" VERBATIM)
            # Qt's generated manual.moc must exist even if tidy is the first build.
            if(DEFINED EMU98_UI AND TARGET "${EMU98_UI}")
                add_dependencies(tidy-${batch} ${EMU98_UI}_autogen)
            endif()
            add_dependencies(tidy tidy-${batch})
        endif()
    endforeach()
else()
    message(STATUS "clang-tidy or compile database unavailable; tidy target unavailable")
endif()
