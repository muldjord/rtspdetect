cmake_minimum_required(VERSION 3.16)
project(rtspdetect VERSION 1.0.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)
pkg_check_modules(MOSQUITTO REQUIRED IMPORTED_TARGET libmosquitto)
find_package(OpenCV REQUIRED COMPONENTS core imgproc videoio dnn)
find_package(Threads REQUIRED)
add_executable(rtspdetect
  src/main.cpp
  src/config.cpp
  src/detector.cpp
  src/motion_detector.cpp
  src/mqtt.cpp
  src/video.cpp
)
target_include_directories(rtspdetect PRIVATE include ${OpenCV_INCLUDE_DIRS})
target_link_libraries(rtspdetect PRIVATE PkgConfig::MOSQUITTO ${OpenCV_LIBS} Threads::Threads)
target_compile_options(rtspdetect PRIVATE -Wall -Wextra -Wpedantic)
install(TARGETS rtspdetect RUNTIME DESTINATION bin)
