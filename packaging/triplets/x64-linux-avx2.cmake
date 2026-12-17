include("${VCPKG_ROOT_DIR}/triplets/x64-linux.cmake")
if(PORT STREQUAL "cpp-yyjson")
    list(APPEND VCPKG_CMAKE_CONFIGURE_OPTIONS -DCPPYYJSON_ENABLE_AVX2=ON)
endif()
