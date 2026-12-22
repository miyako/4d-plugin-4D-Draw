# PDFium, for Place PDF Page. A shared library, loaded on first use: see src/render/Pdf.cpp.
# To update: take the newest release, change TAG and the SHA-256 sums of the archives here and of the
# libraries in .github/plugin-pipeline.json (bundle_libraries), and run all tests.
set(PDFIUM_TAG "8218")
set(PDFIUM_BASE "https://github.com/bblanchon/pdfium-binaries/releases/download/chromium%2F${PDFIUM_TAG}")
set(PDFIUM_SHA_mac-univ  e024ecf4dbfaaee032266bfafd58fdc297a972e57968e3f89e60ba73e607d497)
set(PDFIUM_SHA_win-x64   b2618ee0062c49b784d42457f8ec9a7fa600f2068f3a3da29abed81966eae6ec)
set(PDFIUM_SHA_linux-x64 56a043d7a70a28d990a6dad6a72c84f7587d41c5ed763c830da58e06e3fcbc3b)
set(PDFIUM_ARCHIVE_DIR "" CACHE PATH "Folder with the PDFium archive, for offline builds")

if(APPLE)
  set(key mac-univ)
  set(name lib/libpdfium.dylib)
elseif(WIN32)
  set(key win-x64)
  set(name bin/pdfium.dll)
else()
  set(key linux-x64)
  set(name lib/libpdfium.so)
endif()
set(tgz "${CMAKE_BINARY_DIR}/_deps/pdfium-${PDFIUM_TAG}-${key}.tgz")
file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/_deps")
if(PDFIUM_ARCHIVE_DIR)
  file(COPY_FILE "${PDFIUM_ARCHIVE_DIR}/pdfium-${key}.tgz" "${tgz}" ONLY_IF_DIFFERENT)
endif()
file(DOWNLOAD "${PDFIUM_BASE}/pdfium-${key}.tgz" "${tgz}" EXPECTED_HASH SHA256=${PDFIUM_SHA_${key}} TLS_VERIFY ON)
set(PDFIUM_DIR "${CMAKE_BINARY_DIR}/_deps/pdfium-${key}")
if(NOT EXISTS "${PDFIUM_DIR}/.ok-${PDFIUM_SHA_${key}}")
  file(REMOVE_RECURSE "${PDFIUM_DIR}")
  file(ARCHIVE_EXTRACT INPUT "${tgz}" DESTINATION "${PDFIUM_DIR}")
  file(TOUCH "${PDFIUM_DIR}/.ok-${PDFIUM_SHA_${key}}")
endif()
set(PDFIUM_LIBRARY "${PDFIUM_DIR}/${name}")
add_library(draw_pdfium INTERFACE)                        # headers only: nothing is linked
target_include_directories(draw_pdfium SYSTEM INTERFACE "${PDFIUM_DIR}/include")
target_link_libraries(draw_pdfium INTERFACE ${CMAKE_DL_LIBS})

function(draw_copy_pdfium target folder)                  # next to the program, or into the bundle
  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${folder}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${PDFIUM_LIBRARY}" "${folder}")
endfunction()
