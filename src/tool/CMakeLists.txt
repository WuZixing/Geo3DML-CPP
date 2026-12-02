if(MSVC)
  add_compile_options(/utf-8)
endif()

add_executable(g3dconvert g3dconvert/main.cpp)
target_include_directories(g3dconvert PRIVATE
  ${PROJECT_SOURCE_DIR}/src/g3dsqlite
)
target_link_libraries(g3dconvert PRIVATE
  libG3DSqlite
  libG3DXML
)

install(TARGETS g3dconvert RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
