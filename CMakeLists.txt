cmake_minimum_required(VERSION 3.25)
# The mod's version: here only (src/version.h and the DLL's version resource are made from it; the updater compares
# it with the releases on GitHub, tag v<version>).
project(Sacred2A11y VERSION 0.2.1 LANGUAGES CXX RC)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "Sacred 2 Remaster is a 64-bit process: build for x64.")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# The dynamic CRT, like the game and rmlui.dll: strings returned by rmlui.dll are freed by this DLL.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
string(REPLACE "/Ob1" "/Ob2" CMAKE_CXX_FLAGS_RELWITHDEBINFO "${CMAKE_CXX_FLAGS_RELWITHDEBINFO}")
string(REPLACE "/INCREMENTAL" "/INCREMENTAL:NO /OPT:REF /OPT:ICF" CMAKE_SHARED_LINKER_FLAGS_RELWITHDEBINFO "${CMAKE_SHARED_LINKER_FLAGS_RELWITHDEBINFO}")

find_package(miniz CONFIG REQUIRED)
find_path(DETOURS_INCLUDE_DIRS "detours/detours.h" REQUIRED)
find_library(DETOURS_LIBRARY detours PATHS "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/lib" NO_DEFAULT_PATH REQUIRED)

# Import library for the game's own rmlui.dll (RmlUi 6.1-dev), made from its export list (third_party/rmlui.def).
set(RMLUI_IMPLIB "${CMAKE_CURRENT_BINARY_DIR}/rmlui.lib")
add_custom_command(OUTPUT "${RMLUI_IMPLIB}"
  COMMAND lib /nologo /machine:x64 "/def:${CMAKE_CURRENT_SOURCE_DIR}/third_party/rmlui.def" "/out:${RMLUI_IMPLIB}"
  DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/rmlui.def")
add_custom_target(rmlui_implib DEPENDS "${RMLUI_IMPLIB}")

file(GLOB_RECURSE S2A11Y_SOURCES CONFIGURE_DEPENDS src/*.cpp)
file(GLOB S2A11Y_CATALOGS CONFIGURE_DEPENDS lang/*.po)
set(S2A11Y_LANG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/lang")
set(S2A11Y_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src")
set(S2A11Y_GENERATED "${CMAKE_CURRENT_BINARY_DIR}/generated")
configure_file(src/version.h.in "${S2A11Y_GENERATED}/version.h" @ONLY)
configure_file(src/version.rc.in "${S2A11Y_GENERATED}/version.rc" @ONLY)
# The resource script takes the catalogs and the manifest in: built anew when one of them changes.
set_source_files_properties("${S2A11Y_GENERATED}/version.rc" PROPERTIES OBJECT_DEPENDS "${S2A11Y_CATALOGS};${S2A11Y_SRC_DIR}/updater.manifest")
add_library(dinput8 SHARED ${S2A11Y_SOURCES} src/exports.def "${S2A11Y_GENERATED}/version.rc")
add_dependencies(dinput8 rmlui_implib)
target_include_directories(dinput8 PRIVATE src "${S2A11Y_GENERATED}" third_party/RmlUi/Include third_party/nvda/x64 ${DETOURS_INCLUDE_DIRS})
target_link_libraries(dinput8 PRIVATE ${DETOURS_LIBRARY} miniz::miniz "${RMLUI_IMPLIB}" ole32 oleaut32 user32 xaudio2 dbghelp winhttp bcrypt)
target_compile_definitions(dinput8 PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS UNICODE _UNICODE)
target_compile_options(dinput8 PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus /EHsc /MP /wd4100)
set_target_properties(dinput8 PROPERTIES OUTPUT_NAME "dinput8")

set(S2A11Y_GAME_DIR "" CACHE PATH "Sacred 2 Remaster folder to deploy into after building")
if(S2A11Y_GAME_DIR)
  add_custom_command(TARGET dinput8 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:dinput8> "${S2A11Y_GAME_DIR}/dinput8.dll"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_PDB_FILE:dinput8> "${S2A11Y_GAME_DIR}/dinput8.pdb"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/third_party/nvda/x64/nvdaControllerClient.dll" "${S2A11Y_GAME_DIR}/nvdaControllerClient.dll"
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different "${CMAKE_CURRENT_SOURCE_DIR}/Sounds" "${S2A11Y_GAME_DIR}/Sacred2A11y/Sounds")
endif()
