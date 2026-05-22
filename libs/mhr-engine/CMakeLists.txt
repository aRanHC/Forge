add_library(mhr-engine STATIC
    src/offset_db.cpp
    src/engine.cpp
)

target_include_directories(mhr-engine
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_features(mhr-engine PUBLIC cxx_std_20)

# Windows-specific: link against kernel32 for process memory APIs
if(WIN32)
    target_link_libraries(mhr-engine PUBLIC kernel32)
endif()
