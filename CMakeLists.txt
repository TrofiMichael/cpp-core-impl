cmake_minimum_required(VERSION 3.14)

project(cpp-core-impl)

set(CMAKE_CXX_STANDARD 23)

function(add_if_exists name)
    if (EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${name})
        add_subdirectory(${name})
    endif ()
endfunction()

add_if_exists(cowstring)
add_if_exists(matrix)
add_if_exists(deque)
add_if_exists(list_stackallocator)
add_if_exists(unordered_map)
add_if_exists(shared_ptr)
add_if_exists(tuple)
add_if_exists(function)
add_if_exists(variant)
