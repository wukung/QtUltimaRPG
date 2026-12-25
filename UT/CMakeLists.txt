find_package(Qt6 REQUIRED COMPONENTS Test)

macro(add_qt_test test_name source_file)
    add_executable(${test_name} ${source_file})
    target_link_libraries(${test_name} PRIVATE Qt6::Test QtUltimaRPGCore)
    target_include_directories(${test_name} PRIVATE ../include)
    add_test(NAME ${test_name} COMMAND ${test_name})
endmacro()

add_qt_test(tst_tileatlas tst_tileatlas.cpp)
add_qt_test(tst_worlddata tst_worlddata.cpp)
add_qt_test(tst_gameengine tst_gameengine.cpp)
add_qt_test(tst_mainwindow tst_mainwindow.cpp)
add_qt_test(tst_mapviewport tst_mapviewport.cpp)
