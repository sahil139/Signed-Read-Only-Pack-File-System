cmake_minimum_required(VERSION 3.20)

project(packfsd LANGUAGES C CXX)

add_executable(packfs
  src/main.cpp
  src/fs.cpp
)

target_include_directories(packfs PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_link_libraries(packfs PRIVATE third_party_blake3 third_party_argparse)

find_package(OpenSSL REQUIRED)
target_link_libraries(packfs PRIVATE OpenSSL::Crypto)

find_package(ZSTD QUIET)
if(ZSTD_FOUND)
  target_compile_definitions(packfs PRIVATE PACKFS_HAVE_ZSTD=1)
  if(TARGET ZSTD::ZSTD)
    target_link_libraries(packfs PRIVATE ZSTD::ZSTD)
  else()
    target_link_libraries(packfs PRIVATE zstd)
  endif()
endif()

if(UNIX AND NOT APPLE)
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(FUSE3 REQUIRED fuse3)
  target_include_directories(packfs PRIVATE ${FUSE3_INCLUDE_DIRS})
  target_link_libraries(packfs PRIVATE ${FUSE3_LIBRARIES})
  target_compile_definitions(packfs PRIVATE PACKFS_HAVE_FUSE3=1)
elseif(APPLE)
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(FUSE3 REQUIRED fuse3)
  target_include_directories(packfs PRIVATE ${FUSE3_INCLUDE_DIRS})
  target_link_libraries(packfs PRIVATE ${FUSE3_LIBRARIES})
  target_compile_definitions(packfs PRIVATE PACKFS_HAVE_FUSE3=1)
else()
  message(WARNING "packfs disabled: FUSE not available on this platform")
endif()
