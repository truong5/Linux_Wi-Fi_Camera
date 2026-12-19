# Define minimal required version of CMake.
cmake_minimum_required(VERSION "3.25")

# Project definition
project(
	si91x_ncp
	VERSION 1.0
	LANGUAGES C CXX ASM
)

# Include the definition of the slc_si91x_ncp target,
# which contains the content of the SLC project
include(si91x_ncp.cmake)

target_compile_definitions(slc PUBLIC
    SL_SI91X_OPTIMIZED_SDIO
)

add_executable(si91x_ncp
    # Add additional sources here
    ../serial_api/serial_api.c
    ../serial_api/cmd_handlers.c
    ../serial_api/circular_queue.c
    ../sdio.c
    ../wifi.c
    ../sl_speed_optimized_memcpy_memset.c
)

target_include_directories(si91x_ncp PUBLIC
    # Add additional include paths here
    ../serial_api
)

target_compile_definitions(si91x_ncp PUBLIC
    # SL_SI91X_FW_FALLBACK    # Add additional macros here
)

target_compile_options(si91x_ncp PUBLIC
    # Keep unused variable diagnostics as warnings for application sources.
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

target_link_options(si91x_ncp PUBLIC
    # Set additional linker flags here
    -Wl,--wrap=memcpy
    -Wl,--wrap=memset
)

# Link with the content defined in the SLC project
target_link_libraries(si91x_ncp PRIVATE
    slc
)

# Include managed project content if available
include(si91x_ncp_project.cmake OPTIONAL RESULT_VARIABLE managed_project)
if(managed_project)
    message(STATUS "Using managed project content from ${managed_project}")
endif()

# Force the gcc linker command
set_target_properties(si91x_ncp PROPERTIES LINKER_LANGUAGE C)

# Create .bin, .hex and .s37 artifacts after building the project
add_custom_command(TARGET si91x_ncp
    POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} ${OBJCOPY_SREC_CMD} "$<TARGET_FILE:si91x_ncp>" "$<TARGET_FILE_DIR:si91x_ncp>/$<TARGET_FILE_BASE_NAME:si91x_ncp>.s37"
    COMMAND ${CMAKE_OBJCOPY} ${OBJCOPY_IHEX_CMD} "$<TARGET_FILE:si91x_ncp>" "$<TARGET_FILE_DIR:si91x_ncp>/$<TARGET_FILE_BASE_NAME:si91x_ncp>.hex"
    COMMAND ${CMAKE_OBJCOPY} ${OBJCOPY_BIN_CMD}  "$<TARGET_FILE:si91x_ncp>" "$<TARGET_FILE_DIR:si91x_ncp>/$<TARGET_FILE_BASE_NAME:si91x_ncp>.bin" 
)

# Run post-build pipeline to perform additional post-processing
if(post_build_command)
add_custom_command(TARGET si91x_ncp
    POST_BUILD
    WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}/..
    COMMAND ${post_build_command}
)
endif()