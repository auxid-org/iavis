set(IAVIS_TEST_SOURCES
    "cpp/main.cpp"
    "cpp/iavis-spatial_test.cpp"
    "cpp/iavis-text_test.cpp"
    "cpp/iavis-scene2d_test.cpp"
)

add_executable(IAVisTestSuite ${IAVIS_TEST_SOURCES})
target_link_libraries(IAVisTestSuite PRIVATE libauxid libauxid-test IAVisCore)
set_target_properties(IAVisTestSuite PROPERTIES CXX_SCAN_FOR_MODULES ON)

add_test(NAME IAVisTestSuite COMMAND IAVisTestSuite)

if (IAVis_BUILD_3D AND NOT IAGHI_BACKEND_WEBGPU)
    add_executable(IAVisPictureTests cpp/picture_tests.cpp)
    target_link_libraries(IAVisPictureTests PRIVATE libauxid libauxid-test iamath IAVis)
    set_target_properties(IAVisPictureTests PROPERTIES CXX_SCAN_FOR_MODULES ON)
    add_test(NAME IAVisPictureTests COMMAND IAVisPictureTests)
    set_tests_properties(IAVisPictureTests PROPERTIES
        SKIP_RETURN_CODE 77
        # What the validation layer says is a mistake, also if the picture is right.
        FAIL_REGULAR_EXPRESSION "\\[Validation\\];validation layer .* not found")
endif ()

if (TARGET IAVisCanvas2D AND NOT IAGHI_BACKEND_WEBGPU)
    add_executable(IAVisCanvas2DTests cpp/canvas2d_tests.cpp)
    target_link_libraries(IAVisCanvas2DTests PRIVATE libauxid libauxid-test IAVisCanvas2D)
    set_target_properties(IAVisCanvas2DTests PROPERTIES CXX_SCAN_FOR_MODULES ON)
    add_test(NAME IAVisCanvas2DTests COMMAND IAVisCanvas2DTests)
    set_tests_properties(IAVisCanvas2DTests PROPERTIES
        SKIP_RETURN_CODE 77
        # What the validation layer says is a mistake, also if the picture is right.
        FAIL_REGULAR_EXPRESSION "\\[Validation\\];validation layer .* not found")
endif ()

if (TARGET IAVisGui AND NOT IAGHI_BACKEND_WEBGPU)
    add_executable(IAVisGuiTests cpp/gui_tests.cpp)
    target_link_libraries(IAVisGuiTests PRIVATE libauxid libauxid-test iamath IAVisGui)
    set_target_properties(IAVisGuiTests PROPERTIES CXX_SCAN_FOR_MODULES ON)
    add_test(NAME IAVisGuiTests COMMAND IAVisGuiTests)
    set_tests_properties(IAVisGuiTests PROPERTIES
        SKIP_RETURN_CODE 77
        # What the validation layer says is a mistake, also if the picture is right.
        FAIL_REGULAR_EXPRESSION "\\[Validation\\];validation layer .* not found")
endif ()

# The C API and its wrapper against the shared library. tests/consumer does it with other compilers.
if(TARGET iavis_shared)
    add_executable(CApi "c/c_api.c")
    set_target_properties(CApi PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    add_executable(CppWrapper "c/wrapper.cpp")
    foreach(program IN ITEMS CApi CppWrapper)
        target_link_libraries(${program} PRIVATE iavis_shared)
        target_compile_options(${program} PRIVATE -Wall -Wextra -pedantic -Werror)
        if(WIN32)
            add_custom_command(TARGET ${program} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_RUNTIME_DLLS:${program}> $<TARGET_FILE_DIR:${program}>
                COMMAND_EXPAND_LISTS)
        endif()
        add_test(NAME ${program} COMMAND ${program})
        set_tests_properties(${program} PROPERTIES SKIP_RETURN_CODE 77)
    endforeach()
    if(CMAKE_NM AND NOT WIN32)
        add_test(NAME CApiExports COMMAND ${CMAKE_COMMAND}
            "-DNM=${CMAKE_NM}" "-DLIBRARY=$<TARGET_FILE:iavis_shared>" "-DDYNAMIC=$<$<PLATFORM_ID:Linux>:-D>"
            "-DHEADER=${CMAKE_CURRENT_LIST_DIR}/../include/iavis/iavis.h" -P "${CMAKE_CURRENT_LIST_DIR}/c/exports.cmake")
    endif()
endif()
