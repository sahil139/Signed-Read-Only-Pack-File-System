cmake_minimum_required(VERSION 3.20)

project(packctl LANGUAGES C CXX)

add_executable(packctl
  src/main.cpp
  src/build.cpp
  src/verify.cpp
  src/mount.cpp
  src/hashes.cpp
  src/crypto.cpp
  src/trailer.cpp
  src/pack_reader.cpp
)

find_package(ZSTD QUIET)
find_package(OpenSSL REQUIRED)

target_include_directories(packctl PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_link_libraries(packctl PRIVATE third_party_blake3 third_party_argparse OpenSSL::Crypto)

if(ZSTD_FOUND)
  target_compile_definitions(packctl PRIVATE PACKFS_HAVE_ZSTD=1)
  # Prefer imported target; fallback to plain library name
  if(TARGET ZSTD::ZSTD)
    target_link_libraries(packctl PRIVATE ZSTD::ZSTD)
  else()
    target_link_libraries(packctl PRIVATE zstd)
  endif()
endif()

if(WIN32)
  target_compile_definitions(packctl PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
