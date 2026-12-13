cmake_minimum_required(VERSION 3.5...4.0)
project(pvr.xtreamcodes)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}")

find_package(Kodi REQUIRED)
find_package(CURL REQUIRED)
find_package(NlohmannJson REQUIRED)

set(XTREAM_SOURCES
  src/Addon.cpp
  src/XtreamClient.cpp
)
set(XTREAM_HEADERS
  src/XtreamClient.h
)

include_directories(${KODI_INCLUDE_DIR}/.. ${NLOHMANNJSON_INCLUDE_DIRS} ${CURL_INCLUDE_DIRS})
set(DEPLIBS ${CURL_LIBRARIES})
build_addon(pvr.xtreamcodes XTREAM DEPLIBS)
include(CPack)
