# What the parts' CMakeLists.txt share.
function(ogc_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX /permissive- /EHsc /utf-8)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
endfunction()

# ogc_add_program(NAME SOURCE LIBRARY)
function(ogc_add_program name source library)
    add_executable(${name} ${source})
    target_link_libraries(${name} PRIVATE ${library})
    if(WIN32)  # paths in any script
        target_sources(${name} PRIVATE "${CMAKE_SOURCE_DIR}/cmake/utf8.manifest")
    endif()
endfunction()

# ogc_add_test(NAME SOURCE LIBRARY)
function(ogc_add_test name source library)
    add_executable(${name} ${source})
    target_link_libraries(${name} PRIVATE ${library})
    add_test(NAME ${name} COMMAND ${name})
endfunction()
