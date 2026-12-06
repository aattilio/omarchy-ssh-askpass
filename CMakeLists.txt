cmake_minimum_required(VERSION 3.21)
project(ssh-askpass LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Test)
find_package(PkgConfig REQUIRED)
pkg_check_modules(SODIUM REQUIRED IMPORTED_TARGET libsodium)
pkg_check_modules(FONTCONFIG REQUIRED IMPORTED_TARGET fontconfig)

# Everything but main.cpp, shared by the app and the tests.
add_library(ssh_askpass_core STATIC
  src/askpasscontroller.cpp
  src/askpasscontroller.h
  src/theme.cpp
  src/theme.h
  src/translator.cpp
  src/translator.h
)
target_include_directories(ssh_askpass_core PUBLIC src)
target_link_libraries(ssh_askpass_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 PkgConfig::SODIUM PkgConfig::FONTCONFIG)
target_compile_options(ssh_askpass_core PUBLIC -Wall -Wextra -Wpedantic -Werror)

add_executable(omarchy-ssh-askpass src/main.cpp src/resources.qrc)
target_link_libraries(omarchy-ssh-askpass PRIVATE ssh_askpass_core)

enable_testing()
add_executable(ssh_askpass_tests tests/ssh_askpass_tests.cpp)
target_link_libraries(ssh_askpass_tests PRIVATE ssh_askpass_core Qt6::Test)
target_compile_definitions(ssh_askpass_tests PRIVATE SSH_ASKPASS_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
add_test(NAME ssh_askpass_tests COMMAND ssh_askpass_tests)
set_tests_properties(ssh_askpass_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

include(GNUInstallDirs)
install(TARGETS omarchy-ssh-askpass RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/omarchy-ssh-askpass)
install(FILES share/systemd/user/omarchy-ssh-agent.service
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/systemd/user)
