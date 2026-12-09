# This file was automatically generated for projects
# without default 'CMakeLists.txt' file.

file(GLOB app_sources "${CMAKE_CURRENT_SOURCE_DIR}/*.c")

idf_component_register(SRCS ${app_sources} "bme280/bme280.c")
