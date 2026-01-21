# ----------------------------------------------
# 1. Basic lines and project definition
# ----------------------------------------------
cmake_minimum_required(VERSION 3.16)
project(MyGame C)

# Activating the standard C language
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED True)
set(CMAKE_POSITION_INDEPENDENT_CODE ON) 

# ----------------------------------------------
# 2. Library Research Section
# ----------------------------------------------

# Setting the main search paths for Homebrew (to ensure SDL2 detection on macOS).

set(CMAKE_PREFIX_PATH 
    "/usr/local/opt/sdl2"
    "/usr/local/opt/sdl2_image"
    "/usr/local/opt/sdl2_mixer"
    "/usr/local/opt/sdl2_ttf"
    ${CMAKE_PREFIX_PATH}
)

# Searching for SDL2 and its required extensions
find_package(SDL2 REQUIRED COMPONENTS SDL2main)
find_package(SDL2_image REQUIRED) 
find_package(SDL2_mixer REQUIRED)
find_package(SDL2_ttf REQUIRED)

# Search for other libraries
find_package(OpenGL REQUIRED)
find_package(Freetype REQUIRED)

# ----------------------------------------------
# 3. Identify the source files and the name of the executable file
# ----------------------------------------------

set(SOURCE_FILES
    src/sdl2-demo.c 
    # src/glad.c 
)

# Create the executable file as a macOS bundle (MACOSX_BUNDLE)
if (APPLE)
    add_executable(my_game MACOSX_BUNDLE ${SOURCE_FILES})
else()
    add_executable(my_game ${SOURCE_FILES})
endif()

# ----------------------------------------------
# 4. Include header file paths (Includes)
# ----------------------------------------------

target_include_directories(my_game PUBLIC
    ${PROJECT_SOURCE_DIR}/include 
    /usr/local/include          
    /usr/local/opt/glm/include  
)

# ----------------------------------------------
# 5. Linking libraries to the executable file
# ----------------------------------------------

target_link_libraries(my_game PRIVATE
    # SDL2 is linked here as a framework on macOS to ensure proper operation within the package
    SDL2::SDL2
    SDL2::SDL2main
    SDL2_image::SDL2_image
    SDL2_mixer::SDL2_mixer
    SDL2_ttf::SDL2_ttf
    
    # Link to the discovered Freetype
    ${FREETYPE_LIBRARIES}   
)

if (APPLE)
    # Linking Frameworks to the Operating System
    target_link_libraries(my_game PRIVATE "-framework OpenGL")
    
    # RPATH settings and Compile Options
    target_link_options(my_game PUBLIC
        "-Wl,-rpath,/usr/local/opt/sdl2/lib"
    )
    target_compile_options(my_game PUBLIC "-Wno-deprecated-declarations")
endif()