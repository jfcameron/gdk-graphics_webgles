# © Joseph Cameron - MIT License

project(wide_view_demo)

add_executable(wide_view_demo
    ${CMAKE_CURRENT_SOURCE_DIR}/main.cpp)

target_link_libraries(wide_view_demo PRIVATE gdkgraphics_webgles gdkwindowing_glfw gdktiming)

target_compile_features(wide_view_demo PRIVATE cxx_std_20)
