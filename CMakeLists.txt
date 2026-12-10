cmake_minimum_required(VERSION 3.15)
project(LensText VERSION 1.2.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

option(LENSTEXT_WITH_TESSERACT "Build the Tesseract OCR backend instead of the stub" OFF)
option(LENSTEXT_BUILD_TESTS "Build tests and example host" ON)
option(LENSTEXT_BUILD_TOOLS "Build lenstext-cli and lenstext-bench" ON)
option(LENSTEXT_STATIC_CRT "Use static MSVC runtime (/MT) on Windows" ON)

if(MSVC AND LENSTEXT_STATIC_CRT)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set(LENSTEXT_CORE_SOURCES
    src/lenstext.c
    src/preprocess.c
    src/json_writer.c
    src/utf8.c
)

if(LENSTEXT_WITH_TESSERACT)
    # Discovery order:
    #   1. CMake config packages (TesseractConfig.cmake /
    #      LeptonicaConfig.cmake) — the route vcpkg installs use.
    #      Upstream evidence (microsoft/vcpkg ports + upstream templates):
    #      the tesseract port config-fixups the config generated from
    #      cmake/templates/TesseractConfig.cmake.in into
    #      share/tesseract/, and that config defines the imported target
    #      Tesseract::libtesseract plus Tesseract_INCLUDE_DIRS /
    #      Tesseract_LIBRARIES and itself find_dependency()s Leptonica.
    #      The leptonica port (1.87.0) likewise config-fixups
    #      LeptonicaConfig.cmake into share/leptonica/; it defines the
    #      imported target `leptonica` (no namespace) plus
    #      Leptonica_INCLUDE_DIRS / Leptonica_LIBRARIES.
    #   2. Manual find_path/find_library under the hint prefixes,
    #      including a glob for the versioned library filenames vcpkg
    #      produces on Windows (tesseract55.lib, leptonica-1.87.0.lib),
    #      which the plain NAMES search can never match.
    #   3. pkg-config (the Linux distribution route).
    # Explicit -DTESSERACT_LIBRARY / -DLEPTONICA_LIBRARY /
    # -DTESSERACT_INCLUDE_DIR values always win and skip the searches
    # for the piece they set.
    # Every hint prefix is normalized with file(TO_CMAKE_PATH) before
    # it is used anywhere. Environment-derived values on Windows carry
    # raw backslashes (CI run #14: the runner's VCPKG_ROOT points at
    # the Visual Studio-bundled vcpkg, "C:\Program Files\..."), and a
    # backslash path inside find_package(PATHS ...) is re-parsed as a
    # string by the vcpkg toolchain's find_package wrapper, which
    # rejects it with "Invalid character escape '\P'". Forward slashes
    # work in every CMake path context on every platform.
    set(_lt_prefixes "")
    if(DEFINED TESSERACT_ROOT)
        file(TO_CMAKE_PATH "${TESSERACT_ROOT}" _lt_norm)
        list(APPEND _lt_prefixes "${_lt_norm}")
    endif()
    if(DEFINED ENV{VCPKG_ROOT} AND DEFINED VCPKG_TARGET_TRIPLET)
        file(TO_CMAKE_PATH "$ENV{VCPKG_ROOT}" _lt_norm)
        list(APPEND _lt_prefixes
            "${_lt_norm}/installed/${VCPKG_TARGET_TRIPLET}")
    endif()
    if(DEFINED VCPKG_INSTALLED_DIR AND DEFINED VCPKG_TARGET_TRIPLET)
        file(TO_CMAKE_PATH "${VCPKG_INSTALLED_DIR}" _lt_norm)
        list(APPEND _lt_prefixes
            "${_lt_norm}/${VCPKG_TARGET_TRIPLET}")
    endif()
    # Explicit -D path values get the same treatment: they are only
    # ever consumed as paths below, where the CMake form is valid.
    foreach(_lt_var IN ITEMS TESSERACT_ROOT TESSERACT_INCLUDE_DIR
            TESSERACT_LIBRARY LEPTONICA_LIBRARY)
        if(DEFINED ${_lt_var})
            if(${_lt_var})
                file(TO_CMAKE_PATH "${${_lt_var}}" _lt_norm)
                set(${_lt_var} "${_lt_norm}")
            endif()
        endif()
    endforeach()
    if(_lt_prefixes)
        list(REMOVE_DUPLICATES _lt_prefixes)
        # Make the hint prefixes visible to nested find_dependency()
        # calls too: TesseractConfig.cmake itself does
        # find_dependency(Leptonica), which only searches
        # CMAKE_PREFIX_PATH (the vcpkg toolchain sets that up on its
        # own; a bare -DTESSERACT_ROOT=... does not).
        list(APPEND CMAKE_PREFIX_PATH ${_lt_prefixes})
    endif()
    # Search prefixes for the manual glob fallback: the hint prefixes
    # plus CMAKE_PREFIX_PATH, all normalized the same way (glob
    # patterns interpret backslashes as escapes too).
    set(_lt_glob_prefixes ${_lt_prefixes})
    foreach(_lt_entry IN LISTS CMAKE_PREFIX_PATH)
        file(TO_CMAKE_PATH "${_lt_entry}" _lt_norm)
        list(APPEND _lt_glob_prefixes "${_lt_norm}")
    endforeach()
    if(_lt_glob_prefixes)
        list(REMOVE_DUPLICATES _lt_glob_prefixes)
    endif()

    set(LENSTEXT_ENGINE_LIBS "")
    set(LENSTEXT_ENGINE_INCLUDE_DIRS "")

    # --- 1. CMake config packages -------------------------------------
    if(NOT TESSERACT_LIBRARY)
        find_package(Tesseract QUIET CONFIG PATHS ${_lt_prefixes})
    endif()
    if(TARGET Tesseract::libtesseract)
        list(APPEND LENSTEXT_ENGINE_LIBS Tesseract::libtesseract)
        set(_lt_tess_resolved TRUE)
        if(Tesseract_INCLUDE_DIRS)
            list(APPEND LENSTEXT_ENGINE_INCLUDE_DIRS
                ${Tesseract_INCLUDE_DIRS})
        endif()
        message(STATUS "LensText: Tesseract found via CMake config "
            "package (target Tesseract::libtesseract)")
    elseif(Tesseract_FOUND AND Tesseract_LIBRARIES)
        list(APPEND LENSTEXT_ENGINE_LIBS ${Tesseract_LIBRARIES})
        set(_lt_tess_resolved TRUE)
        if(Tesseract_INCLUDE_DIRS)
            list(APPEND LENSTEXT_ENGINE_INCLUDE_DIRS
                ${Tesseract_INCLUDE_DIRS})
        endif()
        if(Tesseract_LIBRARY_DIRS)
            link_directories(${Tesseract_LIBRARY_DIRS})
        endif()
        message(STATUS "LensText: Tesseract found via CMake config "
            "package (Tesseract_LIBRARIES=${Tesseract_LIBRARIES})")
    endif()
    if(NOT LEPTONICA_LIBRARY AND NOT TARGET leptonica
            AND NOT Leptonica_FOUND)
        # Guarded: TesseractConfig.cmake already runs
        # find_dependency(Leptonica), and LeptonicaConfig.cmake is not
        # safe to include twice (it re-creates its imported target).
        find_package(Leptonica QUIET CONFIG PATHS ${_lt_prefixes})
    endif()
    if(TARGET leptonica)
        list(APPEND LENSTEXT_ENGINE_LIBS leptonica)
        set(_lt_lept_resolved TRUE)
        if(Leptonica_INCLUDE_DIRS)
            list(APPEND LENSTEXT_ENGINE_INCLUDE_DIRS
                ${Leptonica_INCLUDE_DIRS})
        endif()
        message(STATUS "LensText: Leptonica found via CMake config "
            "package (target leptonica)")
    elseif(Leptonica_FOUND AND Leptonica_LIBRARIES)
        # Leptonica_LIBRARIES is the imported target name in upstream's
        # config; when that target exists it was handled just above, so
        # reaching here means plain library names/paths.
        if(NOT TARGET leptonica)
            list(APPEND LENSTEXT_ENGINE_LIBS ${Leptonica_LIBRARIES})
            set(_lt_lept_resolved TRUE)
            if(Leptonica_INCLUDE_DIRS)
                list(APPEND LENSTEXT_ENGINE_INCLUDE_DIRS
                    ${Leptonica_INCLUDE_DIRS})
            endif()
            message(STATUS "LensText: Leptonica found via CMake config "
                "package (Leptonica_LIBRARIES=${Leptonica_LIBRARIES})")
        endif()
    endif()

    # --- 2. Manual search (+ versioned-filename glob) -----------------
    if(NOT TESSERACT_INCLUDE_DIR)
        find_path(TESSERACT_INCLUDE_DIR tesseract/capi.h
            HINTS ${_lt_prefixes})
    endif()
    if(TESSERACT_INCLUDE_DIR)
        list(APPEND LENSTEXT_ENGINE_INCLUDE_DIRS
            ${TESSERACT_INCLUDE_DIR})
    endif()
    if(NOT _lt_tess_resolved AND NOT TESSERACT_LIBRARY)
        find_library(TESSERACT_LIBRARY
            NAMES tesseract libtesseract HINTS ${_lt_prefixes})
        if(NOT TESSERACT_LIBRARY)
            foreach(_lt_prefix IN LISTS _lt_glob_prefixes)
                file(GLOB _lt_candidates
                    "${_lt_prefix}/lib/tesseract*.lib"
                    "${_lt_prefix}/lib/tesseract*.a"
                    "${_lt_prefix}/lib/libtesseract*.so"
                    "${_lt_prefix}/lib/libtesseract*.a"
                    "${_lt_prefix}/lib/libtesseract*.dylib")
                if(_lt_candidates)
                    list(SORT _lt_candidates)
                    list(GET _lt_candidates 0 TESSERACT_LIBRARY)
                    break()
                endif()
            endforeach()
        endif()
        if(TESSERACT_LIBRARY)
            set(_lt_tess_resolved TRUE)
            list(APPEND LENSTEXT_ENGINE_LIBS ${TESSERACT_LIBRARY})
            message(STATUS "LensText: Tesseract found via manual "
                "search (${TESSERACT_LIBRARY})")
        endif()
    elseif(TESSERACT_LIBRARY)
        set(_lt_tess_resolved TRUE)
        list(APPEND LENSTEXT_ENGINE_LIBS ${TESSERACT_LIBRARY})
    endif()
    if(NOT _lt_lept_resolved AND NOT LEPTONICA_LIBRARY)
        find_library(LEPTONICA_LIBRARY
            NAMES lept leptonica HINTS ${_lt_prefixes})
        if(NOT LEPTONICA_LIBRARY)
            foreach(_lt_prefix IN LISTS _lt_glob_prefixes)
                file(GLOB _lt_candidates
                    "${_lt_prefix}/lib/leptonica*.lib"
                    "${_lt_prefix}/lib/leptonica*.a"
                    "${_lt_prefix}/lib/liblept*.so"
                    "${_lt_prefix}/lib/liblept*.a"
                    "${_lt_prefix}/lib/liblept*.dylib"
                    "${_lt_prefix}/lib/libleptonica*.so"
                    "${_lt_prefix}/lib/libleptonica*.a"
                    "${_lt_prefix}/lib/libleptonica*.dylib")
                if(_lt_candidates)
                    list(SORT _lt_candidates)
                    list(GET _lt_candidates 0 LEPTONICA_LIBRARY)
                    break()
                endif()
            endforeach()
        endif()
        if(LEPTONICA_LIBRARY)
            set(_lt_lept_resolved TRUE)
            list(APPEND LENSTEXT_ENGINE_LIBS ${LEPTONICA_LIBRARY})
            message(STATUS "LensText: Leptonica found via manual "
                "search (${LEPTONICA_LIBRARY})")
        endif()
    elseif(LEPTONICA_LIBRARY)
        set(_lt_lept_resolved TRUE)
        list(APPEND LENSTEXT_ENGINE_LIBS ${LEPTONICA_LIBRARY})
    endif()

    # --- 3. pkg-config fallback (unchanged Linux route) ---------------
    if(NOT _lt_tess_resolved OR NOT _lt_lept_resolved
            OR NOT LENSTEXT_ENGINE_INCLUDE_DIRS)
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND)
            pkg_check_modules(TESSERACT_PC QUIET tesseract)
            pkg_check_modules(LEPTONICA_PC QUIET lept)
            if(TESSERACT_PC_FOUND AND NOT _lt_tess_resolved)
                set(_lt_tess_resolved TRUE)
                list(APPEND LENSTEXT_ENGINE_LIBS
                    ${TESSERACT_PC_LIBRARIES})
                list(APPEND LENSTEXT_ENGINE_INCLUDE_DIRS
                    ${TESSERACT_PC_INCLUDE_DIRS})
            endif()
            if(LEPTONICA_PC_FOUND AND NOT _lt_lept_resolved)
                set(_lt_lept_resolved TRUE)
                list(APPEND LENSTEXT_ENGINE_LIBS
                    ${LEPTONICA_PC_LIBRARIES})
                list(APPEND LENSTEXT_ENGINE_INCLUDE_DIRS
                    ${LEPTONICA_PC_INCLUDE_DIRS})
            endif()
        endif()
    endif()

    if(LENSTEXT_ENGINE_INCLUDE_DIRS)
        list(REMOVE_DUPLICATES LENSTEXT_ENGINE_INCLUDE_DIRS)
    endif()
    # Headers may come from the imported targets alone; an explicit
    # include dir is only required on the manual/pkg-config routes,
    # which set one above whenever they resolve a library.
    if(NOT _lt_tess_resolved OR NOT _lt_lept_resolved)
        message(FATAL_ERROR
            "LENSTEXT_WITH_TESSERACT=ON but Tesseract/Leptonica were not found.\n"
            "Searched: CMake config packages (TesseractConfig.cmake / "
            "LeptonicaConfig.cmake), manual library search under "
            "'${_lt_prefixes}' (including versioned names such as "
            "tesseract55.lib / leptonica-1.87.0.lib), and pkg-config.\n"
            "Install them one of these ways (see docs/BUILDING.md):\n"
            "  Linux:  sudo apt install libtesseract-dev libleptonica-dev\n"
            "  Windows: vcpkg install tesseract:x64-windows, then pass "
            "-DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake\n"
            "  Manual: -DTESSERACT_INCLUDE_DIR=... -DTESSERACT_LIBRARY=... "
            "-DLEPTONICA_LIBRARY=... (or -DTESSERACT_ROOT=<prefix>)")
    endif()
    set(LENSTEXT_ENGINE_SOURCES src/engine_tesseract.c)
    set(LENSTEXT_ENGINE_DEFS LENSTEXT_ENGINE_TESSERACT)
else()
    set(LENSTEXT_ENGINE_SOURCES src/engine_stub.c)
    set(LENSTEXT_ENGINE_DEFS "")
    set(LENSTEXT_ENGINE_LIBS "")
endif()

add_library(lenstext SHARED ${LENSTEXT_CORE_SOURCES} ${LENSTEXT_ENGINE_SOURCES})
target_include_directories(lenstext PUBLIC include PRIVATE src)
target_compile_definitions(lenstext PRIVATE LENSTEXT_BUILD ${LENSTEXT_ENGINE_DEFS})
target_link_libraries(lenstext PRIVATE ${LENSTEXT_ENGINE_LIBS})
set_target_properties(lenstext PROPERTIES
    OUTPUT_NAME lenstext
    VERSION ${PROJECT_VERSION}
    SOVERSION 1)
if(NOT MSVC)
    target_compile_options(lenstext PRIVATE -fvisibility=hidden)
endif()
if(LENSTEXT_ENGINE_INCLUDE_DIRS)
    target_include_directories(lenstext PRIVATE ${LENSTEXT_ENGINE_INCLUDE_DIRS})
endif()

add_library(lenstext_static STATIC ${LENSTEXT_CORE_SOURCES} ${LENSTEXT_ENGINE_SOURCES})
target_include_directories(lenstext_static PUBLIC include PRIVATE src)
target_compile_definitions(lenstext_static PUBLIC LENSTEXT_STATIC PRIVATE ${LENSTEXT_ENGINE_DEFS})
target_link_libraries(lenstext_static PUBLIC ${LENSTEXT_ENGINE_LIBS})
if(NOT MSVC)
    target_compile_options(lenstext_static PRIVATE -fvisibility=hidden)
endif()
if(LENSTEXT_ENGINE_INCLUDE_DIRS)
    target_include_directories(lenstext_static PRIVATE ${LENSTEXT_ENGINE_INCLUDE_DIRS})
endif()

if(LENSTEXT_BUILD_TESTS)
    enable_testing()

    add_executable(host_stub tests/host_stub.c)
    target_include_directories(host_stub PRIVATE include)
    if(NOT WIN32)
        target_link_libraries(host_stub PRIVATE dl)
    endif()
    add_test(NAME host_stub
        COMMAND host_stub $<TARGET_FILE:lenstext>)

    add_executable(test_unit tests/test_unit.c)
    target_include_directories(test_unit PRIVATE include src)
    target_link_libraries(test_unit PRIVATE lenstext_static)
    add_test(NAME unit COMMAND test_unit)

    add_executable(test_fixtures tests/test_fixtures.c)
    target_include_directories(test_fixtures PRIVATE include src tests)
    target_link_libraries(test_fixtures PRIVATE lenstext_static)
    add_test(NAME fixtures COMMAND test_fixtures)

    # CLI loader/printer tests; only meaningful when the tools build.
    if(LENSTEXT_BUILD_TOOLS)
        add_executable(test_cli tests/test_cli.c)
        target_include_directories(test_cli PRIVATE include)
        target_link_libraries(test_cli PRIVATE lenstext_static)
        add_test(NAME cli COMMAND test_cli)
    endif()

    add_executable(fuzz_test tests/fuzz_test.c)
    target_include_directories(fuzz_test PRIVATE include)
    target_link_libraries(fuzz_test PRIVATE lenstext_static)
    # Fuzz iterations scale by backend: the stub keeps the full
    # 20000, the Tesseract backend gets 400 full OCR calls on noise
    # images (20000 held the Windows Tesseract CI Test step for tens
    # of minutes). The timeout is a backstop: a stuck fuzz run fails
    # the test instead of holding the whole job.
    if(LENSTEXT_WITH_TESSERACT)
        add_test(NAME fuzz COMMAND fuzz_test 400)
    else()
        add_test(NAME fuzz COMMAND fuzz_test)
    endif()
    set_tests_properties(fuzz PROPERTIES TIMEOUT 300)

    # Packaged-build proof: loads the shared library at run time and
    # must read known fixture text. CI runs it against the unpacked
    # release bundle (see release.yml); it has no skip path.
    add_executable(test_packaged tests/test_packaged.c
        integration/lenstext_loader.c)
    target_include_directories(test_packaged PRIVATE include integration tests)
    if(WIN32)
        target_link_libraries(test_packaged PRIVATE psapi)
    else()
        target_link_libraries(test_packaged PRIVATE dl)
    endif()

    add_executable(example_snipit_hook
        integration/example_snipit_hook.c integration/lenstext_loader.c)
    target_include_directories(example_snipit_hook PRIVATE include integration)
    if(NOT WIN32)
        target_link_libraries(example_snipit_hook PRIVATE dl)
    endif()
endif()

if(LENSTEXT_BUILD_TOOLS)
    add_executable(lenstext-cli tools/lenstext-cli.c)
    target_include_directories(lenstext-cli PRIVATE include)
    target_link_libraries(lenstext-cli PRIVATE lenstext_static)

    add_executable(lenstext-bench tools/lenstext-bench.c)
    target_include_directories(lenstext-bench PRIVATE include)
    target_link_libraries(lenstext-bench PRIVATE lenstext_static)
endif()
