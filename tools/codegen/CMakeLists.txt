add_executable(cpp_yyjson_codegen main.cpp)
add_executable(cpp_yyjson::cpp_yyjson_codegen ALIAS cpp_yyjson_codegen)
target_link_libraries(cpp_yyjson_codegen PRIVATE cpp_yyjson)
set_target_properties(cpp_yyjson_codegen PROPERTIES OUTPUT_NAME cpp-yyjson-codegen)

if(CPPYYJSON_IS_TOPLEVEL_PROJECT)
  install(TARGETS cpp_yyjson_codegen EXPORT cpp_yyjson_Targets
          RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
