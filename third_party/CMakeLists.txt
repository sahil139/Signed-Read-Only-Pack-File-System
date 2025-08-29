# third_party CMake

add_library(third_party_blake3 STATIC
  blake3/blake3.c
)

target_include_directories(third_party_blake3 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/blake3)

add_library(third_party_argparse INTERFACE)

target_include_directories(third_party_argparse INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/argparse)

target_include_directories(third_party_blake3 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/blake3)

# Provide an imported SQLite::SQLite3 target if not found
find_package(SQLite3 QUIET)
if(NOT TARGET SQLite::SQLite3)
  add_library(SQLite::SQLite3 INTERFACE IMPORTED)
  target_link_libraries(SQLite::SQLite3 INTERFACE sqlite3)
endif()
