find_program(SLANGC_EXECUTABLE NAMES slangc REQUIRED)
find_program(NODE_EXECUTABLE NAMES node REQUIRED)

set(STROKE_SHADER "${PROJECT_SOURCE_DIR}/../assets/shader/stroke.vs.glsl")
set(STROKE_DATA "${PROJECT_SOURCE_DIR}/../references/sphere-v1/strokes.json")
set(REFERENCE_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/lighting-reference.comp")
set(FIXTURE "${CMAKE_CURRENT_BINARY_DIR}/sphere-lighting.txt")
set(REFERENCE_SPIRV "${CMAKE_CURRENT_BINARY_DIR}/lighting-reference.spv")
set(SLANG_SPIRV "${CMAKE_CURRENT_BINARY_DIR}/lighting-check.spv")
add_custom_command(
    OUTPUT "${REFERENCE_SPIRV}" "${FIXTURE}"
    COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate-lighting-reference.mjs"
        "${STROKE_SHADER}" "${STROKE_DATA}" "${REFERENCE_SOURCE}" "${FIXTURE}"
    COMMAND "${GLSLC_EXECUTABLE}" --target-env=vulkan1.2 "${REFERENCE_SOURCE}" -o "${REFERENCE_SPIRV}"
    DEPENDS generate-lighting-reference.mjs "${STROKE_SHADER}" "${STROKE_DATA}"
    BYPRODUCTS "${REFERENCE_SOURCE}"
    VERBATIM)
add_custom_command(
    OUTPUT "${SLANG_SPIRV}"
    COMMAND "${SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/lighting-check.slang"
        -entry main -target spirv -profile spirv_1_5 -fp-mode precise -o "${SLANG_SPIRV}"
    DEPENDS lighting-check.slang "${PROJECT_SOURCE_DIR}/shaders/lighting.slang"
    VERBATIM)
add_custom_target(PainterlyLightingShaders DEPENDS "${REFERENCE_SPIRV}" "${FIXTURE}" "${SLANG_SPIRV}")

add_executable(PainterlyLightingTests LightingCheck.cpp
    ../Lighting.cpp ../Settings/ParametersController.cpp ../External/VkTemplate/VulkanBuffer.cpp)
target_include_directories(PainterlyLightingTests PRIVATE .. ../External/VkTemplate)
target_compile_definitions(PainterlyLightingTests PRIVATE
    LIGHTING_SLANG_SPIRV="${SLANG_SPIRV}"
    LIGHTING_REFERENCE_SPIRV="${REFERENCE_SPIRV}"
    LIGHTING_FIXTURE="${FIXTURE}")
target_link_libraries(PainterlyLightingTests PRIVATE Vulkan::Vulkan glm::glm Catch2::Catch2WithMain)
add_dependencies(PainterlyLightingTests PainterlyLightingShaders)
