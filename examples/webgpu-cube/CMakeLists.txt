# The page loads iavis-webgpu-cube.mjs, or iavis-webgl2-cube.mjs in a browser without WebGPU. Each is a build of its own,
# with IAGHI_BACKEND, so copy the .mjs and .wasm of the one next to the other to have both.
if (IAGHI_BACKEND STREQUAL "WEBGL2")
    set(CUBE_TARGET iavis-webgl2-cube)
else ()
    set(CUBE_TARGET iavis-webgpu-cube)
endif ()

add_executable(${CUBE_TARGET}
    cpp/main.cpp
)

if (IAGHI_BACKEND STREQUAL "WEBGL2")
    target_compile_definitions(${CUBE_TARGET} PRIVATE CUBE_USES_WEBGL2=1)
endif ()

set_target_properties(${CUBE_TARGET} PROPERTIES
    CXX_SCAN_FOR_MODULES ON
    SUFFIX ".mjs"
)

target_link_libraries(${CUBE_TARGET} PRIVATE IAVis iamath)

target_link_options(${CUBE_TARGET} PRIVATE
    -sMODULARIZE=1
    -sEXPORT_ES6=1
    -sEXPORT_NAME=createCubeSample
    -sALLOW_MEMORY_GROWTH=1
    -sNO_EXIT_RUNTIME=1
    -sENVIRONMENT=web,worker
    "-sEXPORTED_FUNCTIONS=_main,_malloc,_free"
)

# Copy the page and the JS helpers on every build (a POST_BUILD step would miss edits that don't
# relink the WASM).
add_custom_target(${CUBE_TARGET}-page ALL
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/index.html"
        "$<TARGET_FILE_DIR:${CUBE_TARGET}>/iavis-webgpu-cube.html"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${PROJECT_SOURCE_DIR}/web/iavis-canvas/index.js"
        "$<TARGET_FILE_DIR:${CUBE_TARGET}>/iavis-canvas.js"
    COMMENT "Copying iavis-webgpu-cube.html and iavis-canvas.js"
)
add_dependencies(${CUBE_TARGET}-page ${CUBE_TARGET})
