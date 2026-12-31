# -----------------------------------------------------------------------------
# IAVisCore: Pure CPU spatial primitives, Camera2D, Morton FlatBvh, SDF Text
# -----------------------------------------------------------------------------
if (IAVis_BUILD_CORE)
    add_library(IAVisCore STATIC
            cpp/spatial.cpp
            cpp/text.cpp
            cpp/scene2d.cpp
    )
    add_library(IAVis::Core ALIAS IAVisCore)

    target_include_directories(IAVisCore PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/hpp"
    )

    target_sources(IAVisCore
            PUBLIC FILE_SET iavis_core_modules TYPE CXX_MODULES
            BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}"
            FILES
                modules/iavis-spatial.cppm
                modules/iavis-text.cppm
                modules/iavis-scene2d.cppm
    )

    set_target_properties(IAVisCore PROPERTIES CXX_SCAN_FOR_MODULES ON)
    target_link_libraries(IAVisCore PUBLIC libauxid)

    if (EMSCRIPTEN)
        # -pthread (or its absence, with AUXID_WASM_THREADS=OFF) comes from the libauxid target.
        target_compile_options(IAVisCore PUBLIC -msimd128)
    endif ()
endif ()

# -----------------------------------------------------------------------------
# IAVisCanvas2D: GPU-driven 2D Canvas renderer over IAGHI (WGSL & GLSL 450)
# -----------------------------------------------------------------------------
if (IAVis_BUILD_CANVAS2D)
    if (NOT TARGET IAVisCore)
        message(FATAL_ERROR "IAVis_BUILD_CANVAS2D requires IAVis_BUILD_CORE=ON")
    endif ()

    add_library(IAVisCanvas2D STATIC
            cpp/canvas2d.cpp
    )
    add_library(IAVis::Canvas2D ALIAS IAVisCanvas2D)

    target_include_directories(IAVisCanvas2D PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/hpp"
    )

    target_sources(IAVisCanvas2D
            PUBLIC FILE_SET iavis_canvas2d_modules TYPE CXX_MODULES
            BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}"
            FILES
                modules/iavis-canvas2d.cppm
    )

    set_target_properties(IAVisCanvas2D PROPERTIES CXX_SCAN_FOR_MODULES ON)
    target_link_libraries(IAVisCanvas2D PUBLIC IAVisCore IAGHI)

    if (EMSCRIPTEN OR IAGHI_BACKEND_WEBGPU)
        target_compile_definitions(IAVisCanvas2D PRIVATE IAVIS_BACKEND_WEBGPU=1)
    endif ()
endif ()

# -----------------------------------------------------------------------------
# IAVis (3D): 3D renderer over IAGHI (GLSL 450 on Vulkan, WGSL on WebGPU, GLSL ES 3.00 on WebGL 2)
# -----------------------------------------------------------------------------
if (IAVis_BUILD_3D)
    set(IAVIS_MODULE_FILES
            modules/iavis.cppm
    )

    add_library(IAVis STATIC
            cpp/context.cpp
            cpp/renderer.cpp
            cpp/scene.cpp
            cpp/shapes.cpp
    )
    add_library(IAVis::IAVis ALIAS IAVis)

    target_sources(IAVis
            PUBLIC FILE_SET iavis_modules TYPE CXX_MODULES
            BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}"
            FILES ${IAVIS_MODULE_FILES}
    )

    set_target_properties(IAVis PROPERTIES CXX_SCAN_FOR_MODULES ON)

    target_link_libraries(IAVis PUBLIC libauxid)
    if (TARGET IAVisCore)
        target_link_libraries(IAVis PUBLIC IAVisCore)
    endif ()
    if (TARGET IAVisCanvas2D)
        target_link_libraries(IAVis PUBLIC IAVisCanvas2D)
    endif ()

    target_link_libraries(IAVis PUBLIC iamath)
    target_link_libraries(IAVis PUBLIC IAGHI)

    if (EMSCRIPTEN AND IAGHI_BACKEND STREQUAL "WEBGL2")
        target_compile_definitions(IAVis PRIVATE IAVIS_BACKEND_WEBGL2=1)
    elseif (EMSCRIPTEN OR IAGHI_BACKEND_WEBGPU)
        target_compile_definitions(IAVis PRIVATE IAVIS_BACKEND_WEBGPU=1)
    endif ()
endif ()

# -----------------------------------------------------------------------------
# IAVisGui: Dear ImGui on top of a 3D scene, with the same three APIs
# -----------------------------------------------------------------------------
if (IAVis_BUILD_GUI)
    add_library(IAVisImGui STATIC
            "${imgui_SOURCE_DIR}/imgui.cpp"
            "${imgui_SOURCE_DIR}/imgui_demo.cpp"
            "${imgui_SOURCE_DIR}/imgui_draw.cpp"
            "${imgui_SOURCE_DIR}/imgui_tables.cpp"
            "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
    )
    target_include_directories(IAVisImGui SYSTEM PUBLIC "${imgui_SOURCE_DIR}")
    # Index 65535 of 16 bits has a meaning of its own in WebGL 2.
    target_compile_definitions(IAVisImGui PUBLIC "ImDrawIdx=unsigned int" IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
    set_target_properties(IAVisImGui PROPERTIES CXX_SCAN_FOR_MODULES OFF)
    if (EMSCRIPTEN)
        # Threads or not, as libauxid, or the linker refuses.
        target_compile_options(IAVisImGui PRIVATE $<$<BOOL:${AUXID_WASM_THREADS}>:-pthread>)
    endif ()

    add_library(IAVisGui STATIC cpp/gui.cpp)
    add_library(IAVis::Gui ALIAS IAVisGui)
    target_sources(IAVisGui
            PUBLIC FILE_SET iavis_gui_modules TYPE CXX_MODULES
            BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}"
            FILES modules/iavis-gui.cppm
    )
    set_target_properties(IAVisGui PROPERTIES CXX_SCAN_FOR_MODULES ON)
    target_link_libraries(IAVisGui PUBLIC IAVis IAVisImGui)
    if (EMSCRIPTEN)
        target_sources(IAVisGui PRIVATE cpp/gui_web.cpp)
        if (IAGHI_BACKEND STREQUAL "WEBGL2")
            target_compile_definitions(IAVisGui PRIVATE IAVIS_BACKEND_WEBGL2=1)
        else ()
            target_compile_definitions(IAVisGui PRIVATE IAVIS_BACKEND_WEBGPU=1)
        endif ()
    endif ()
endif ()

# The C API as a shared library, with everything inside. Programs of any C or C++ compiler can use it.
if(IAVis_BUILD_SHARED_C AND TARGET IAVis AND TARGET IAVisCanvas2D AND NOT EMSCRIPTEN)
    set(header "${CMAKE_CURRENT_LIST_DIR}/../include/iavis/iavis.h")
    file(STRINGS "${header}" version_lines REGEX "#define IAVIS_VERSION_(MAJOR|MINOR|PATCH) [0-9]+")
    string(REGEX MATCHALL "[0-9]+" version "${version_lines}")
    list(JOIN version "." version)

    auxid_add_c_library(iavis_shared
        NAME iavis
        PREFIX iavis_
        VERSION ${version}
        SOURCES cpp/iavis_c.cpp
        INCLUDE_DIR "${CMAKE_CURRENT_LIST_DIR}/../include"
        HEADERS iavis/iavis.h iavis/iavis.hpp
        LINK IAVis IAVisCanvas2D IAVisCore IAGHI iamath libauxid
    )
endif()
