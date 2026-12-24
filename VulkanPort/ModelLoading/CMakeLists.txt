include(FetchContent)
FetchContent_Declare(tinyobjloader
    GIT_REPOSITORY https://github.com/tinyobjloader/tinyobjloader.git
    GIT_TAG 2945a967c5303b2c8c14174117c45f3302591150) # v2.0.0rc13

set(TINYOBJLOADER_USE_DOUBLE ON)
FetchContent_MakeAvailable(tinyobjloader)
add_library(PainterlyModelLoading STATIC ObjModel.cpp)
target_include_directories(PainterlyModelLoading PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(PainterlyModelLoading PRIVATE tinyobjloader_double)

if(BUILD_TESTING)
    FetchContent_Declare(Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG 2b60af89e23d28eefc081bc930831ee9d45ea58b) # v3.8.1
    FetchContent_MakeAvailable(Catch2)
    add_executable(PainterlyModelLoadingTests ObjModelTests.cpp)
    target_compile_definitions(PainterlyModelLoadingTests PRIVATE
        OBJ_TEST_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../models")
    target_link_libraries(PainterlyModelLoadingTests PRIVATE PainterlyModelLoading Catch2::Catch2WithMain)
    foreach(model android bunny lamp pool quad sphere teapot watertower)
        add_test(NAME obj-${model} COMMAND PainterlyModelLoadingTests "obj-${model}")
    endforeach()
    add_test(NAME obj-fixtures COMMAND PainterlyModelLoadingTests obj-fixtures)
endif()
