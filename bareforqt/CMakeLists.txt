find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
file(GLOB_RECURSE module_sources CONFIGURE_DEPENDS
  "${PROJECT_SOURCE_DIR}/modules/*.c" "${PROJECT_SOURCE_DIR}/modules/*.cpp")
file(GLOB module_build_files CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/modules/*/CMakeLists.txt")
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/fields.h"
  COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/fields.py"
    "${PROJECT_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/fields.h" "${MODULES_DETECTED}"
  DEPENDS fields.py ${module_sources} ${module_build_files}
    ${PROJECT_SOURCE_DIR}/src/config.c ${PROJECT_SOURCE_DIR}/src/account.c
    ${PROJECT_SOURCE_DIR}/src/module.c ${PROJECT_SOURCE_DIR}/src/log.c
    ${PROJECT_SOURCE_DIR}/docs/examples/config ${PROJECT_SOURCE_DIR}/docs/examples/accounts
  VERBATIM)
set(qt_sources
  main.cpp
  sip/engine.cpp
  sip/calls.cpp
  sip/accounts.cpp
  sip/videodevices.cpp
  sip/devices.cpp
  sip/videodisplay.cpp
  sip/audiogain.cpp
  sip/runtimeconfig.cpp
  config/accountdocument.cpp
  config/configdocument.cpp
  config/configstore.cpp
  ui/settingspage.cpp
  ui/accountsettings.cpp
  ui/configform.cpp
  ui/formfield.cpp
  ui/settingslabels.cpp
  ui/advancedconfig.cpp
  storage/callhistory.cpp
  storage/callrecorder.cpp
  ui/mainwindow.cpp
  ui/tray.cpp
  ui/dialerpage.cpp
  ui/recordingplayer.cpp
  ui/callpage.cpp
  ui/callcontrols.cpp
  ui/videoview.cpp
  ui/widgets.cpp
)
set_source_files_properties(${qt_sources} PROPERTIES LANGUAGE CXX)
add_executable(bareforqt ${qt_sources} ui/resources.qrc "${CMAKE_CURRENT_BINARY_DIR}/fields.h")
if(WIN32)
  enable_language(RC)
  set_target_properties(bareforqt PROPERTIES WIN32_EXECUTABLE ON)
  target_sources(bareforqt PRIVATE ui/windows.rc)
  set_source_files_properties(ui/windows.rc PROPERTIES
    OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/ui/app-icon.ico")
endif()
set_target_properties(bareforqt PROPERTIES AUTOMOC ON AUTORCC ON CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_include_directories(bareforqt PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/include" "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(bareforqt PRIVATE Qt6::Widgets baresip ${LINKLIBS})
target_compile_definitions(bareforqt PRIVATE BAREFORQT_MODULE_DIR="$<TARGET_FILE_DIR:baresip_exe>")
add_dependencies(bareforqt baresip_exe ${MODULES_DETECTED})
configure_file(sounds/ring.wav sounds/ring.wav COPYONLY)
configure_file(sounds/hangup.wav sounds/hangup.wav COPYONLY)
target_compile_definitions(bareforqt PRIVATE BAREFORQT_SOUND_DIR="${CMAKE_CURRENT_BINARY_DIR}/sounds")

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  configure_file(ui/app-icon.png bareforqt-icon.png COPYONLY)
  configure_file(bareforqt.desktop.in bareforqt.desktop.gen @ONLY)
  get_property(multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
  set(launcher_name BareForQt)
  if(multi_config)
    set(launcher_name "BareForQt-$<CONFIG>")
  endif()
  file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${launcher_name}.desktop"
    INPUT "${CMAKE_CURRENT_BINARY_DIR}/bareforqt.desktop.gen"
    FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE
      WORLD_READ WORLD_EXECUTE)
endif()


# FFmpeg exposes codec, format and hardware names accepted by the modules.
if(TARGET avcodec OR TARGET avformat)
  find_package(FFMPEG QUIET COMPONENTS avcodec avformat avutil)
  if(FFMPEG_FOUND)
    target_include_directories(bareforqt PRIVATE ${FFMPEG_INCLUDE_DIRS})
    target_link_libraries(bareforqt PRIVATE ${FFMPEG_LIBRARIES})
    target_compile_definitions(bareforqt PRIVATE BAREFORQT_FFMPEG)
  endif()
endif()

find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
  pkg_check_modules(BAREFORQT_SWRESAMPLE QUIET IMPORTED_TARGET libswresample libavutil)
  if(TARGET PkgConfig::BAREFORQT_SWRESAMPLE)
    target_link_libraries(bareforqt PRIVATE PkgConfig::BAREFORQT_SWRESAMPLE)
    target_compile_definitions(bareforqt PRIVATE BAREFORQT_SWRESAMPLE)
  endif()
endif()
