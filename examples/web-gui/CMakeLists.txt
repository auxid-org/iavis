# The page loads iavis-webgpu-gui.mjs, or iavis-webgl2-gui.mjs in a browser without WebGPU. Each is a build of its own, with
# IAGHI_BACKEND, so copy the .mjs and .wasm of the one next to the other to have both.
if (IAGHI_BACKEND STREQUAL "WEBGL2")
    set(GUI_TARGET iavis-webgl2-gui)
else ()
    set(GUI_TARGET iavis-webgpu-gui)
endif ()

add_executable(${GUI_TARGET} cpp/main.cpp)
if (IAGHI_BACKEND STREQUAL "WEBGL2")
    target_compile_definitions(${GUI_TARGET} PRIVATE EXAMPLE_USES_WEBGL2=1)
endif ()
set_target_properties(${GUI_TARGET} PROPERTIES CXX_SCAN_FOR_MODULES ON SUFFIX ".mjs")
target_link_libraries(${GUI_TARGET} PRIVATE IAVis::Gui iamath)
target_link_options(${GUI_TARGET} PRIVATE
    -sMODULARIZE=1
    -sEXPORT_ES6=1
    -sEXPORT_NAME=createGuiExample
    -sALLOW_MEMORY_GROWTH=1
    -sNO_EXIT_RUNTIME=1
    -sENVIRONMENT=web,worker
    "-sEXPORTED_FUNCTIONS=_main,_malloc,_free"
    "-sEXPORTED_RUNTIME_METHODS=stringToUTF8,lengthBytesUTF8,UTF8ToString"
)

add_custom_target(${GUI_TARGET}-page ALL
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/index.html" "$<TARGET_FILE_DIR:${GUI_TARGET}>/iavis-gui.html"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${PROJECT_SOURCE_DIR}/web/iavis-canvas/index.js" "$<TARGET_FILE_DIR:${GUI_TARGET}>/iavis-canvas.js"
    COMMENT "Copying iavis-gui.html and iavis-canvas.js"
)
add_dependencies(${GUI_TARGET}-page ${GUI_TARGET})
