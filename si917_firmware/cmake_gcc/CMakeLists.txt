# Define minimal required version of CMake.

cmake_minimum_required(VERSION "3.25")

project(
    sl_si91x_ncp
    VERSION 1.0
    LANGUAGES C CXX ASM
)

# Include generated Silicon Labs project
include(sl_si91x_ncp.cmake)

target_compile_definitions(slc PUBLIC
    SL_SI91X_OPTIMIZED_SDIO
    SLI_SI91X_EMPTY_PROJECT=1
)

# Application sources maintained in Git
add_executable(sl_si91x_ncp
    ../serial_api/serial_api.c
    ../serial_api/cmd_handlers.c
    ../serial_api/circular_queue.c
    ../sdio.c
    ../wifi.c
    ../sl_speed_optimized_memcpy_memset.c
)

target_include_directories(sl_si91x_ncp PUBLIC
    ../serial_api
)

target_compile_definitions(sl_si91x_ncp PUBLIC
)

target_compile_options(sl_si91x_ncp PUBLIC
    $<$<COMPILE_LANGUAGE:C>:-Wno-error=unused-variable>
    $<$<COMPILE_LANGUAGE:CXX>:-Wno-error=unused-variable>
    $<$<COMPILE_LANGUAGE:C>:-Wno-error=unused-function>
    $<$<COMPILE_LANGUAGE:CXX>:-Wno-error=unused-function>
    $<$<COMPILE_LANGUAGE:C>:-Wno-error=format>
    $<$<COMPILE_LANGUAGE:CXX>:-Wno-error=format>
    $<$<COMPILE_LANGUAGE:C>:-Wno-error=array-bounds>
    $<$<COMPILE_LANGUAGE:CXX>:-Wno-error=array-bounds>
    $<$<COMPILE_LANGUAGE:C>:-Wno-error=empty-body>
    $<$<COMPILE_LANGUAGE:CXX>:-Wno-error=empty-body>
    $<$<COMPILE_LANGUAGE:C>:-Wno-error=pointer-sign>
    $<$<COMPILE_LANGUAGE:CXX>:-Wno-error=pointer-sign>
)

target_link_options(sl_si91x_ncp PUBLIC
    -Wl,--wrap=memcpy
    -Wl,--wrap=memset
)

target_link_libraries(sl_si91x_ncp PRIVATE
    slc
)

include(sl_si91x_ncp_project.cmake OPTIONAL RESULT_VARIABLE managed_project)

if(managed_project)
    message(STATUS "Using managed project content from ${managed_project}")
endif()

set_target_properties(sl_si91x_ncp PROPERTIES
    LINKER_LANGUAGE C
)

add_custom_command(TARGET sl_si91x_ncp POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} ${OBJCOPY_SREC_CMD}
        "$<TARGET_FILE:sl_si91x_ncp>"
        "$<TARGET_FILE_DIR:sl_si91x_ncp>/$<TARGET_FILE_BASE_NAME:sl_si91x_ncp>.s37"

    COMMAND ${CMAKE_OBJCOPY} ${OBJCOPY_IHEX_CMD}
        "$<TARGET_FILE:sl_si91x_ncp>"
        "$<TARGET_FILE_DIR:sl_si91x_ncp>/$<TARGET_FILE_BASE_NAME:sl_si91x_ncp>.hex"

    COMMAND ${CMAKE_OBJCOPY} ${OBJCOPY_BIN_CMD}
        "$<TARGET_FILE:sl_si91x_ncp>"
        "$<TARGET_FILE_DIR:sl_si91x_ncp>/$<TARGET_FILE_BASE_NAME:sl_si91x_ncp>.bin"
)

if(post_build_command)
    add_custom_command(TARGET sl_si91x_ncp POST_BUILD
        WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}/..
        COMMAND ${post_build_command}
    )
endif()
