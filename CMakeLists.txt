cmake_minimum_required(VERSION 3.20)

project(packfs LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)

set_property(GLOBAL PROPERTY USE_FOLDERS ON)

option(PACKFS_BUILD_PACKFS "Build FUSE daemon" ON)
option(PACKFS_BUILD_PACKCTL "Build CLI tool" ON)
option(PACKFS_BUILD_INDEXD "Build index daemon" ON)
option(PACKFS_BUILD_PACKGREP "Build query CLI" ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

add_subdirectory(third_party)

if(PACKFS_BUILD_PACKCTL)
  add_subdirectory(packctl)
endif()

if(PACKFS_BUILD_PACKFS)
  add_subdirectory(packfs)
endif()

if(PACKFS_BUILD_INDEXD)
  add_subdirectory(indexd)
endif()

if(PACKFS_BUILD_PACKGREP)
  add_subdirectory(packgrep)
endif()
