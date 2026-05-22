qt_add_executable(item-editor
    src/main.cpp
    src/app_controller.cpp
    src/item_data_provider.cpp
    src/item_list_model.cpp
    resources.qrc
)

target_include_directories(item-editor PRIVATE src)

target_link_libraries(item-editor PRIVATE
    mhr-engine
    Qt6::Quick
    Qt6::Widgets
)

# Copy Qt DLLs for running from build directory
if(WIN32)
    set_target_properties(item-editor PROPERTIES
        WIN32_EXECUTABLE $<NOT:$<CONFIG:Debug>>
    )
endif()
