# per-target includes enforce module boundaries

# standard c++ only
file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS core/*.cpp core/*.h)
add_library(wakesim_core STATIC ${CORE_SOURCES})
target_include_directories(wakesim_core PUBLIC core)
wakesim_warnings(wakesim_core)

add_library(wakesim_sim_api INTERFACE)
target_include_directories(wakesim_sim_api INTERFACE sim)

file(GLOB SIM_GL_SOURCES CONFIGURE_DEPENDS sim/gl/*.cpp sim/gl/*.h)
if(SIM_GL_SOURCES)
    add_library(wakesim_sim_gl STATIC ${SIM_GL_SOURCES})
    target_include_directories(wakesim_sim_gl PUBLIC sim/gl)
    target_link_libraries(wakesim_sim_gl PUBLIC wakesim_sim_api PRIVATE glad)
    file(GLOB SIM_GL_SHADERS CONFIGURE_DEPENDS sim/gl/shaders/*.glsl sim/gl/shaders/*.comp)
    wakesim_embed(wakesim_sim_gl ${SIM_GL_SHADERS})
    target_compile_definitions(wakesim_sim_gl PRIVATE ${WAKESIM_DEV_DEFINE})
    wakesim_warnings(wakesim_sim_gl)
endif()

if(WAKESIM_CUDA AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/sim/cuda/CudaSolver.cu)
    add_library(wakesim_sim_cuda STATIC sim/cuda/CudaSolver.cu sim/cuda/CudaSolver.h sim/cuda/kernels.cuh)
    target_include_directories(wakesim_sim_cuda PUBLIC sim/cuda)
    target_link_libraries(wakesim_sim_cuda PUBLIC wakesim_sim_api PRIVATE glad CUDA::cudart_static)
    # fast math for cuda only
    target_compile_options(wakesim_sim_cuda PRIVATE $<$<COMPILE_LANGUAGE:CUDA>:--use_fast_math -Xcompiler=/utf-8>)
    wakesim_warnings(wakesim_sim_cuda)
    set(WAKESIM_HAVE_CUDA ON PARENT_SCOPE)
    set(WAKESIM_HAVE_CUDA ON)
endif()

add_library(wakesim_render STATIC render/FieldRenderer.cpp render/FieldRenderer.h)
target_include_directories(wakesim_render PUBLIC render)
target_link_libraries(wakesim_render PUBLIC wakesim_sim_api PRIVATE glad)
wakesim_embed(wakesim_render render/shaders/fullscreen.vert render/shaders/field.frag)
wakesim_warnings(wakesim_render)

file(GLOB UI_SOURCES CONFIGURE_DEPENDS ui/*.cpp ui/*.h)
add_library(wakesim_ui STATIC ${UI_SOURCES})
target_include_directories(wakesim_ui PUBLIC ui)
target_link_libraries(wakesim_ui PUBLIC wakesim_core imgui)
wakesim_embed(wakesim_ui ${PROJECT_SOURCE_DIR}/assets/Inter-Regular.ttf ${PROJECT_SOURCE_DIR}/assets/Inter-SemiBold.ttf)
wakesim_warnings(wakesim_ui)

file(GLOB SHELL_SOURCES CONFIGURE_DEPENDS shell/*.cpp shell/*.h)
add_executable(wakesim WIN32 ${SHELL_SOURCES})
# no second manifest
target_sources(wakesim PRIVATE ${PROJECT_SOURCE_DIR}/assets/wakesim.rc)
set_source_files_properties(${PROJECT_SOURCE_DIR}/assets/wakesim.rc PROPERTIES
    OBJECT_DEPENDS "${PROJECT_SOURCE_DIR}/assets/wakesim.ico;${PROJECT_SOURCE_DIR}/assets/wakesim.manifest")
target_link_options(wakesim PRIVATE /MANIFEST:NO)
target_link_libraries(wakesim PRIVATE wakesim_core wakesim_sim_api wakesim_render wakesim_ui imgui_backends glad glfw)
if(TARGET wakesim_sim_gl)
    target_link_libraries(wakesim PRIVATE wakesim_sim_gl)
endif()
if(WAKESIM_HAVE_CUDA)
    target_link_libraries(wakesim PRIVATE wakesim_sim_cuda)
    target_compile_definitions(wakesim PRIVATE WAKESIM_HAVE_CUDA=1)
endif()
target_compile_definitions(wakesim PRIVATE ${WAKESIM_DEV_DEFINE})
wakesim_warnings(wakesim)
