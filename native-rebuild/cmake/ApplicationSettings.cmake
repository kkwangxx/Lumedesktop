include_guard(GLOBAL)
get_filename_component(_application_settings_root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
find_package(Threads REQUIRED)

add_library(lume-application-settings-session STATIC
  "${_application_settings_root}/core/application_settings/preferences_codec.cpp"
  "${_application_settings_root}/core/application_settings/service.cpp"
  "${_application_settings_root}/core/ui/application_settings_page_protocol.cpp"
  "${_application_settings_root}/platform/windows/application_settings/preferences_file.cpp"
  "${_application_settings_root}/platform/windows/application_settings/startup_registration.cpp"
  "${_application_settings_root}/platform/windows/application_settings/startup_task.cpp"
  "${_application_settings_root}/apps/shell/application_settings_session.cpp"
)
target_include_directories(lume-application-settings-session PUBLIC "${_application_settings_root}")
target_compile_features(lume-application-settings-session PUBLIC cxx_std_17)
target_compile_definitions(lume-application-settings-session PRIVATE
  UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(lume-application-settings-session PRIVATE Threads::Threads winhttp advapi32 user32 bcrypt shell32 ole32 oleaut32 taskschd)
if(COMMAND lume_enable_native_warnings)
  lume_enable_native_warnings(lume-application-settings-session)
endif()
