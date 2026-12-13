# Sessions and feature modules that wire core and platform together (apps/shell).
# Statements keep their original relative order; a library sits in the highest
# layer any of its sources belong to.

add_library(lume-music-desktop-session STATIC apps/shell/music_desktop_session.cpp)
target_include_directories(lume-music-desktop-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(lume-music-desktop-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(lume-music-desktop-session PUBLIC lume-music-desktop-controls lume-platform-windows)
lume_enable_native_warnings(lume-music-desktop-session)

add_library(lume-performance-session STATIC apps/shell/performance_session.cpp)

add_library(lume-pomodoro-session STATIC apps/shell/pomodoro_session.cpp)
target_include_directories(lume-pomodoro-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(lume-pomodoro-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(lume-pomodoro-session PUBLIC lume-pomodoro-view lume-platform-windows)
lume_enable_native_warnings(lume-pomodoro-session)

add_library(lume-moments-session STATIC apps/shell/moments_session.cpp)
target_include_directories(lume-moments-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(lume-moments-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(lume-moments-session PUBLIC lume-moments-player lume-platform-windows PRIVATE shell32 ole32)
lume_enable_native_warnings(lume-moments-session)

add_library(lume-countdown-session STATIC apps/shell/countdown_session.cpp)
target_include_directories(lume-countdown-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(lume-countdown-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(lume-countdown-session PUBLIC lume-countdown-view lume-platform-windows)
lume_enable_native_warnings(lume-countdown-session)

add_library(lume-weather-session STATIC apps/shell/weather_session.cpp platform/windows/weather/weather_tooltip.cpp)

add_library(lume-organizer-session STATIC apps/shell/organizer_session.cpp platform/windows/organizer/desktop_organizer_source.cpp)
target_include_directories(lume-organizer-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(lume-organizer-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(lume-organizer-session PUBLIC lume-organizer-view lume-widget-window lume-platform-windows PRIVATE shell32 ole32 uuid)
lume_enable_native_warnings(lume-organizer-session)
target_include_directories(lume-weather-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(lume-weather-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(lume-weather-session PUBLIC lume-weather-view lume-weather-runtime lume-widget-window lume-platform-windows PRIVATE comctl32 shell32 advapi32)
lume_enable_native_warnings(lume-weather-session)

add_library(lume-spectrum-session STATIC apps/shell/spectrum_session.cpp)
target_include_directories(lume-spectrum-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(lume-spectrum-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(lume-spectrum-session PUBLIC lume-spectrum-view lume-spectrum-runtime lume-widget-window lume-platform-windows PRIVATE gdiplus)
lume_enable_native_warnings(lume-spectrum-session)

add_library(lume-almanac-session STATIC apps/shell/almanac_session.cpp)
target_include_directories(lume-almanac-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(lume-almanac-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(lume-almanac-session PUBLIC lume-almanac-view lume-platform-windows)
lume_enable_native_warnings(lume-almanac-session)
target_include_directories(lume-performance-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(lume-performance-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(lume-performance-session PUBLIC lume-performance-view lume-platform-windows)
lume_enable_native_warnings(lume-performance-session)

add_library(lume-calendar-session STATIC apps/shell/calendar_session.cpp apps/shell/todo_session.cpp apps/shell/todo_board.cpp)
target_include_directories(lume-calendar-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(lume-calendar-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(lume-calendar-session PUBLIC lume-native-calendar lume-platform-windows PRIVATE lume-widget-ui)
lume_enable_native_warnings(lume-calendar-session)

add_subdirectory(platform/windows/minimize_animation)

include(cmake/ApplicationSettings.cmake)

include(cmake/Dock.cmake)


add_library(lume-material-permission-session STATIC apps/shell/material_capture_permission_session.cpp)
target_include_directories(lume-material-permission-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(lume-material-permission-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(lume-material-permission-session PRIVATE lume-platform-windows runtimeobject user32)
lume_enable_native_warnings(lume-material-permission-session)

add_library(lume-today-todo-session STATIC apps/shell/today_todo_session.cpp platform/windows/today_todo/today_todo_view.cpp)
target_include_directories(lume-today-todo-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(lume-today-todo-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(lume-today-todo-session PUBLIC lume-native-calendar lume-widget-window lume-platform-windows)
lume_enable_native_warnings(lume-today-todo-session)


add_library(lume-desktop-application STATIC
  apps/shell/desktop_application.cpp
  apps/shell/glass_settings_session.cpp
  apps/shell/resource_snapshot.cpp
  platform/windows/application_tray.cpp
  platform/windows/shell_activation.cpp
  platform/windows/dynamic_island/system_media_session.cpp
  platform/windows/dynamic_island/player_position.cpp)

add_library(lume-desktop-service-lifecycle STATIC apps/shell/desktop_service_lifecycle.cpp)
target_include_directories(lume-desktop-service-lifecycle PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(lume-desktop-service-lifecycle PUBLIC cxx_std_17)
lume_enable_native_warnings(lume-desktop-service-lifecycle)

target_include_directories(lume-desktop-application PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(lume-desktop-application PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
lume_enable_native_warnings(lume-desktop-application)
target_link_libraries(lume-desktop-application PRIVATE lume-material-permission-session)
target_link_libraries(lume-desktop-application PRIVATE lume-desktop-service-lifecycle)

target_link_libraries(lume-desktop-application PUBLIC
  lume-calendar-session lume-today-todo-session lume-performance-session
  lume-pomodoro-session lume-countdown-session lume-moments-session
  lume-spectrum-session lume-almanac-session lume-weather-session
  lume-organizer-session lume-native-clock lume-page-window lume-native-reminder
  lume-application-settings-session lume-dock-session lume-music-desktop-session
  PRIVATE shell32 ole32 bcrypt crypt32 runtimeobject psapi)
