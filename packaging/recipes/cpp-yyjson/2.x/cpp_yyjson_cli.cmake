if(NOT CMAKE_CROSSCOMPILING AND NOT TARGET cpp_yyjson::cpp_yyjson_codegen)
    add_executable(cpp_yyjson::cpp_yyjson_codegen IMPORTED)
    set_target_properties(cpp_yyjson::cpp_yyjson_codegen PROPERTIES
        IMPORTED_LOCATION "${CMAKE_CURRENT_LIST_DIR}/../../bin/cpp-yyjson-codegen${CMAKE_EXECUTABLE_SUFFIX}"
    )
endif()
