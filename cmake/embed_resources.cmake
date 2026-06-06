cmake_minimum_required(VERSION 3.20)

# -----------------------------
# Validate required arguments
# -----------------------------
if(NOT DEFINED OUTPUT_FILE)
    message(FATAL_ERROR "OUTPUT_FILE is not set")
endif()

if(NOT DEFINED INPUT_FILES)
    message(FATAL_ERROR "INPUT_FILES is not set")
endif()

message(STATUS "Generating resources file: ${OUTPUT_FILE}")
message(STATUS "Input files: ${INPUT_FILES}")

# Ensure output directory exists
get_filename_component(OUT_DIR ${OUTPUT_FILE} DIRECTORY)
file(MAKE_DIRECTORY ${OUT_DIR})

# -----------------------------
# Start generated file
# -----------------------------
file(WRITE ${OUTPUT_FILE}
"// Auto-generated file. Do not edit.\n"
"#pragma once\n#include \"resources.h\"\n\n"
"namespace resources {\n"
)

# -----------------------------
# Process each input file
# -----------------------------
foreach(FILE_PATH IN LISTS INPUT_FILES)

    message(STATUS "Embedding: ${FILE_PATH}")

    if(NOT EXISTS "${FILE_PATH}")
        message(FATAL_ERROR "Resource file not found: ${FILE_PATH}")
    endif()

    # Read file content
    file(READ "${FILE_PATH}" CONTENT)

    # Extract filename -> symbol name
    get_filename_component(FILENAME "${FILE_PATH}" NAME)
    string(REPLACE "." "_" SYMBOL "${FILENAME}")
    string(REPLACE "-" "_" SYMBOL "${SYMBOL}")

    # Escape backslashes and quotes for C++ string literal
    string(REPLACE "\\" "\\\\" CONTENT "${CONTENT}")
    string(REPLACE "\"" "\\\"" CONTENT "${CONTENT}")

    # Convert newlines into C++ string concatenation form
    string(REPLACE "\n" "\\n\"\n\"" CONTENT "${CONTENT}")

    # Write symbol
    file(APPEND ${OUTPUT_FILE}
        "const char ${SYMBOL}[] =\n"
        "\"${CONTENT}\";\n\n"
    )

endforeach()

# -----------------------------
# Close namespace
# -----------------------------
file(APPEND ${OUTPUT_FILE}
"} // namespace resources\n"
)

message(STATUS "Resource generation complete: ${OUTPUT_FILE}")