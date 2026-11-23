cmake_minimum_required(VERSION 3.21)
project(installed_consumer LANGUAGES CXX)
find_package(cpp_yyjson CONFIG REQUIRED PATHS "${PACKAGE_PREFIX}" NO_DEFAULT_PATH)
add_subdirectory(app)
