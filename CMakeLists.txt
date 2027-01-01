cmake_minimum_required(VERSION 3.10)

project(MusicVisVibeCode VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Static linking for standalone executable (Windows/MinGW)
if(WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -static-libgcc -static-libstdc++ -static")
endif()

# Add source files
file(GLOB_RECURSE SOURCES "src/*.cpp")

# Create executable
add_executable(MusicVisVibeCode ${SOURCES})

# Link libraries
if(WIN32)
    target_link_libraries(MusicVisVibeCode PRIVATE 
        d3d11 
        d3dcompiler 
        dxguid 
        ole32 
        user32 
        mmdevapi 
        dxgi
        gdi32
        gdiplus
    )
endif()

# Bundle the backgrounds and the default gradients.json next to the executable so it can be run
# straight from the build folder. (The app scans for "Backgrounds" relative to its working
# directory and looks for gradients.json next to the exe first.)
if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.26)
    add_custom_command(TARGET MusicVisVibeCode POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different "${CMAKE_CURRENT_SOURCE_DIR}/Backgrounds" "$<TARGET_FILE_DIR:MusicVisVibeCode>/Backgrounds"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/gradients.json" "$<TARGET_FILE_DIR:MusicVisVibeCode>/gradients.json"
        COMMENT "Copying Backgrounds and gradients.json next to the executable")
else()
    add_custom_command(TARGET MusicVisVibeCode POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/Backgrounds" "$<TARGET_FILE_DIR:MusicVisVibeCode>/Backgrounds"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/gradients.json" "$<TARGET_FILE_DIR:MusicVisVibeCode>/gradients.json"
        COMMENT "Copying Backgrounds and gradients.json next to the executable")
endif()
