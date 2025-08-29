cmake_minimum_required(VERSION 3.20)

project(indexd LANGUAGES C CXX)

add_executable(indexd
  src/main.cpp
  src/indexer.cpp
  src/http.cpp
)

target_include_directories(indexd PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

find_package(SQLite3 QUIET)
if(TARGET SQLite::SQLite3)
  target_link_libraries(indexd PRIVATE SQLite::SQLite3 third_party_argparse)
else()
  target_link_libraries(indexd PRIVATE sqlite3 third_party_argparse)
endif()
