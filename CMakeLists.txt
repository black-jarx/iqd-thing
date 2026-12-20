cmake_minimum_required(VERSION 3.21)

project(iqd_currency_distributor
    VERSION 1.0.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Prefer an already-installed Slint C++ SDK (e.g., via CMAKE_PREFIX_PATH).
# Otherwise, download and build Slint 1.x via FetchContent (requires Rust).
find_package(Slint 1.10 QUIET)
if (NOT Slint_FOUND)
    message(STATUS "Slint C++ SDK not found locally. Fetching Slint release/1 via FetchContent...")
    include(FetchContent)
    FetchContent_Declare(
        Slint
        GIT_REPOSITORY https://github.com/slint-ui/slint.git
        GIT_TAG release/1
        SOURCE_SUBDIR api/cpp
    )
    FetchContent_MakeAvailable(Slint)
endif()

add_executable(iqd_currency_distributor
    src/main.cpp
    src/distributor.cpp
)

target_include_directories(iqd_currency_distributor PRIVATE src)

target_link_libraries(iqd_currency_distributor PRIVATE Slint::Slint)

slint_target_sources(iqd_currency_distributor ui/appwindow.slint)

if (MSVC)
    # /utf-8 ensures Arabic string literals compile properly on Windows.
    # Suppress noisy warnings emitted inside Slint's generated C++ headers/source.
    target_compile_options(iqd_currency_distributor PRIVATE
        /utf-8
        /W3
        /wd4244
        /wd4267
        /wd4458
    )
    # Build as a native Windows GUI app (no background console window) while keeping standard main()
    set_target_properties(iqd_currency_distributor PROPERTIES WIN32_EXECUTABLE TRUE)
    target_link_options(iqd_currency_distributor PRIVATE "/ENTRY:mainCRTStartup")
else()
    target_compile_options(iqd_currency_distributor PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Copy Slint runtime DLLs next to the executable on Windows
if (WIN32)
    add_custom_command(TARGET iqd_currency_distributor POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_RUNTIME_DLLS:iqd_currency_distributor>
            $<TARGET_FILE_DIR:iqd_currency_distributor>
        COMMAND_EXPAND_LISTS
    )
endif()

install(TARGETS iqd_currency_distributor RUNTIME DESTINATION .)
