if(MSVC)
  add_compile_options(/utf-8)
endif()

# output variables (kept for compatibility with existing consumer scripts)
set(G3DSQLITE_INCLUDE_DIRS ${PROJECT_SOURCE_DIR}/include CACHE PATH "")
set(G3DSQLITE_LIBRARIES libG3DSqlite CACHE STRING "")

file(GLOB G3DSQLITE_SOURCES CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp
)
file(GLOB G3DSQLITE_PUBLIC_HEADERS CONFIGURE_DEPENDS LIST_DIRECTORIES false
  ${PROJECT_SOURCE_DIR}/include/g3dsqlite/*.h
)

add_library(libG3DSqlite STATIC
  ${G3DSQLITE_SOURCES}
  ${G3DSQLITE_PUBLIC_HEADERS}
)
add_library(Geo3DML::g3dsqlite ALIAS libG3DSqlite)

target_include_directories(libG3DSqlite PUBLIC
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_link_libraries(libG3DSqlite PUBLIC libGeo3DML)

set_target_properties(libG3DSqlite PROPERTIES EXPORT_NAME g3dsqlite)

install(TARGETS libG3DSqlite EXPORT Geo3DMLTargets
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)