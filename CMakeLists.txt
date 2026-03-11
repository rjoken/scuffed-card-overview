cmake_minimum_required(VERSION 3.16)
project(MyWxApp)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(wxWidgets COMPONENTS core base REQUIRED)
include(${wxWidgets_USE_FILE})

add_executable(MyWxApp src/main.cpp)
target_link_libraries(MyWxApp ${wxWidgets_LIBRARIES})

target_include_directories(MyWxApp PRIVATE ${CMAKE_SOURCE_DIR}/include)
