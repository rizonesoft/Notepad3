cmake_minimum_required(VERSION 3.25)
project(Notepad3UnitTests LANGUAGES CXX RC)

cmake_path(SET root NORMALIZE "${CMAKE_CURRENT_SOURCE_DIR}/../..")
set(catch2 ${root}/test/external/catch2)
list(APPEND CMAKE_MODULE_PATH ${catch2})

option(NP3_SANITIZE "Build with AddressSanitizer" OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
# Each target chooses its exception model: the product sources /EHa, like the product build.
string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
if(NP3_SANITIZE)
    string(REPLACE "/RTC1" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
    set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT Embedded)
    add_compile_options(/fsanitize=address)
    add_link_options(/DEBUG /INCREMENTAL:NO)
endif()

add_library(catch2 STATIC ${catch2}/catch_amalgamated.cpp)
target_include_directories(catch2 SYSTEM PUBLIC ${catch2})
target_compile_options(catch2 PRIVATE /EHsc /W0 /utf-8)

# Compiler settings of every test and product source; `includes` come before src.
function(np3_options target exceptions)
    cmake_parse_arguments(PARSE_ARGV 2 arg "" "" "INCLUDES;FORCED_INCLUDE;DEFINES")
    list(TRANSFORM arg_FORCED_INCLUDE PREPEND /FI)
    target_compile_options(${target} PRIVATE
        "$<$<COMPILE_LANGUAGE:CXX>:${exceptions};/utf-8;/Gy;/W4;/WX;${arg_FORCED_INCLUDE}>")
    target_compile_definitions(${target} PRIVATE D_NP3_WIN10_DARK_MODE UNICODE _UNICODE MUI_BASE_LNG_EN_US
        $<$<CONFIG:Debug>:DEBUG> ${arg_DEFINES})
    target_include_directories(${target} PRIVATE ${arg_INCLUDES}
        ${root}/src ${root}/scintilla/include ${root}/lexilla ${root}/lexilla/include)
endfunction()

# Links what the suites need; src\DarkMode\DarkMode.h asks for import stubs only the product solution builds.
function(np3_test_executable target)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "LIBRARIES")
    target_link_libraries(${target} PRIVATE catch2 ${arg_LIBRARIES})
    target_link_options(${target} PRIVATE /NODEFAULTLIB:user32-stub.lib /NODEFAULTLIB:uxtheme-stub.lib)
    catch_discover_tests(${target} ADD_TAGS_AS_LABELS DISCOVERY_MODE PRE_TEST
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
endfunction()

include(Catch)
enable_testing()

# notepad3_tests: every Notepad3 suite. A product source with a forced include has a library of its own.
add_library(np3_helpers OBJECT ${root}/src/Helpers.cpp)
np3_options(np3_helpers /EHa FORCED_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/helpers/HelpersFaults.h)
add_library(np3_muilanguage OBJECT ${root}/src/MuiLanguage.cpp)
np3_options(np3_muilanguage /EHa FORCED_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/muilanguage/MuiLanguageFaults.h)
add_library(np3_product OBJECT
    ${root}/src/PathLib.cpp
    ${root}/src/Encoding.cpp
    ${root}/src/Resample.cpp
    ${root}/src/StyleLexers/EditLexer.cpp)
np3_options(np3_product /EHa)

file(GLOB notepad3_sources CONFIGURE_DEPENDS
    fakes/*.cpp helpers/*.cpp encoding/*.cpp editlexer/*.cpp muilanguage/*.cpp muilanguage/*.rc
    resample/*.cpp simpleini/*.cpp)
add_executable(notepad3_tests ${notepad3_sources})
np3_options(notepad3_tests /EHsc INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/fakes)
target_link_libraries(notepad3_tests PRIVATE np3_helpers np3_muilanguage np3_product)
np3_test_executable(notepad3_tests LIBRARIES
    shell32 shlwapi ole32 uuid user32 advapi32 gdi32 comctl32)

# minipath_tests: MiniPath is a program of its own with functions of the same names as Notepad3's.
# PathLib.cpp and IniFile.cpp define NOMINMAX without a value, MiniPath's sources as 1.
set(minipath_options
    INCLUDES ${root}/minipath/src
    FORCED_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/minipath/MiniPathFaults.h
    DEFINES _WINDOWS STRICT_TYPED_ITEMIDS)
add_library(mp_program OBJECT ${root}/minipath/src/Helpers.cpp ${root}/minipath/src/Config.cpp)
np3_options(mp_program /EHsc ${minipath_options})
add_library(mp_shared OBJECT ${root}/src/PathLib.cpp ${root}/src/Config/IniFile.cpp)
np3_options(mp_shared /EHsc ${minipath_options})
target_compile_definitions(mp_shared PRIVATE NOMINMAX=)

file(GLOB minipath_sources CONFIGURE_DEPENDS minipath/*.cpp)
add_executable(minipath_tests ${minipath_sources})
np3_options(minipath_tests /EHsc INCLUDES ${root}/minipath/src DEFINES _WINDOWS STRICT_TYPED_ITEMIDS)
target_link_libraries(minipath_tests PRIVATE mp_program mp_shared)
np3_test_executable(minipath_tests LIBRARIES
    shell32 shlwapi ole32 uuid user32 advapi32 gdi32 comctl32 uxtheme psapi pathcch)
