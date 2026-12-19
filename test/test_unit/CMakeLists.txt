cmake_minimum_required(VERSION 3.25)
project(Notepad3UnitTests LANGUAGES C CXX RC)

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
        "$<$<COMPILE_LANGUAGE:CXX>:${exceptions};/utf-8;/Zc:__cplusplus;/Gy;/W4;/WX;${arg_FORCED_INCLUDE}>")
    target_compile_definitions(${target} PRIVATE D_NP3_WIN10_DARK_MODE UNICODE _UNICODE MUI_BASE_LNG_EN_US
        $<$<CONFIG:Debug>:DEBUG> ${arg_DEFINES})
    target_include_directories(${target} PRIVATE ${arg_INCLUDES}
        ${root}/src ${root}/scintilla/include ${root}/lexilla ${root}/lexilla/include)
endfunction()

# Links what the suites need; src\DarkMode\DarkMode.h asks for import stubs only the product solution builds.
function(np3_test_executable target)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "LIBRARIES")
    target_sources(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/NoErrorDialogs.cpp)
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
add_library(np3_inifile OBJECT ${root}/src/Config/IniFile.cpp)
np3_options(np3_inifile /EHa FORCED_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/inifile/IniFileFaults.h)
add_library(np3_uchardet_adapter OBJECT ${root}/src/uchardet/UchardetAdapter.cpp)
np3_options(np3_uchardet_adapter /EHa FORCED_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/uchardet/UchardetFaults.h)
# Vendored: uchardet's sources as the product project lists them, every file of the two folders.
file(GLOB uchardet_sources CONFIGURE_DEPENDS
    ${root}/src/uchardet/uchardet/src/*.cpp ${root}/src/uchardet/uchardet/src/LangModels/*.cpp)
add_library(uchardet OBJECT ${uchardet_sources})
np3_options(uchardet /EHa)
add_library(np3_edit OBJECT ${root}/src/Edit.cpp)
np3_options(np3_edit /EHa FORCED_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/edit/EditFaults.h)
add_library(np3_findreplace OBJECT ${root}/src/FindReplace.cpp)
np3_options(np3_findreplace /EHa FORCED_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/findreplace/FindReplaceFaults.h)
add_library(np3_dialogs OBJECT ${root}/src/Dialogs.cpp)
np3_options(np3_dialogs /EHa FORCED_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/dialogs/DialogsFaults.h DEFINES STRICT_TYPED_ITEMIDS)
add_library(np3_dlapi OBJECT ${root}/src/Dlapi.cpp)
np3_options(np3_dlapi /EHa FORCED_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/dlapi/DlapiFaults.h DEFINES STRICT_TYPED_ITEMIDS)
add_library(np3_styles OBJECT ${root}/src/Styles.cpp)
np3_options(np3_styles /EHa FORCED_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/styles/StylesFaults.h)
file(GLOB lexer_sources CONFIGURE_DEPENDS ${root}/src/StyleLexers/styleLex*.cpp)
add_library(np3_lexers OBJECT ${lexer_sources})
np3_options(np3_lexers /EHa)
# Linked by notepad3_tests and encoding_detection_tests.
add_library(np3_shared OBJECT ${root}/src/PathLib.cpp ${root}/src/Encoding.cpp)
np3_options(np3_shared /EHa)
add_library(np3_product OBJECT ${root}/src/Resample.cpp ${root}/src/StyleLexers/EditLexer.cpp
    ${root}/src/tinyexprcpp/np3tinyexpr.cpp ${root}/src/tinyexprcpp/tinyexpr.cpp)
np3_options(np3_product /EHa)
# As in the product project.
set_source_files_properties(${root}/src/tinyexprcpp/tinyexpr.cpp PROPERTIES COMPILE_OPTIONS /wd4702)

file(GLOB notepad3_sources CONFIGURE_DEPENDS
    fakes/*.cpp helpers/*.cpp dialogs/*.cpp dialogs/*.rc dlapi/*.cpp
    encoding/*.cpp editlexer/*.cpp inifile/*.cpp muilanguage/*.cpp muilanguage/*.rc
    edit/*.cpp findreplace/*.cpp resample/*.cpp simpleini/*.cpp styles/*.cpp styles/StylesStrings.rc tinyexpr/*.cpp uchardet/*.cpp)
# The product's dialog templates, which the dialog tests open hidden.
add_executable(notepad3_tests ${notepad3_sources} ${root}/language/np3_en_us/dialogs_en_us.rc)
np3_options(notepad3_tests /EHsc INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/fakes)
# As Dlapi.cpp and Dialogs.cpp are built: their item ID list types are distinct.
file(GLOB dlapi_sources CONFIGURE_DEPENDS dlapi/*.cpp dialogs/DialogsFakes.cpp)
set_source_files_properties(${dlapi_sources} PROPERTIES COMPILE_DEFINITIONS STRICT_TYPED_ITEMIDS)
target_link_libraries(notepad3_tests PRIVATE
    np3_helpers np3_dialogs np3_dlapi np3_muilanguage np3_inifile np3_edit np3_findreplace np3_styles np3_lexers np3_uchardet_adapter uchardet np3_shared np3_product)
# A resource-only language DLL for the styles suite, beside the executable.
add_library(styles_long_filter MODULE styles/LongFilter.rc)
set_target_properties(styles_long_filter PROPERTIES LINKER_LANGUAGE CXX)
target_link_options(styles_long_filter PRIVATE /NOENTRY)
add_dependencies(notepad3_tests styles_long_filter)
# As the product: buttons take image lists only from Common Controls 6.
target_link_options(notepad3_tests PRIVATE "/MANIFESTDEPENDENCY:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'")
np3_test_executable(notepad3_tests LIBRARIES
    shell32 shlwapi ole32 uuid user32 advapi32 gdi32 comctl32 comdlg32 pathcch)

# encoding_detection_tests: EncodingDetection.cpp defines the real encoding table, which the encoding suite fakes.
add_library(np3_detection OBJECT ${root}/src/uchardet/EncodingDetection.cpp)
np3_options(np3_detection /EHa)
# Helpers.cpp parses the file variables; it brings its fakes.
file(GLOB detection_sources CONFIGURE_DEPENDS fakes/Fakes.cpp encodingdetection/*.cpp helpers/HelpersFakes.cpp)
add_executable(encoding_detection_tests ${detection_sources})
np3_options(encoding_detection_tests /EHsc INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/fakes
    DEFINES "NP3_TEST_FILES=\"${root}/test/test_files\"")
target_link_libraries(encoding_detection_tests PRIVATE np3_detection np3_helpers np3_shared)
np3_test_executable(encoding_detection_tests LIBRARIES shell32 shlwapi ole32 uuid user32 advapi32 gdi32 comctl32)

# pathlib_tests: PathLib.cpp with its Win32 and shell calls faked; its caches and fake modes stay out of the other suites.
# Config.cpp's path settings and INI lookup run on it.
add_library(np3_pathlib OBJECT ${root}/src/PathLib.cpp)
np3_options(np3_pathlib /EHa FORCED_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/pathlib/PathLibFaults.h)
add_library(np3_config OBJECT ${root}/src/Config/Config.cpp)
np3_options(np3_config /EHa FORCED_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/config/ConfigFaults.h)
file(GLOB pathlib_sources CONFIGURE_DEPENDS fakes/Fakes.cpp pathlib/*.cpp config/*.cpp)
add_executable(pathlib_tests ${pathlib_sources})
np3_options(pathlib_tests /EHsc INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/fakes DEFINES NOMINMAX)
target_link_libraries(pathlib_tests PRIVATE np3_pathlib np3_config)
np3_test_executable(pathlib_tests LIBRARIES shell32 shlwapi ole32 uuid user32 advapi32 pathcch)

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

# notepad3_app_tests: Notepad3.cpp with the product sources it calls, all real; it defines the product globals.
file(GLOB app_product_sources CONFIGURE_DEPENDS ${root}/src/crypto/crypto.cpp ${root}/src/crypto/rijndael-alg-fst.c
    ${root}/src/crypto/rijndael-api-fst.c ${root}/src/crypto/sha-256.c ${root}/src/Config/*.cpp
    ${root}/src/Dialogs.cpp ${root}/src/Dlapi.cpp ${root}/src/Edit.cpp ${root}/src/EditRTF.cpp ${root}/src/FindReplace.cpp
    ${root}/src/Encoding.cpp ${root}/src/uchardet/UchardetAdapter.cpp ${root}/src/uchardet/EncodingDetection.cpp
    ${root}/src/Helpers.cpp ${root}/src/MuiLanguage.cpp ${root}/src/PathLib.cpp ${root}/src/Print.cpp ${root}/src/Styles.cpp)
add_library(app_product OBJECT ${app_product_sources})
np3_options(app_product /EHa DEFINES STRICT_TYPED_ITEMIDS)
add_library(app_notepad3 OBJECT ${root}/src/Notepad3.cpp)
np3_options(app_notepad3 /EHa FORCED_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/notepad3/AppFaults.h DEFINES STRICT_TYPED_ITEMIDS)
file(GLOB app_sources CONFIGURE_DEPENDS notepad3/*.cpp notepad3/*.rc)
add_executable(notepad3_app_tests ${app_sources} ${root}/language/np3_en_us/menu_en_us.rc)
np3_options(notepad3_app_tests /EHsc INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/fakes DEFINES STRICT_TYPED_ITEMIDS)
target_link_libraries(notepad3_app_tests PRIVATE app_notepad3 app_product np3_lexers np3_product uchardet)
target_link_options(notepad3_app_tests PRIVATE "/MANIFESTDEPENDENCY:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'")
np3_test_executable(notepad3_app_tests LIBRARIES
    shell32 shlwapi ole32 uuid user32 advapi32 gdi32 comctl32 comdlg32 pathcch uxtheme psapi msimg32 version)
