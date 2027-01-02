cmake_minimum_required(VERSION 3.5.0 FATAL_ERROR)
project(bstone_lib_xxhash VERSION 0.8.2 LANGUAGES NONE)

message(STATUS "[bstone_lib_xxhash] v${PROJECT_VERSION}")

add_library(bstone_lib_xxhash INTERFACE)
add_library(bstone::lib::xxhash ALIAS bstone_lib_xxhash)

target_include_directories(bstone_lib_xxhash INTERFACE include)
