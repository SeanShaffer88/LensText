cmake_minimum_required(VERSION 3.15)
project(LensText VERSION 1.0.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

option(LENSTEXT_WITH_TESSERACT "Build the Tesseract OCR backend instead of the stub" OFF)
option(LENSTEXT_BUILD_TESTS "Build tests and example host" ON)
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
    find_path(TESSERACT_INCLUDE_DIR tesseract/capi.h)
    find_library(TESSERACT_LIBRARY NAMES tesseract libtesseract)
    find_library(LEPTONICA_LIBRARY NAMES lept leptonica)
    if(NOT TESSERACT_INCLUDE_DIR OR NOT TESSERACT_LIBRARY OR NOT LEPTONICA_LIBRARY)
        message(FATAL_ERROR
            "LENSTEXT_WITH_TESSERACT=ON requires tesseract/capi.h, libtesseract and leptonica. "
            "Set TESSERACT_INCLUDE_DIR, TESSERACT_LIBRARY, LEPTONICA_LIBRARY.")
    endif()
    set(LENSTEXT_ENGINE_SOURCES src/engine_tesseract.c)
    set(LENSTEXT_ENGINE_DEFS LENSTEXT_ENGINE_TESSERACT)
    set(LENSTEXT_ENGINE_LIBS ${TESSERACT_LIBRARY} ${LEPTONICA_LIBRARY})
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
if(TESSERACT_INCLUDE_DIR)
    target_include_directories(lenstext PRIVATE ${TESSERACT_INCLUDE_DIR})
endif()

add_library(lenstext_static STATIC ${LENSTEXT_CORE_SOURCES} ${LENSTEXT_ENGINE_SOURCES})
target_include_directories(lenstext_static PUBLIC include PRIVATE src)
target_compile_definitions(lenstext_static PRIVATE ${LENSTEXT_ENGINE_DEFS})
target_link_libraries(lenstext_static PUBLIC ${LENSTEXT_ENGINE_LIBS})
if(NOT MSVC)
    target_compile_options(lenstext_static PRIVATE -fvisibility=hidden)
endif()
if(TESSERACT_INCLUDE_DIR)
    target_include_directories(lenstext_static PRIVATE ${TESSERACT_INCLUDE_DIR})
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

    add_executable(fuzz_test tests/fuzz_test.c)
    target_include_directories(fuzz_test PRIVATE include)
    target_link_libraries(fuzz_test PRIVATE lenstext_static)
    add_test(NAME fuzz COMMAND fuzz_test)

    add_executable(example_snipit_hook
        integration/example_snipit_hook.c integration/lenstext_loader.c)
    target_include_directories(example_snipit_hook PRIVATE include integration)
    if(NOT WIN32)
        target_link_libraries(example_snipit_hook PRIVATE dl)
    endif()
endif()
