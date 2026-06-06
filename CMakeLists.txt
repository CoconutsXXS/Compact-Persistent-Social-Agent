cmake_minimum_required(VERSION 3.20)
project(Prototype LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

option(PROTOTYPE_ENABLE_METAL "Enable Metal backend on Apple" ON)
option(PROTOTYPE_ENABLE_WEBVIEW "Build with wxWidgets webview support" ON)

# --- header-only dependency ---
FetchContent_Declare(
  nlohmann_json
  GIT_REPOSITORY https://github.com/nlohmann/json.git
  GIT_TAG v3.11.3
)
FetchContent_MakeAvailable(nlohmann_json)

FetchContent_Declare(
  llama_cpp
  GIT_REPOSITORY https://github.com/ggml-org/llama.cpp
  GIT_TAG b9543
)
FetchContent_MakeAvailable(llama_cpp)

# --- wxWidgets ---
set(WX_COMPONENTS core base richtext)
if(PROTOTYPE_ENABLE_WEBVIEW)
  list(APPEND WX_COMPONENTS webview)
endif()

find_package(wxWidgets REQUIRED COMPONENTS ${WX_COMPONENTS})

# Prefer modern imported targets when your wxWidgets package provides them.
# If not, fall back to the classic variables.
# target_link_libraries(... PRIVATE wxWidgets::wxWidgets)  # if available

# --- llama.cpp ---
set(LLAMA_BUILD_COMMON OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_SERVER OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_APP OFF CACHE BOOL "" FORCE)

if(APPLE)
  set(GGML_METAL ${PROTOTYPE_ENABLE_METAL} CACHE BOOL "" FORCE)
endif()

# --- assets ---
set(GENERATED_CPP ${CMAKE_BINARY_DIR}/generated/resources.cpp)
set(ASSETS
  ${CMAKE_SOURCE_DIR}/frontend/chat.html
  ${CMAKE_SOURCE_DIR}/frontend/style.css
  ${CMAKE_SOURCE_DIR}/frontend/chat.js
)

string(JOIN ";" ASSET_LIST ${ASSETS})
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/generated)

add_custom_command(
  OUTPUT ${GENERATED_CPP}
  COMMAND ${CMAKE_COMMAND}
    -DOUTPUT_FILE=${GENERATED_CPP}
    "-DINPUT_FILES=${ASSET_LIST}"
    -P ${CMAKE_SOURCE_DIR}/cmake/embed_resources.cmake
  DEPENDS ${ASSETS}
  VERBATIM
)

add_custom_target(generate_resources DEPENDS ${GENERATED_CPP})

add_executable(${PROJECT_NAME}
  src/main.cpp
  src/inference.cpp
  ${GENERATED_CPP}
)

add_dependencies(${PROJECT_NAME} generate_resources)

target_link_libraries(${PROJECT_NAME} PRIVATE
  llama
  nlohmann_json::nlohmann_json
  ${wxWidgets_LIBRARIES}
)

target_link_libraries(${PROJECT_NAME} PRIVATE llama)

target_include_directories(${PROJECT_NAME} PRIVATE
  ${CMAKE_SOURCE_DIR}/include
  ${wxWidgets_INCLUDE_DIRS}
)

target_compile_definitions(${PROJECT_NAME} PRIVATE
  ${wxWidgets_DEFINITIONS}
)

if(APPLE)
  set_target_properties(${PROJECT_NAME} PROPERTIES
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_NAME "Prototype"
    MACOSX_BUNDLE_GUI_IDENTIFIER "fr.coconutsxxs.prototype"
    MACOSX_BUNDLE_BUNDLE_VERSION "0.0.1"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "0.0"
  )

  set_source_files_properties(${ASSETS}
    PROPERTIES MACOSX_PACKAGE_LOCATION "Resources"
  )
endif()