add_executable(test_offset_db
    test_offset_db.cpp
    ${CMAKE_SOURCE_DIR}/libs/mhr-engine/src/offset_db.cpp
)
target_include_directories(test_offset_db PRIVATE
    ${CMAKE_SOURCE_DIR}/libs/mhr-engine/include
)
target_link_libraries(test_offset_db PRIVATE GTest::gtest_main)

add_executable(test_engine
    test_engine.cpp
    ${CMAKE_SOURCE_DIR}/libs/mhr-engine/src/engine.cpp
    ${CMAKE_SOURCE_DIR}/libs/mhr-engine/src/offset_db.cpp
)
target_include_directories(test_engine PRIVATE
    ${CMAKE_SOURCE_DIR}/libs/mhr-engine/include
)
target_link_libraries(test_engine PRIVATE GTest::gtest_main)

add_executable(test_item_data_provider
    test_item_data_provider.cpp
)
target_include_directories(test_item_data_provider PRIVATE
    ${CMAKE_SOURCE_DIR}/libs/mhr-engine/include
    ${CMAKE_SOURCE_DIR}/mods/item-editor/src
)
target_link_libraries(test_item_data_provider PRIVATE GTest::gtest_main Qt6::Core)

# Register tests with CTest
include(GoogleTest)
gtest_discover_tests(test_offset_db)
gtest_discover_tests(test_engine)
gtest_discover_tests(test_item_data_provider)
