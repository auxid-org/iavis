# The pictures of ../cpp, drawn with WebGL 2. Each page has everything inside, so that a browser can open it without a
# server. run.py does, and reads the result.
find_package(Python3 COMPONENTS Interpreter)

function (iavis_add_webgl2_test NAME SOURCE)
    add_executable(${NAME} ${SOURCE})
    set_target_properties(${NAME} PROPERTIES CXX_SCAN_FOR_MODULES ON SUFFIX ".html")
    target_link_libraries(${NAME} PRIVATE libauxid libauxid-test iamath ${ARGN})
    target_link_options(${NAME} PRIVATE
        -sSINGLE_FILE=1 -sEXIT_RUNTIME=1 "--pre-js=${CMAKE_CURRENT_SOURCE_DIR}/page.js"
        -sALLOW_MEMORY_GROWTH=1 -sENVIRONMENT=web
    )
    if (Python3_FOUND)
        add_test(NAME ${NAME}
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/run.py" "$<TARGET_FILE:${NAME}>")
    endif ()
endfunction ()

iavis_add_webgl2_test(IAVisWebGL2PictureTests ../cpp/picture_tests.cpp IAVis)
if (TARGET IAVisGui)
    iavis_add_webgl2_test(IAVisWebGL2GuiTests ../cpp/gui_tests.cpp IAVisGui)
endif ()

# The pointer, the keys and the clipboard, in the example.
find_program(IAVIS_NODE NAMES node)
if (TARGET IAVisGui AND IAVis_BUILD_EXAMPLES AND IAVIS_NODE)
    add_test(NAME IAVisWebGuiInputTests
        COMMAND "${IAVIS_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/gui_input.mjs" "$<TARGET_FILE_DIR:iavis-webgl2-gui>")
endif ()
