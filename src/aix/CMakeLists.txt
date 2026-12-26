# Copyright 2026 okajimamas
# SPDX-License-Identifier: BSD-3-Clause

# Builds Mozc without Bazel, from the source tree created by make_bundle.py.
cmake_minimum_required(VERSION 3.20)
project(mozc_aix C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
find_package(Threads REQUIRED)

set(MOZC_PREFIX "/opt/mozc" CACHE STRING "Directory to install Mozc in")
option(MOZC_BUILD_GTK3 "Build the input method module for GTK 3" OFF)
set(CMAKE_INSTALL_PREFIX "${MOZC_PREFIX}" CACHE PATH "" FORCE)

include(sources.cmake)

# Mozc relies on char being unsigned. The others follow the Bazel build.
add_compile_options(
  $<$<COMPILE_LANGUAGE:CXX>:-funsigned-char>
  -Wno-sign-compare -Wno-char-subscripts)
if(CMAKE_SYSTEM_NAME STREQUAL "AIX")
  add_compile_definitions(_ALL_SOURCE _THREAD_SAFE)
endif()
set(MOZC_MIN_LOG_LEVEL 100 CACHE STRING "Logs below this level are removed")
add_compile_definitions(ABSL_MIN_LOG_LEVEL=${MOZC_MIN_LOG_LEVEL})

add_library(mozc_absl STATIC ${ABSEIL_SOURCES})
target_include_directories(mozc_absl PUBLIC third_party/abseil-cpp)
target_compile_options(mozc_absl PRIVATE -w)
target_link_libraries(mozc_absl PUBLIC Threads::Threads)

add_library(mozc_protobuf STATIC ${PROTOBUF_SOURCES})
target_include_directories(mozc_protobuf PUBLIC
  third_party/protobuf/src
  third_party/protobuf_gen
  third_party/protobuf/third_party/utf8_range)
target_compile_options(mozc_protobuf PRIVATE -w)
target_link_libraries(mozc_protobuf PUBLIC mozc_absl)

add_library(mozc_core STATIC ${MOZC_SOURCES})
target_include_directories(mozc_core PUBLIC mozc gen)
target_compile_definitions(mozc_core PUBLIC MOZC_BUILD)
target_link_libraries(mozc_core PUBLIC mozc_protobuf mozc_absl)
set_source_files_properties(mozc/base/system_util.cc PROPERTIES
  COMPILE_DEFINITIONS
  "MOZC_SERVER_DIR=\"${MOZC_PREFIX}\";MOZC_DOCUMENT_DIR=\"${MOZC_PREFIX}/documents\"")
set_source_files_properties(mozc/client/client_impl.cc PROPERTIES
  COMPILE_DEFINITIONS "MOZC_USE_SVS_JAPANESE")
set_source_files_properties(mozc/data_manager/oss/oss_data_manager.cc PROPERTIES
  COMPILE_DEFINITIONS
  "MOZC_DATASET_MAGIC_NUMBER_LENGTH=7;MOZC_DATASET_FILE=\"${MOZC_PREFIX}/mozc.data\"")

add_executable(mozc_server mozc/server/mozc_server_main.cc)
target_link_libraries(mozc_server mozc_core)

add_executable(mozc_emacs_helper mozc/unix/emacs/mozc_emacs_helper.cc)
target_link_libraries(mozc_emacs_helper mozc_core)

add_executable(mozc_aix_smoke_test
  mozc/aix/smoke_test.cc
  mozc/client/user_dictionary/user_dictionary_storage.cc)
target_link_libraries(mozc_aix_smoke_test mozc_core)

install(TARGETS mozc_server mozc_emacs_helper mozc_aix_smoke_test
  RUNTIME DESTINATION .)
install(FILES data/mozc.data mozc/unix/emacs/mozc.el DESTINATION .)
install(DIRECTORY licenses DESTINATION .)

if(MOZC_BUILD_GTK3)
  add_subdirectory(mozc/unix/gtk3)
endif()
