cmake_minimum_required(VERSION 3.14)
project(SearchEngine)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# === MongoDB C++ Driver ===
find_package(PkgConfig REQUIRED)
pkg_check_modules(MONGOCXX REQUIRED IMPORTED_TARGET libmongocxx)

# === основной исполняемый ===
add_executable(engine main.cpp stemming.cpp tokenisation.cpp)
target_link_libraries(engine PkgConfig::MONGOCXX)
target_include_directories(engine PRIVATE .)