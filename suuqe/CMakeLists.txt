cmake_minimum_required(VERSION 3.16)
project(suuqe LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(AVFORMAT REQUIRED libavformat)
pkg_check_modules(AVCODEC REQUIRED libavcodec)
pkg_check_modules(AVUTIL REQUIRED libavutil)
pkg_check_modules(SWSCALE REQUIRED libswscale)

find_package(JPEG REQUIRED)

include_directories(
  ${PROJECT_SOURCE_DIR}/include
  ${AVFORMAT_INCLUDE_DIRS}
  ${AVCODEC_INCLUDE_DIRS}
  ${AVUTIL_INCLUDE_DIRS}
  ${SWSCALE_INCLUDE_DIRS}
  ${JPEG_INCLUDE_DIRS}
)

link_directories(
  ${AVFORMAT_LIBRARY_DIRS}
  ${AVCODEC_LIBRARY_DIRS}
  ${AVUTIL_LIBRARY_DIRS}
  ${SWSCALE_LIBRARY_DIRS}
)

add_library(suuqe_decoder SHARED
  src/decoder.cpp
)

target_compile_definitions(suuqe_decoder PRIVATE SUUQE_BUILD)

target_include_directories(suuqe_decoder PUBLIC ${PROJECT_SOURCE_DIR}/include)

target_link_libraries(suuqe_decoder PUBLIC
  ${AVFORMAT_LIBRARIES}
  ${AVCODEC_LIBRARIES}
  ${AVUTIL_LIBRARIES}
  ${SWSCALE_LIBRARIES}
  JPEG::JPEG
)

add_executable(suuqe_app app/main.cpp)
target_link_libraries(suuqe_app PRIVATE suuqe_decoder JPEG::JPEG)

install(TARGETS suuqe_decoder suuqe_app
  RUNTIME DESTINATION bin
  LIBRARY DESTINATION lib
  ARCHIVE DESTINATION lib
)
