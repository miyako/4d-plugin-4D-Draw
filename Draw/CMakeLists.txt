cmake_minimum_required(VERSION 3.24)
if(WIN32 OR CMAKE_HOST_WIN32)
  set(CMAKE_GENERATOR_TOOLSET "ClangCL" CACHE STRING "Must match the Skia archives" FORCE)
endif()
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/../VERSION" DRAW_VERSION LIMIT_COUNT 1)
project(Draw VERSION ${DRAW_VERSION} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_C_VISIBILITY_PRESET hidden)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
set(BUILD_SHARED_LIBS OFF)
if(WIN32)
  set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)          # static CRT, every configuration
  add_compile_options(/utf-8 /EHsc /permissive- /W4)
  add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
else()
  add_compile_options(-Wall -Wextra)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  option(DRAW_BUILD_PLUGIN "Build the 4D plugin" OFF)
  add_compile_definitions(_GLIBCXX_USE_CXX11_ABI=0)      # the Linux archive uses the old ABI
else()
  option(DRAW_BUILD_PLUGIN "Build the 4D plugin" ON)
endif()
option(DRAW_BUILD_UI "Build the editor (also used by drawctl)" ${DRAW_BUILD_PLUGIN})
option(DRAW_BUILD_CLI "Build drawctl" ON)
option(DRAW_BUILD_TESTS "Build native tests" ON)
include(cmake/Skia.cmake)                                # defines draw_skia, pinned by SHA-256
include(cmake/Pdfium.cmake)                              # defines draw_pdfium, pinned by SHA-256

set(GENERATED "${CMAKE_BINARY_DIR}/generated")
configure_file(cmake/Version.h.in "${GENERATED}/Version.h" @ONLY)
# Interface texts: one raw string literal per 8 KiB (MSVC limits their length).
set(STRINGS_INC "")
foreach(language en ja fr de es)
  set(file "${CMAKE_CURRENT_SOURCE_DIR}/resources/strings/${language}.json")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${file}")
  file(READ "${file}" hex HEX)
  string(REGEX REPLACE "(................................................................)" "\\1\n" hex "${hex}")
  string(REGEX REPLACE "([0-9a-f][0-9a-f])" "\\\\x\\1" hex "${hex}")
  string(REGEX REPLACE "([^\n]+)" "\"\\1\"" hex "${hex}")
  string(APPEND STRINGS_INC "${hex},\n")
endforeach()
file(CONFIGURE OUTPUT "${GENERATED}/StringsData.inc" CONTENT "@STRINGS_INC@" @ONLY)

file(GLOB CORE CONFIGURE_DEPENDS src/core/*.cpp)
add_library(draw_core STATIC ${CORE})
target_include_directories(draw_core PUBLIC src "${GENERATED}")   # no third-party include path here

file(GLOB RENDER CONFIGURE_DEPENDS src/render/*.cpp)
add_library(draw_render STATIC ${RENDER})
target_link_libraries(draw_render PUBLIC draw_core PRIVATE draw_skia draw_pdfium)

if(DRAW_BUILD_CLI)
  file(GLOB CLI CONFIGURE_DEPENDS src/cli/*.cpp)
  add_executable(drawctl ${CLI})
  target_link_libraries(drawctl PRIVATE draw_render)
  draw_copy_pdfium(drawctl "$<TARGET_FILE_DIR:drawctl>")
endif()

if(DRAW_BUILD_TESTS)
  enable_testing()
  file(GLOB TESTS CONFIGURE_DEPENDS tests/*.cpp)
  add_executable(draw_tests ${TESTS})
  target_link_libraries(draw_tests PRIVATE draw_render)
  draw_copy_pdfium(draw_tests "$<TARGET_FILE_DIR:draw_tests>")
  add_test(NAME draw_tests COMMAND draw_tests)
  add_test(NAME conformance_core COMMAND drawctl exec --check
           --input "${CMAKE_CURRENT_SOURCE_DIR}/tests/conformance/conformance-core.jsonl")
  find_package(Python3 COMPONENTS Interpreter)
  if(Python3_Interpreter_FOUND)
    add_test(NAME sources COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/check_sources.py")
    add_test(NAME dialogs COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/build_dialogs.py" --check)
    add_test(NAME test_methods COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/gen_test_methods.py" --check)
    add_test(NAME cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/cli.py" "$<TARGET_FILE:drawctl>")
  endif()
  add_test(NAME contract COMMAND drawctl contract check --root "${CMAKE_CURRENT_SOURCE_DIR}/..")
endif()

if(DRAW_BUILD_UI OR DRAW_BUILD_PLUGIN)
  set(IMGUI "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/imgui")
  file(GLOB UI CONFIGURE_DEPENDS src/ui/*.cpp)
  add_library(draw_ui STATIC ${UI} "${IMGUI}/imgui.cpp" "${IMGUI}/imgui_draw.cpp"
              "${IMGUI}/imgui_tables.cpp" "${IMGUI}/imgui_widgets.cpp")
  target_include_directories(draw_ui PRIVATE "${IMGUI}")
  target_compile_definitions(draw_ui PRIVATE IMGUI_DISABLE_OBSOLETE_FUNCTIONS
    IMGUI_DISABLE_WIN32_DEFAULT_IME_FUNCTIONS IMGUI_DISABLE_WIN32_DEFAULT_CLIPBOARD_FUNCTIONS
    IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS)
  target_link_libraries(draw_ui PUBLIC draw_render PRIVATE draw_skia)
  if(DRAW_BUILD_CLI)                                     # exec operations input and snapshot
    target_link_libraries(drawctl PRIVATE draw_ui)
    target_compile_definitions(drawctl PRIVATE DRAW_HAS_UI=1)
  endif()
endif()

if(WIN32)                                                 # Skia's Unicode data, embedded in each program
  file(TO_CMAKE_PATH "${DRAW_ICU_DATA}" DRAW_ICU_DATA)
  configure_file(cmake/icu.rc.in "${GENERATED}/icu.rc" @ONLY)
  enable_language(RC)
  foreach(program IN ITEMS drawctl draw_tests)
    if(TARGET ${program})
      target_sources(${program} PRIVATE "${GENERATED}/icu.rc")
    endif()
  endforeach()
endif()

if(DRAW_BUILD_PLUGIN)
  set(SDK "${CMAKE_CURRENT_SOURCE_DIR}/../4D-Plugin-SDK/4D Plugin API")
  set(PLUGINS "${CMAKE_CURRENT_SOURCE_DIR}/Draw-test/Plugins")
  set(PLUGIN_RESOURCES manifest.json constants.xlf)
  file(GLOB PLUGIN CONFIGURE_DEPENDS src/plugin/*.cpp)
  if(APPLE)
    enable_language(OBJCXX)
    file(GLOB PLUGIN_MM CONFIGURE_DEPENDS src/plugin/*.mm)
  endif()
  # The SDK is third-party C, compiled as C++; its warnings are not ours.
  set_source_files_properties("${SDK}/4DPluginAPI.c" PROPERTIES LANGUAGE CXX COMPILE_OPTIONS "-w")
  if(APPLE)
    add_library(Draw MODULE ${PLUGIN} ${PLUGIN_MM} "${SDK}/4DPluginAPI.c" src/cli/Files.cpp ${PLUGIN_RESOURCES})
    set_target_properties(Draw PROPERTIES BUNDLE TRUE BUNDLE_EXTENSION bundle
      MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
      MACOSX_BUNDLE_GUI_IDENTIFIER com.4d.draw MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
      MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
      LIBRARY_OUTPUT_DIRECTORY "${PLUGINS}" LIBRARY_OUTPUT_DIRECTORY_DEBUG "${PLUGINS}" LIBRARY_OUTPUT_DIRECTORY_RELEASE "${PLUGINS}")
    set_source_files_properties(${PLUGIN_RESOURCES} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    target_link_libraries(Draw PRIVATE "-framework AppKit" "-framework PDFKit" "-framework ApplicationServices")
    target_link_options(Draw PRIVATE -Wl,-dead_strip -Wl,-exported_symbol,_FourDPackex)
    set(COMPONENTS "$<TARGET_BUNDLE_CONTENT_DIR:Draw>/Resources/Internal Components")
    set(CLOSURE "$<TARGET_FILE:Draw>")
    draw_copy_pdfium(Draw "$<TARGET_BUNDLE_CONTENT_DIR:Draw>/Frameworks")
  else()
    set(contents "${PLUGINS}/Draw/Contents")              # where the pipeline looks; it packs Draw.bundle
    add_library(Draw SHARED ${PLUGIN} "${SDK}/4DPluginAPI.c" src/cli/Files.cpp "${GENERATED}/icu.rc")
    set_target_properties(Draw PROPERTIES PREFIX "" SUFFIX ".4DX"
      RUNTIME_OUTPUT_DIRECTORY "${contents}/Windows64" RUNTIME_OUTPUT_DIRECTORY_DEBUG "${contents}/Windows64"
      RUNTIME_OUTPUT_DIRECTORY_RELEASE "${contents}/Windows64")
    # A response file: the Visual Studio generator turns a literal /MAP into settings that ClangCL drops.
    file(TO_NATIVE_PATH "${CMAKE_BINARY_DIR}/Draw.map" map)
    file(WRITE "${CMAKE_BINARY_DIR}/linkmap.rsp" "/MAP:\"${map}\"\n")
    target_link_options(Draw PRIVATE "/DEF:${SDK}/4DPluginAPI.def" /OPT:REF /OPT:ICF "@${CMAKE_BINARY_DIR}/linkmap.rsp")
    target_link_libraries(Draw PRIVATE user32 gdi32 advapi32 comdlg32 imm32)
    add_custom_command(TARGET Draw POST_BUILD
      COMMAND ${CMAKE_COMMAND} "-DCANDIDATES=${contents}/Windows64/Draw.map;$<TARGET_FILE_DIR:Draw>/Draw.map"
              "-DDESTINATION=${CMAKE_BINARY_DIR}/Draw.map" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CollectMap.cmake"
      COMMAND ${CMAKE_COMMAND} -E make_directory "${contents}/Resources"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/manifest.json"
              "${CMAKE_CURRENT_SOURCE_DIR}/constants.xlf" "${contents}/Resources")
    set(COMPONENTS "${contents}/Resources/Internal Components")
    draw_copy_pdfium(Draw "$<TARGET_FILE_DIR:Draw>")
    set(CLOSURE "${CMAKE_BINARY_DIR}/Draw.map" --search "${CMAKE_BINARY_DIR}")
  endif()
  target_include_directories(Draw PRIVATE "${SDK}")
  target_link_libraries(Draw PRIVATE draw_ui)
  # The form that the plugin opens for Go to Full Page.
  add_custom_target(Draw_components ALL COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/Internal Components" "${COMPONENTS}")
  add_dependencies(Draw_components Draw)

  find_package(Python3 COMPONENTS Interpreter)
  if(DRAW_BUILD_TESTS AND Python3_Interpreter_FOUND)     # third-party code in the binary has a notice
    add_test(NAME link_closure COMMAND "${Python3_EXECUTABLE}"
             "${CMAKE_CURRENT_SOURCE_DIR}/../tools/check_link_closure.py" ${CLOSURE})
  endif()
endif()
