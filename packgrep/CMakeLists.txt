cmake_minimum_required(VERSION 3.20)

project(packgrep LANGUAGES C CXX)

add_executable(packgrep
  src/main.cpp
)

find_package(SQLite3 QUIET)
if(TARGET SQLite::SQLite3)
  target_link_libraries(packgrep PRIVATE SQLite::SQLite3 third_party_argparse)
else()
  target_link_libraries(packgrep PRIVATE sqlite3 third_party_argparse)
endif()
