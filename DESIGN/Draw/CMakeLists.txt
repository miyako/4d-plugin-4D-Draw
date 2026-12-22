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
option(DRAW_BUILD_CLI "Build drawctl" ON)
option(DRAW_BUILD_TESTS "Build native tests" ON)
include(cmake/Skia.cmake)                                # defines draw_skia, pinned by SHA-256

file(GLOB CORE CONFIGURE_DEPENDS src/core/*.cpp)
add_library(draw_core STATIC ${CORE})
target_include_directories(draw_core PUBLIC src)         # no third-party include path here

file(GLOB RENDER CONFIGURE_DEPENDS src/render/*.cpp)
add_library(draw_render STATIC ${RENDER})
target_link_libraries(draw_render PUBLIC draw_core PRIVATE draw_skia)

if(DRAW_BUILD_CLI)
  add_executable(drawctl src/cli/main.cpp)
  target_link_libraries(drawctl PRIVATE draw_render)
endif()

if(DRAW_BUILD_TESTS)
  enable_testing()
  file(GLOB TESTS CONFIGURE_DEPENDS tests/*.cpp)
  add_executable(draw_tests ${TESTS})
  target_link_libraries(draw_tests PRIVATE draw_render)
  add_test(NAME draw_tests COMMAND draw_tests)
  add_test(NAME conformance_core COMMAND drawctl exec --check
           --input "${CMAKE_CURRENT_SOURCE_DIR}/tests/conformance/conformance-core.jsonl")
endif()

if(DRAW_BUILD_PLUGIN)
  set(SDK "${CMAKE_CURRENT_SOURCE_DIR}/../4D-Plugin-SDK/4D Plugin API")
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

  file(GLOB PLUGIN CONFIGURE_DEPENDS src/plugin/*.cpp)
  if(APPLE)
    enable_language(OBJCXX)
    file(GLOB PLUGIN_MM CONFIGURE_DEPENDS src/plugin/*.mm)
  endif()
  set_source_files_properties("${SDK}/4DPluginAPI.c" PROPERTIES LANGUAGE CXX)
  add_library(Draw MODULE ${PLUGIN} ${PLUGIN_MM} "${SDK}/4DPluginAPI.c" manifest.json constants.xlf)
  target_include_directories(Draw PRIVATE "${SDK}")
  target_link_libraries(Draw PRIVATE draw_ui)
  if(APPLE)
    set_target_properties(Draw PROPERTIES BUNDLE TRUE BUNDLE_EXTENSION bundle
      MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in")
    set_source_files_properties(manifest.json constants.xlf PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    target_link_libraries(Draw PRIVATE "-framework AppKit" "-framework PDFKit")
    target_link_options(Draw PRIVATE -Wl,-dead_strip -Wl,-exported_symbol,_FourDPackex)
  else()
    set_target_properties(Draw PROPERTIES PREFIX "" SUFFIX ".4DX")
    target_sources(Draw PRIVATE src/plugin/Draw.rc)      # embeds icudtl.dat as RCDATA
    target_link_options(Draw PRIVATE "/DEF:${SDK}/4DPluginAPI.def" /OPT:REF /OPT:ICF
                        "/MAP:${CMAKE_BINARY_DIR}/Draw.map")
    target_link_libraries(Draw PRIVATE user32 gdi32 advapi32 comdlg32 imm32 winspool)
  endif()
endif()
