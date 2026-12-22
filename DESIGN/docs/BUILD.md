# Build files

The Linux branch was configured and linked against the pinned archive, producing a test `drawctl`. The macOS and Windows branches follow 4D Chart's working build but have not been run.

On Windows, 4D Chart notes that the Visual Studio generator drops a literal `/MAP` option with the ClangCL toolset. Pass it through a response file if `Draw.map` is missing.

## Draw/CMakeLists.txt

```cmake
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
```

## Draw/cmake/Skia.cmake

```cmake
set(TAG "m144-e2e6623374-4")
set(BASE "https://github.com/JetBrains/skia-pack/releases/download/${TAG}")
set(SHA_macos-arm64   5ec2f81f28bf79ce4b9fd744dd183b3f718cb72a742a8465ae44f395a7bfb411)
set(SHA_macos-x64     077513011356f9d96c596def3c5b292e43c705dc6902812daa82bc147303a9f4)
set(SHA_windows-x64   50869b098a4f72f5843687093a1a8fdd94e5d61d98397024bb4e521227fedcba)
set(SHA_linux-x64     895628ecaf8f60dee5b4c3b04574a290335408049110a008d79ad4668382a79b)
set(SKIA_ARCHIVE_DIR "" CACHE PATH "Folder with the archives, for offline builds")

function(draw_fetch key out)
  string(REPLACE "-" ";" part ${key})
  list(GET part 0 os)
  list(GET part 1 arch)
  set(file "Skia-${TAG}-${os}-Release-${arch}.zip")
  set(zip "${CMAKE_BINARY_DIR}/_deps/${file}")
  if(SKIA_ARCHIVE_DIR)
    file(COPY_FILE "${SKIA_ARCHIVE_DIR}/${file}" "${zip}" ONLY_IF_DIFFERENT)
  endif()
  file(DOWNLOAD "${BASE}/${file}" "${zip}" EXPECTED_HASH SHA256=${SHA_${key}} TLS_VERIFY ON)
  set(dir "${CMAKE_BINARY_DIR}/_deps/skia-${key}")
  if(NOT EXISTS "${dir}/.ok-${SHA_${key}}")
    file(REMOVE_RECURSE "${dir}")
    file(ARCHIVE_EXTRACT INPUT "${zip}" DESTINATION "${dir}")
    file(TOUCH "${dir}/.ok-${SHA_${key}}")
  endif()
  set(${out} "${dir}" PARENT_SCOPE)
endfunction()

set(MODULES skparagraph skshaper skunicode_icu skunicode_core svg skresources skia harfbuzz icu
            bentleyottmann expat skcms wuffs)
file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/_deps")
add_library(draw_skia INTERFACE)
if(APPLE)
  set(archs ${CMAKE_OSX_ARCHITECTURES})
  if(NOT archs)
    set(archs ${CMAKE_SYSTEM_PROCESSOR})
  endif()
  list(TRANSFORM archs REPLACE "x86_64" "x64")
  foreach(arch IN LISTS archs)
    draw_fetch(macos-${arch} dir)
    list(APPEND dirs "${dir}/out/Release-macos-${arch}")
  endforeach()
  target_include_directories(draw_skia SYSTEM INTERFACE "${dir}")   # headers are the same in both
  foreach(m IN LISTS MODULES ITEMS png jpeg zlib webp webp_sse41 dng_sdk piex)
    set(inputs ${dirs})
    list(TRANSFORM inputs APPEND "/lib${m}.a")
    set(fat "${CMAKE_BINARY_DIR}/_deps/universal/lib${m}.a")
    if(NOT EXISTS "${fat}")
      file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/_deps/universal")
      execute_process(COMMAND lipo -create ${inputs} -output "${fat}" COMMAND_ERROR_IS_FATAL ANY)
    endif()
    target_link_libraries(draw_skia INTERFACE "${fat}")
  endforeach()
  target_link_libraries(draw_skia INTERFACE "-framework CoreText" "-framework CoreGraphics"
    "-framework CoreFoundation" "-framework ImageIO" "-framework CoreServices")
elseif(WIN32)
  draw_fetch(windows-x64 dir)
  target_include_directories(draw_skia SYSTEM INTERFACE "${dir}")
  foreach(m IN LISTS MODULES ITEMS libpng libjpeg libwebp libwebp_sse41 zlib)
    target_link_libraries(draw_skia INTERFACE "${dir}/out/Release-windows-x64/${m}.lib")
  endforeach()
  target_link_libraries(draw_skia INTERFACE user32 gdi32 ole32 oleaut32 dwrite)
  set(DRAW_ICU_DATA "${dir}/out/Release-windows-x64/icudtl.dat")
else()
  draw_fetch(linux-x64 dir)
  target_include_directories(draw_skia SYSTEM INTERFACE "${dir}")
  set(libs "")
  foreach(m IN LISTS MODULES ITEMS png jpeg webp webp_sse41 zlib freetype2 dng_sdk piex)
    list(APPEND libs "${dir}/out/Release-linux-x64/lib${m}.a")
  endforeach()
  target_link_libraries(draw_skia INTERFACE -Wl,--start-group ${libs} -Wl,--end-group fontconfig pthread dl)
endif()
target_compile_definitions(draw_skia INTERFACE SK_RELEASE)
```

## contracts/dependencies.json

```json
{
  "schema": 1,
  "dependencies": [
    {
      "name": "4D-Plugin-SDK",
      "kind": "submodule",
      "url": "https://github.com/4d/4D-Plugin-SDK.git",
      "commit": "ad7944bc7a13d93db8097c4c8ff55ba2f6e36f86"
    },
    {
      "name": "dear-imgui",
      "kind": "submodule",
      "url": "https://github.com/ocornut/imgui.git",
      "commit": "1ddd7ee13d12cf2663ca175141e38398fab39711",
      "license": "MIT"
    },
    {
      "name": "skia-pack",
      "kind": "archive",
      "url": "https://github.com/JetBrains/skia-pack/releases/download/m144-e2e6623374-4",
      "tag": "m144-e2e6623374-4",
      "license": "BSD-3-Clause",
      "archives": [
        {
          "platform": "macos-arm64",
          "file": "Skia-m144-e2e6623374-4-macos-Release-arm64.zip",
          "sha256": "5ec2f81f28bf79ce4b9fd744dd183b3f718cb72a742a8465ae44f395a7bfb411"
        },
        {
          "platform": "macos-x64",
          "file": "Skia-m144-e2e6623374-4-macos-Release-x64.zip",
          "sha256": "077513011356f9d96c596def3c5b292e43c705dc6902812daa82bc147303a9f4"
        },
        {
          "platform": "windows-x64",
          "file": "Skia-m144-e2e6623374-4-windows-Release-x64.zip",
          "sha256": "50869b098a4f72f5843687093a1a8fdd94e5d61d98397024bb4e521227fedcba"
        },
        {
          "platform": "linux-x64",
          "file": "Skia-m144-e2e6623374-4-linux-Release-x64.zip",
          "sha256": "895628ecaf8f60dee5b4c3b04574a290335408049110a008d79ad4668382a79b"
        }
      ],
      "components": [
        "skia",
        "skparagraph",
        "skshaper",
        "skunicode",
        "svg",
        "icu",
        "harfbuzz",
        "libpng",
        "libjpeg-turbo",
        "zlib",
        "expat",
        "wuffs",
        "libwebp",
        "dng-sdk",
        "piex",
        "skcms",
        "bentleyottmann"
      ]
    }
  ]
}
```

## Windows ICU data

`Draw.rc` holds one line. `DllMain` must not call ICU; load the data on `kInitPlugin` instead.

```
ICUDATA RCDATA "icudtl.dat"
```

The loader:

```cpp
// Call once, before any SkUnicode or SkParagraph use. The resource stays mapped for the module's life.
bool loadIcuData(HMODULE module) {
    HRSRC r = FindResourceW(module, L"ICUDATA", RT_RCDATA);
    HGLOBAL h = r ? LoadResource(module, r) : nullptr;
    const void* data = h ? LockResource(h) : nullptr;
    UErrorCode status = U_ZERO_ERROR;
    if (data) udata_setCommonData(data, &status);
    return data && U_SUCCESS(status);
}
```
