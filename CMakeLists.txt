cmake_minimum_required(VERSION 3.16)
project(QtUltimaRPG VERSION 1.0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Test)

file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS "src/*.cpp")
file(GLOB_RECURSE CORE_HEADERS CONFIGURE_DEPENDS "include/*.h")
list(REMOVE_ITEM CORE_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp")

add_library(QtUltimaRPGCore STATIC
    ${CORE_SOURCES}
    ${CORE_HEADERS}
)
target_include_directories(QtUltimaRPGCore PUBLIC include)
target_link_libraries(QtUltimaRPGCore PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
)

add_executable(QtUltimaRPG src/main.cpp)
target_link_libraries(QtUltimaRPG PRIVATE QtUltimaRPGCore)

if(APPLE)
    set_target_properties(QtUltimaRPG PROPERTIES MACOSX_BUNDLE TRUE)
endif()

enable_testing()
add_subdirectory(UT)
