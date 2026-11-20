# Vendored libxml2, see README.md for the version and origin.
# Built as an object library whose objects are merged into libG3DXML,
# so consumers only need to link libG3DXML.
# Generated headers (config.h, libxml/xmlversion.h) are written to the
# build directory, never to the source directory.

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" LIBXML2_VERSION)
string(STRIP "${LIBXML2_VERSION}" LIBXML2_VERSION)
if(LIBXML2_VERSION MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)")
  set(LIBXML_MAJOR_VERSION ${CMAKE_MATCH_1})
  set(LIBXML_MINOR_VERSION ${CMAKE_MATCH_2})
  set(LIBXML_MICRO_VERSION ${CMAKE_MATCH_3})
else()
  message(FATAL_ERROR "Can not parse libxml2 version: ${LIBXML2_VERSION}")
endif()
set(LIBXML_VERSION ${LIBXML2_VERSION})
set(VERSION ${LIBXML2_VERSION})
set(LIBXML_VERSION_EXTRA "")
math(EXPR LIBXML_VERSION_NUMBER
  "${LIBXML_MAJOR_VERSION} * 10000 + ${LIBXML_MINOR_VERSION} * 100 + ${LIBXML_MICRO_VERSION}")
set(MODULE_EXTENSION "${CMAKE_SHARED_MODULE_SUFFIX}")

# Feature configuration, kept close to the historical vendored build:
# no iconv/zlib/HTML/HTTP/SAX1, UTF-8 plus built-in ISO-8859-X encodings.
set(WITH_C14N 1)
set(WITH_CATALOG 1)
set(WITH_DEBUG 0)
set(WITH_HTML 0)
set(WITH_HTTP 0)
set(WITH_ICONV 0)
set(WITH_ICU 0)
set(WITH_ISO8859X 1)
set(WITH_MODULES 1)
set(WITH_OUTPUT 1)
set(WITH_PATTERN 1)
set(WITH_PUSH 1)
set(WITH_READER 1)
set(WITH_REGEXPS 1)
set(WITH_RELAXNG 1)
set(WITH_SAX1 0)
set(WITH_SCHEMAS 1)
set(WITH_SCHEMATRON 1)
set(WITH_THREADS 1)
set(WITH_THREAD_ALLOC 0)
set(WITH_VALID 1)
set(WITH_WRITER 1)
set(WITH_XINCLUDE 1)
set(WITH_XPATH 1)
set(WITH_XPTR 1)
set(WITH_ZLIB 0)

include(CheckCSourceCompiles)
include(CheckIncludeFiles)
include(CheckLibraryExists)
include(CheckSymbolExists)
include(CMakePushCheckState)
include(GNUInstallDirs)

check_c_source_compiles("
  void __attribute__((destructor))
  f(void) {}
  int main(void) { return 0; }
" HAVE_FUNC_ATTRIBUTE_DESTRUCTOR)
check_symbol_exists(getentropy "sys/random.h" HAVE_DECL_GETENTROPY)
check_symbol_exists(glob "glob.h" HAVE_DECL_GLOB)
check_symbol_exists(mmap "sys/mman.h" HAVE_DECL_MMAP)
check_include_files(stdint.h HAVE_STDINT_H)

set(G3DLIBXML2_LINK_LIBRARIES "")
if(WITH_MODULES)
  cmake_push_check_state(RESET)
  set(CMAKE_REQUIRED_LIBRARIES ${CMAKE_DL_LIBS})
  check_symbol_exists(dlopen "dlfcn.h" HAVE_DLOPEN)
  cmake_pop_check_state()
  if(HAVE_DLOPEN)
    list(APPEND G3DLIBXML2_LINK_LIBRARIES ${CMAKE_DL_LIBS})
  else()
    check_library_exists(dld shl_load "" HAVE_SHLLOAD)
    if(HAVE_SHLLOAD)
      list(APPEND G3DLIBXML2_LINK_LIBRARIES dld)
    endif()
  endif()
endif()
if(WITH_THREADS)
  find_package(Threads REQUIRED)
  list(APPEND G3DLIBXML2_LINK_LIBRARIES ${CMAKE_THREAD_LIBS_INIT})
endif()
if(UNIX)
  list(APPEND G3DLIBXML2_LINK_LIBRARIES m)
endif()
if(WIN32)
  list(APPEND G3DLIBXML2_LINK_LIBRARIES bcrypt)
endif()

set(XML_SYSCONFDIR "${CMAKE_INSTALL_FULL_SYSCONFDIR}")

configure_file(config.h.cmake.in config.h)
configure_file(include/libxml/xmlversion.h.in libxml/xmlversion.h)

set(G3DLIBXML2_SOURCES
  buf.c
  chvalid.c
  dict.c
  encoding.c
  entities.c
  error.c
  globals.c
  hash.c
  list.c
  parser.c
  parserInternals.c
  SAX2.c
  threads.c
  tree.c
  uri.c
  valid.c
  xmlIO.c
  xmlmemory.c
  xmlstring.c
)
if(WITH_C14N)
  list(APPEND G3DLIBXML2_SOURCES c14n.c)
endif()
if(WITH_CATALOG)
  list(APPEND G3DLIBXML2_SOURCES catalog.c)
endif()
if(WITH_DEBUG)
  list(APPEND G3DLIBXML2_SOURCES debugXML.c)
endif()
if(WITH_HTML)
  list(APPEND G3DLIBXML2_SOURCES HTMLparser.c HTMLtree.c)
endif()
if(WITH_HTTP)
  list(APPEND G3DLIBXML2_SOURCES nanohttp.c)
endif()
if(WITH_MODULES)
  list(APPEND G3DLIBXML2_SOURCES xmlmodule.c)
endif()
if(WITH_OUTPUT)
  list(APPEND G3DLIBXML2_SOURCES xmlsave.c)
endif()
if(WITH_PATTERN)
  list(APPEND G3DLIBXML2_SOURCES pattern.c)
endif()
if(WITH_READER)
  list(APPEND G3DLIBXML2_SOURCES xmlreader.c)
endif()
if(WITH_REGEXPS)
  list(APPEND G3DLIBXML2_SOURCES xmlregexp.c)
endif()
if(WITH_RELAXNG)
  list(APPEND G3DLIBXML2_SOURCES relaxng.c)
endif()
if(WITH_SCHEMAS)
  list(APPEND G3DLIBXML2_SOURCES xmlschemas.c xmlschemastypes.c)
endif()
if(WITH_SCHEMATRON)
  list(APPEND G3DLIBXML2_SOURCES schematron.c)
endif()
if(WITH_WRITER)
  list(APPEND G3DLIBXML2_SOURCES xmlwriter.c)
endif()
if(WITH_XINCLUDE)
  list(APPEND G3DLIBXML2_SOURCES xinclude.c)
endif()
if(WITH_XPATH)
  list(APPEND G3DLIBXML2_SOURCES xpath.c)
endif()
if(WITH_XPTR)
  list(APPEND G3DLIBXML2_SOURCES xlink.c xpointer.c)
endif()

add_library(g3dlibxml2 OBJECT ${G3DLIBXML2_SOURCES})
target_include_directories(g3dlibxml2 PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${CMAKE_CURRENT_BINARY_DIR}
)
target_compile_definitions(g3dlibxml2 PRIVATE LIBXML_STATIC)
set_target_properties(g3dlibxml2 PROPERTIES
  C_STANDARD 11
  C_STANDARD_REQUIRED ON
)

set(G3DLIBXML2_INCLUDE_DIRS
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${CMAKE_CURRENT_BINARY_DIR}
  CACHE INTERNAL "libxml2 include directories: public headers and generated headers")
set(G3DLIBXML2_LINK_LIBRARIES ${G3DLIBXML2_LINK_LIBRARIES}
  CACHE INTERNAL "libxml2 link dependencies")
