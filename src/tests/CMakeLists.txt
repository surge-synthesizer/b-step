juce_add_console_app(bstep-tests PRODUCT_NAME "bstep-tests")

target_sources(bstep-tests PRIVATE
    editor.cpp
    hosting.cpp
    main.cpp
    paths.cpp
    plugin.cpp
    saving.cpp
    standalone.cpp
    ${BSTEP_SOURCES}
)

target_include_directories(bstep-tests PRIVATE
    ${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(bstep-tests PRIVATE
    $<TARGET_PROPERTY:B-Step,COMPILE_DEFINITIONS>
    JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=0
)

target_link_libraries(bstep-tests PRIVATE
    catch2
    bstep-deps
    clap_juce_extensions
)

if(MSVC)
    target_compile_options(bstep-tests PRIVATE /W2)
endif()
