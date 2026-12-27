# The pictures of ../cpp/picture_tests.cpp, drawn with WebGL 2. One page has everything inside, so that a browser can open
# it without a server. run.py does, and reads the result.
add_executable(IAVisWebGL2PictureTests ../cpp/picture_tests.cpp)
set_target_properties(IAVisWebGL2PictureTests PROPERTIES CXX_SCAN_FOR_MODULES ON SUFFIX ".html")
target_link_libraries(IAVisWebGL2PictureTests PRIVATE libauxid libauxid-test iamath IAVis)
target_link_options(IAVisWebGL2PictureTests PRIVATE
    -sSINGLE_FILE=1 -sEXIT_RUNTIME=1 "--pre-js=${CMAKE_CURRENT_SOURCE_DIR}/page.js"
    -sALLOW_MEMORY_GROWTH=1 -sENVIRONMENT=web
)

find_package(Python3 COMPONENTS Interpreter)
if (Python3_FOUND)
    add_test(NAME IAVisWebGL2PictureTests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/run.py" "$<TARGET_FILE:IAVisWebGL2PictureTests>")
endif ()
