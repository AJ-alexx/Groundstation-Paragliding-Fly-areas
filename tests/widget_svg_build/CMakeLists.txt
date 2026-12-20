cmake_minimum_required(VERSION 3.16)
project(widget_svg_test LANGUAGES C CXX)
get_filename_component(ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)

add_library(idf_common INTERFACE)
link_libraries(idf_common)

function(idf_component_register)
    add_library(widget_svg STATIC "${ROOT}/components/widget_svg/widget_svg.cpp"
                                 "${ROOT}/components/widget_svg/map_png.cpp")
    target_include_directories(widget_svg PUBLIC "${ROOT}/components/widget_svg")
    set(COMPONENT_LIB widget_svg PARENT_SCOPE)
endfunction()

function(target_add_binary_data)
endfunction()

add_subdirectory("${ROOT}/components/widget_svg" widget_svg)
add_executable(widget_svg_test "${ROOT}/tests/widget_svg_test.cpp")
target_link_libraries(widget_svg_test PRIVATE widget_svg)
target_compile_features(widget_svg_test PRIVATE cxx_std_17)
target_compile_options(widget_svg_test PRIVATE -UNDEBUG)
