cmake_minimum_required(VERSION 3.18)

project(MOSS-DB
    VERSION 1.0.0
    DESCRIPTION "GPU analytical engine integrated with openGauss"
    LANGUAGES CXX C CUDA
)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(GPU_ARCH "89" CACHE STRING "NVIDIA compute capability, without the sm_ prefix")
set(MOSS_OG_ROOT "/home/chenyunjie/moss-og" CACHE PATH "MOSS/openGauss installation root")
set(MOSS_DATA_DIR "${MOSS_OG_ROOT}/data/ssb+" CACHE PATH "Directory containing MOSS SSB data")

if(NOT GPU_ARCH MATCHES "^[0-9]+$")
    message(FATAL_ERROR "GPU_ARCH must be a numeric compute capability such as 89")
endif()
set(CMAKE_CUDA_ARCHITECTURES "${GPU_ARCH}" CACHE STRING "CUDA architectures to compile")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CUDA_STANDARD 17)
set(CMAKE_CUDA_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

find_package(OpenMP REQUIRED)

set(CJSON_LIBRARY "${CMAKE_SOURCE_DIR}/lib/libcjson.so")
if(NOT EXISTS "${CJSON_LIBRARY}")
    message(FATAL_ERROR "Vendored cJSON shared library not found: ${CJSON_LIBRARY}")
endif()

add_library(cjson SHARED IMPORTED GLOBAL)
set_target_properties(cjson PROPERTIES
    IMPORTED_LOCATION "${CJSON_LIBRARY}"
    INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/external/cjson"
)

add_library(moss_db SHARED src/main_engine.cu)
target_include_directories(moss_db PRIVATE
    "${CMAKE_SOURCE_DIR}/include"
    "${CMAKE_SOURCE_DIR}/external/cjson"
)
target_compile_definitions(moss_db PRIVATE
    "MOSS_DEFAULT_ROOT=\"${MOSS_OG_ROOT}\""
    "MOSS_DEFAULT_DATA_DIR=\"${MOSS_DATA_DIR}\""
)
target_compile_options(moss_db PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-Wall>
    $<$<COMPILE_LANGUAGE:CXX>:-Wextra>
    $<$<COMPILE_LANGUAGE:CXX>:-Wno-unknown-pragmas>
    "$<$<AND:$<COMPILE_LANGUAGE:CUDA>,$<CONFIG:Debug>>:-G>"
)
# OpenMP::OpenMP_CXX applies its compile flags only to CXX sources.
# The CPU operators are included in main_engine.cu, so forward the flags
# explicitly to nvcc's host compiler as well.
separate_arguments(MOSS_OPENMP_HOST_FLAGS NATIVE_COMMAND "${OpenMP_CXX_FLAGS}")
foreach(MOSS_OPENMP_HOST_FLAG IN LISTS MOSS_OPENMP_HOST_FLAGS)
    target_compile_options(moss_db PRIVATE
        "$<$<COMPILE_LANGUAGE:CUDA>:-Xcompiler=${MOSS_OPENMP_HOST_FLAG}>"
    )
endforeach()
target_link_libraries(moss_db PRIVATE cjson OpenMP::OpenMP_CXX)
set_target_properties(moss_db PROPERTIES
    CUDA_SEPARABLE_COMPILATION ON
    CUDA_RESOLVE_DEVICE_SYMBOLS ON
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/bin"
    BUILD_RPATH "${CMAKE_SOURCE_DIR}/lib"
    INSTALL_RPATH "$ORIGIN/../lib"
)

file(MAKE_DIRECTORY "${CMAKE_SOURCE_DIR}/bin")

message(STATUS "MOSS-DB build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "MOSS-DB GPU architecture: sm_${GPU_ARCH}")
message(STATUS "MOSS-DB data directory: ${MOSS_DATA_DIR}")
message(STATUS "MOSS-DB output: ${CMAKE_SOURCE_DIR}/bin/libmoss_db.so")
