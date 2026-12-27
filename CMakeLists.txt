cmake_minimum_required(VERSION 3.16)
project(QtUltimaRPG VERSION 1.0.7 LANGUAGES CXX)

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

# 圖塊檔由 tilegen 離線產生並納入版本控制。改過 tools/tilegen.cpp 或 tools/tilegen/ 後執行：
#   cmake --build build --target tileset
qt_add_resources(QtUltimaRPGCore "tileset"
    PREFIX "/"
    FILES assets/tileset.png assets/tileset.tsv
)

qt_add_resources(QtUltimaRPGCore "cinematics"
    PREFIX "/"
    FILES assets/cinematics/opening.jpg assets/cinematics/ending.jpg
)

qt_add_resources(QtUltimaRPGCore "party_art"
    PREFIX "/"
    FILES assets/portraits/party.png assets/portraits/equipment.png
          assets/portraits/equipment-ext.png
          assets/portraits/battle-rowan.png assets/portraits/battle-lyra.png
          assets/portraits/battle-seraphina.png assets/portraits/battle-pippa.png
          assets/portraits/battle-ext-rowan.png assets/portraits/battle-ext-lyra.png
          assets/portraits/battle-ext-seraphina.png assets/portraits/battle-ext-pippa.png
)

file(GLOB_RECURSE GAME_DATA_FILES CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" "data/*.json")
qt_add_resources(QtUltimaRPGCore "game_data"
    PREFIX "/"
    FILES ${GAME_DATA_FILES}
)

file(GLOB TILEGEN_SOURCES CONFIGURE_DEPENDS "tools/tilegen/*.cpp")
add_executable(tilegen EXCLUDE_FROM_ALL tools/tilegen.cpp ${TILEGEN_SOURCES})
target_include_directories(tilegen PRIVATE include)
target_link_libraries(tilegen PRIVATE Qt6::Gui)
target_compile_options(tilegen PRIVATE -O2)
add_custom_target(tileset
    COMMAND tilegen "${CMAKE_CURRENT_SOURCE_DIR}/assets"
    COMMENT "Rendering assets/tileset.png"
)

add_executable(QtUltimaRPG src/main.cpp)
target_link_libraries(QtUltimaRPG PRIVATE QtUltimaRPGCore)

if(APPLE)
    set_target_properties(QtUltimaRPG PROPERTIES MACOSX_BUNDLE TRUE)
endif()

enable_testing()
add_subdirectory(UT)
