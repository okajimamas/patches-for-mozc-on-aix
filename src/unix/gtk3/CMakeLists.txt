# Copyright 2026 okajimamas
# SPDX-License-Identifier: BSD-3-Clause

# The input method module for GTK 3. Use PKG_CONFIG_PATH to select GTK.
find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK3 REQUIRED gtk+-3.0)

# For packages, which are built with a copy of GTK in another directory. Also
# set CMAKE_SKIP_RPATH, so that the directory of the copy is not recorded.
set(MOZC_GTK_LIBPATH "" CACHE STRING
  "AIX only. Library search path of the installed files, separated by colons")
set(MOZC_GTK_ENV_FILE "" CACHE STRING
  "Shell script that sets the environment variables for GTK. mozc_tool reads it")

add_library(im-mozc MODULE
  im_mozc.cc candidate_window.cc key_translator.cc mode_indicator.cc popup.cc)
set_target_properties(im-mozc PROPERTIES PREFIX "" SUFFIX ".so")
target_include_directories(im-mozc PRIVATE ${GTK3_INCLUDE_DIRS})
target_link_directories(im-mozc PRIVATE ${GTK3_LIBRARY_DIRS})
target_link_libraries(im-mozc PRIVATE mozc_core ${GTK3_LIBRARIES})
# Do not expose Protocol Buffers and Abseil to the applications, which may have
# different versions of them.
if(CMAKE_SYSTEM_NAME STREQUAL "AIX")
  # Export only the symbols in im-mozc.exp, and keep the directories of GTK in
  # the library search path of the installed module.
  set_target_properties(im-mozc PROPERTIES
    AIX_EXPORT_ALL_SYMBOLS OFF
    INSTALL_RPATH_USE_LINK_PATH ON)
  target_link_options(im-mozc PRIVATE
    "-Wl,-bE:${CMAKE_CURRENT_SOURCE_DIR}/im-mozc.exp")
else()
  target_link_options(im-mozc PRIVATE
    "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/im-mozc.map")
endif()

install(TARGETS im-mozc LIBRARY DESTINATION gtk-3.0)
# The same as the output of gtk-query-immodules-3.0, which cannot load the module
# before the installation.
configure_file(immodules.cache.in immodules.cache @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/immodules.cache DESTINATION gtk-3.0)

# The settings and the user dictionary.
add_executable(mozc_tool
  mozc_tool.cc config_dialog.cc dictionary_tool.cc
  ../../client/user_dictionary/user_dictionary_importer.cc
  ../../client/user_dictionary/user_dictionary_storage.cc)
target_include_directories(mozc_tool PRIVATE ${GTK3_INCLUDE_DIRS})
target_link_directories(mozc_tool PRIVATE ${GTK3_LIBRARY_DIRS})
target_link_libraries(mozc_tool PRIVATE mozc_core ${GTK3_LIBRARIES})
if(MOZC_GTK_ENV_FILE)
  # mozc_tool is a script that reads the file and starts mozc_tool.bin.
  set_target_properties(mozc_tool PROPERTIES OUTPUT_NAME mozc_tool.bin)
  configure_file(mozc_tool.sh.in mozc_tool.sh @ONLY)
  install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/mozc_tool.sh
    DESTINATION . RENAME mozc_tool)
else()
  # The settings of the file chooser are under this directory.
  target_compile_definitions(mozc_tool PRIVATE
    MOZC_GTK_DATA_DIR="${GTK3_PREFIX}/share")
endif()
set_target_properties(mozc_tool PROPERTIES INSTALL_RPATH_USE_LINK_PATH ON)
install(TARGETS mozc_tool RUNTIME DESTINATION .)

# Desktop menu entries. They have no MimeType, so mimeinfo.cache is not needed.
foreach(name mozc-config mozc-dictionary)
  configure_file(${name}.desktop.in ${name}.desktop @ONLY)
  install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${name}.desktop
    DESTINATION share/applications)
endforeach()
set(ICON_DIR ../../data/images)
install(FILES ${ICON_DIR}/unix/ime_product_icon_opensource-32.png
  DESTINATION share/icons/hicolor/32x32/apps RENAME mozc.png)
install(FILES ${ICON_DIR}/product_icon_32bpp-128.png
  DESTINATION share/icons/hicolor/128x128/apps RENAME mozc.png)

if(MOZC_GTK_LIBPATH)
  # The last -blibpath is effective.
  target_link_libraries(im-mozc PRIVATE "-Wl,-blibpath:${MOZC_GTK_LIBPATH}")
  target_link_libraries(mozc_tool PRIVATE "-Wl,-blibpath:${MOZC_GTK_LIBPATH}")
endif()
