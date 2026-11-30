cmake_minimum_required(VERSION 3.20)
project(IGIHU VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(SFML 3 COMPONENTS Graphics Window Audio System REQUIRED)
find_package(Threads REQUIRED)

add_executable(igihu
  src/main.cpp
  src/Audio.cpp
  src/Data.cpp
  src/Fighter.cpp
  src/Stage.cpp
  src/Game.cpp
  src/Screens.cpp
  src/StoryMode.cpp
  src/Fight.cpp
  src/Rhythm.cpp
  src/rig/Geometry.cpp
  src/rig/CharacterRig.cpp
  src/chars/Lysandros.cpp
)
target_compile_options(igihu PRIVATE -O2 -Wall -Wextra -Wno-unused-parameter)
target_link_libraries(igihu PRIVATE SFML::Graphics SFML::Window SFML::Audio SFML::System Threads::Threads)

# Copy assets next to the executable so the game runs from the build folder.
add_custom_command(TARGET igihu POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:igihu>/assets)
