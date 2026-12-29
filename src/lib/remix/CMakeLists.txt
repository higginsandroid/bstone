cmake_minimum_required(VERSION 3.5.0 FATAL_ERROR)
project(bstone_lib_remix VERSION 0.6.5 LANGUAGES NONE)

message(STATUS "[bstone_lib_remix] v${PROJECT_VERSION}")

add_library(bstone_lib_remix INTERFACE)
add_library(bstone::lib::remix ALIAS bstone_lib_remix)

target_include_directories(bstone_lib_remix INTERFACE include)
