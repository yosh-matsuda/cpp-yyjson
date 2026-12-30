cmake_minimum_required(VERSION 3.16)

#
# COMPILER/LINKER FLAGS
#
# e.g. -DCMAKE_CXX_STANDARD=26 -DCMAKE_CXX_FLAGS=-freflection for the C++26 reflection backend
if(NOT DEFINED CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 20)
endif()
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(ENV{CMAKE_EXPORT_COMPILE_COMMANDS} ON)

if(NOT MSVC)
  # Warnings
  set(CMAKE_CXX_FLAGS
      "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wcast-align -Wcast-qual -Wdelete-non-virtual-dtor -Wold-style-cast -Woverloaded-virtual -Wpointer-arith -Wfloat-equal -Winit-self -Wredundant-decls -Wsign-promo -Wswitch-default -Wswitch-enum -Wvariadic-macros -Wwrite-strings -Wno-unknown-pragmas"
  )

  if("${CMAKE_CXX_COMPILER_ID}" MATCHES "Clang")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wshadow")
  elseif("${CMAKE_CXX_COMPILER_ID}" MATCHES "GNU")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wshadow=local -Wno-pragmas")
  endif()
else() # MSVC including clang-cl
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /W4 /utf-8")
endif()

# O3 optimization
if(NOT MSVC)
  string(REPLACE "-O2" "-O3" CMAKE_CXX_FLAGS_RELWITHDEBINFO
                 ${CMAKE_CXX_FLAGS_RELWITHDEBINFO})
  string(REPLACE "-O2" "-O3" CMAKE_CXX_FLAGS_RELEASE ${CMAKE_CXX_FLAGS_RELEASE})
endif()

# GTest
find_package(GTest REQUIRED)
include_directories(${GTEST_INCLUDE_DIRS})

include(GoogleTest)
set(discovery_options DISCOVERY_MODE PRE_TEST DISCOVERY_TIMEOUT 60)

set(backend_sources
  test_dom_write.cpp
  test_dom_read.cpp
  test_dom_structs.cpp
  test_direct_writer.cpp
  test_direct_reader.cpp
  test_direct_reader_ranges.cpp
  test_direct_reader_alternatives.cpp
  test_direct_reader_records.cpp
  test_recorded_reader.cpp
  test_range_dispatch.cpp
  test_json_view.cpp
  test_skipped_numbers.cpp
  test_derived_ranges.cpp
  test_error_path.cpp
  test_constraints_equality.cpp
  test_validate.cpp
  test_validate_nested.cpp)

set_source_files_properties(test_conformance.cpp PROPERTIES COMPILE_DEFINITIONS
  "CPPYYJSON_TEST_DATA_DIR=\"${PROJECT_SOURCE_DIR}/external/yyjson_benchmark/data\"")

set(full_suite_sources
  test_readme.cpp
  test_conversions.cpp
  test_conversion_variants.cpp
  test_conversion_direct.cpp
  test_casters.cpp
  test_read_graph.cpp
  test_read_into.cpp
  test_reflection.cpp
  test_recursive_types.cpp
  test_std_reflection.cpp
  test_differential.cpp
  test_tagged_variant.cpp
  test_declared_messages.cpp
  test_many_fields.cpp
  test_many_fields_constraints.cpp
  test_many_fields_array.cpp
  test_many_fields_keywords.cpp
  test_transparent.cpp
  test_read_policies.cpp
  test_read_policies_closed.cpp
  test_read_policies_keys.cpp
  test_read_policies_extra.cpp
  test_nullable.cpp
  test_with_caster.cpp
  test_presence.cpp
  test_presence_casters.cpp
  test_constraints.cpp
  test_constraints_listed.cpp
  test_constraints_elements.cpp
  test_constraints_items.cpp
  test_constraints_combinators.cpp
  test_constraints_conditions.cpp
  test_constraints_object_conditions.cpp
  test_constraints_object_conditions_merge.cpp
  test_constraints_object_conditions_values.cpp
  test_constraints_patterns.cpp
  test_constraints_unions.cpp
  test_constraints_one_of.cpp
  test_one_of_budget.cpp
  test_one_of_discriminators.cpp
  test_one_of_trials.cpp
  test_null_field_reads.cpp
  test_constraints_casters.cpp
  test_constraints_kinds.cpp
  test_constraints_merged_values.cpp
  test_constraints_predicates.cpp
  test_constraints_caster_reads.cpp
  test_as_array.cpp
  test_as_array_elements.cpp
  test_as_array_records.cpp
  test_as_array_keywords.cpp
  test_validate_objects.cpp
  test_validate_unions.cpp
  test_validate_casters.cpp)

option(CPPYYJSON_TEST_BACKEND_ONLY "Build only yyjson backend compatibility tests" OFF)
if(CPPYYJSON_USE_BUNDLED_YYJSON)
  add_executable("${PROJECT_NAME}_test_utf8_write" test_utf8_write.c utf8_scalar_writer.c)
  target_link_libraries("${PROJECT_NAME}_test_utf8_write" PRIVATE ${PROJECT_NAME})
  add_test(NAME utf8_write_parity COMMAND "${PROJECT_NAME}_test_utf8_write")
  set_tests_properties(utf8_write_parity PROPERTIES SKIP_RETURN_CODE 77)
endif()
if(CPPYYJSON_TEST_BACKEND_ONLY)
  if(CPPYYJSON_BUILD_BENCH)
    message(FATAL_ERROR "CPPYYJSON_TEST_BACKEND_ONLY cannot be combined with CPPYYJSON_BUILD_BENCH")
  endif()
  set(main_test "${PROJECT_NAME}_test_backend")
  add_executable("${main_test}" ${backend_sources} test_conformance.cpp)
else()
  set(main_test "${PROJECT_NAME}_test")
  add_executable("${main_test}" ${backend_sources} ${full_suite_sources})
endif()
target_link_libraries("${main_test}"
                      PRIVATE ${PROJECT_NAME} GTest::gtest GTest::gtest_main)
# a test file can exceed the sections of an object file that MSVC writes by default
target_compile_options("${main_test}"
                       PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/bigobj>)
# the limit of the operands of a fold expression of clang before 22, which the many fields reach
set_source_files_properties(
  test_many_fields.cpp test_many_fields_constraints.cpp test_many_fields_array.cpp
  test_many_fields_keywords.cpp test_many_literals.cpp
  PROPERTIES COMPILE_OPTIONS
             "$<$<CXX_COMPILER_ID:Clang,AppleClang>:-fbracket-depth=256>")

# Limit compiler memory for the largest test sources without changing optimization or debug information.
set_property(SOURCE test_many_fields.cpp test_many_fields_keywords.cpp test_as_array_records.cpp
             APPEND PROPERTY COMPILE_OPTIONS
             "$<$<CXX_COMPILER_ID:GNU>:-ftrack-macro-expansion=0;--param=ggc-min-expand=10;--param=ggc-min-heapsize=32768>")
set_property(SOURCE test_many_fields.cpp test_many_fields_constraints.cpp
                    test_many_fields_array.cpp test_many_fields_keywords.cpp
             APPEND PROPERTY COMPILE_OPTIONS
             "$<$<AND:$<PLATFORM_ID:Darwin>,$<CXX_COMPILER_ID:Clang,AppleClang>>:-no-integrated-cpp>")

# a replaced operator new applies to the whole program
add_executable("${PROJECT_NAME}_test_allocation_failure"
               test_allocation_failure.cpp)
target_link_libraries("${PROJECT_NAME}_test_allocation_failure"
                      PRIVATE ${PROJECT_NAME} GTest::gtest GTest::gtest_main)
gtest_discover_tests("${main_test}" ${discovery_options})
gtest_discover_tests("${PROJECT_NAME}_test_allocation_failure" ${discovery_options})
if(CPPYYJSON_TEST_BACKEND_ONLY)
  return()
endif()

# a caster of the user for a type that the library reads by itself applies to the whole program
add_executable("${PROJECT_NAME}_test_user_casters" test_user_casters.cpp)
target_link_libraries("${PROJECT_NAME}_test_user_casters"
                      PRIVATE ${PROJECT_NAME} GTest::gtest GTest::gtest_main)

# the schemas of cpp_yyjson_schema.hpp, checked with the JSON Schema validator of jsoncons
find_package(jsoncons CONFIG REQUIRED)
add_executable(
  "${PROJECT_NAME}_test_schema"
  test_schema.cpp
  test_array_sink.cpp
  test_array_sink_failure.cpp
  test_schema_structs.cpp
  test_schema_keywords.cpp
  test_schema_keywords_objects.cpp
  test_schema_keywords_arrays.cpp
  test_schema_variants.cpp
  test_schema_tags.cpp
  test_schema_casters.cpp
  test_schema_metadata.cpp
  test_many_literals.cpp
  test_schema_kinds.cpp)
target_link_libraries(
  "${PROJECT_NAME}_test_schema" PRIVATE ${PROJECT_NAME} jsoncons::jsoncons
                                        GTest::gtest GTest::gtest_main)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CPPYYJSON_USE_BUNDLED_YYJSON)
  target_sources("${PROJECT_NAME}_test_schema" PRIVATE read_probe.cpp)
  target_link_options("${PROJECT_NAME}_test_schema" PRIVATE "LINKER:--wrap=yyjson_simd_read_opts")
  set_source_files_properties(test_array_sink_failure.cpp PROPERTIES COMPILE_DEFINITIONS CPPYYJSON_TEST_PARSER_BYTES)
  if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|aarch64)$" AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    add_executable(bench_read_paths EXCLUDE_FROM_ALL bench_read_paths.cpp)
    add_executable(count_read_paths EXCLUDE_FROM_ALL bench_read_paths.cpp read_probe.cpp)
    target_link_libraries(bench_read_paths PRIVATE ${PROJECT_NAME})
    target_link_libraries(count_read_paths PRIVATE ${PROJECT_NAME})
    target_compile_definitions(count_read_paths PRIVATE CPPYYJSON_TEST_PARSER_BYTES)
    target_link_options(count_read_paths PRIVATE
      "LINKER:--wrap=yyjson_simd_read_opts,--wrap=malloc,--wrap=realloc,--wrap=calloc,--wrap=_Znwm,--wrap=_Znam")
  endif()
endif()
target_compile_options("${PROJECT_NAME}_test_schema"
                       PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/bigobj>)

# a unit that reads a check of yyjson::matches without the schema header, linked before and after one that has it
add_library("${PROJECT_NAME}_schema_units_read" OBJECT
            test_schema_units_read.cpp)
add_library("${PROJECT_NAME}_schema_units" OBJECT test_schema_units.cpp)
foreach(target IN ITEMS "${PROJECT_NAME}_schema_units_read"
                        "${PROJECT_NAME}_schema_units")
  target_link_libraries("${target}" PRIVATE ${PROJECT_NAME} GTest::gtest)
endforeach()
add_executable(
  "${PROJECT_NAME}_test_schema_units"
  $<TARGET_OBJECTS:${PROJECT_NAME}_schema_units_read>
  $<TARGET_OBJECTS:${PROJECT_NAME}_schema_units>)
add_executable(
  "${PROJECT_NAME}_test_schema_units_reversed"
  $<TARGET_OBJECTS:${PROJECT_NAME}_schema_units>
  $<TARGET_OBJECTS:${PROJECT_NAME}_schema_units_read>)
foreach(target IN ITEMS "${PROJECT_NAME}_test_schema_units"
                        "${PROJECT_NAME}_test_schema_units_reversed")
  target_link_libraries("${target}" PRIVATE ${PROJECT_NAME} GTest::gtest
                                            GTest::gtest_main)
endforeach()

# JSONTestSuite, the number tests and generated texts, from the datasets of the benchmark submodule
add_executable("${PROJECT_NAME}_test_conformance" test_conformance.cpp)
target_link_libraries("${PROJECT_NAME}_test_conformance"
                      PRIVATE ${PROJECT_NAME} GTest::gtest GTest::gtest_main)

# the matcher of the code generator, which checks a default value against a pattern
add_executable("${PROJECT_NAME}_test_codegen_regex" test_codegen_regex.cpp)
target_include_directories("${PROJECT_NAME}_test_codegen_regex"
                           PRIVATE "${PROJECT_SOURCE_DIR}/tools/codegen")
target_link_libraries("${PROJECT_NAME}_test_codegen_regex"
                      PRIVATE ${PROJECT_NAME} GTest::gtest GTest::gtest_main)
target_compile_definitions(
  "${PROJECT_NAME}_test_codegen_regex"
  PRIVATE
    CPPYYJSON_TEST_REGEX_CASES="${CMAKE_CURRENT_SOURCE_DIR}/codegen/regex/cases.json"
)

# the depth limit configures the backend as well, which is compiled here with it
if(CPPYYJSON_USE_BUNDLED_YYJSON)
  add_executable("${PROJECT_NAME}_test_depth_limit" test_depth_limit.cpp
                                                    ../src/yyjson_simd.c)
  target_include_directories("${PROJECT_NAME}_test_depth_limit"
                             SYSTEM PRIVATE ../include)
  target_compile_definitions("${PROJECT_NAME}_test_depth_limit"
                             PRIVATE YYJSON_SIMD_READER_DEPTH_LIMIT=4)
  target_compile_options(
    "${PROJECT_NAME}_test_depth_limit"
    PRIVATE $<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/Zc:preprocessor>)
  target_link_libraries("${PROJECT_NAME}_test_depth_limit"
                        PRIVATE GTest::gtest GTest::gtest_main)
  if(NOT CPPYYJSON_USE_BUNDLED_FIELD_REFLECTION)
    target_compile_definitions("${PROJECT_NAME}_test_depth_limit"
                               PRIVATE CPPYYJSON_USE_BUNDLED_FIELD_REFLECTION=0)
    target_link_libraries("${PROJECT_NAME}_test_depth_limit" PRIVATE field_reflection::field_reflection)
  endif()
endif()

# add google test
gtest_discover_tests("${PROJECT_NAME}_test_user_casters" ${discovery_options})
gtest_discover_tests("${PROJECT_NAME}_test_schema" ${discovery_options})
gtest_discover_tests("${PROJECT_NAME}_test_schema_units" ${discovery_options})
gtest_discover_tests("${PROJECT_NAME}_test_schema_units_reversed" ${discovery_options})
gtest_discover_tests("${PROJECT_NAME}_test_conformance" ${discovery_options})
gtest_discover_tests("${PROJECT_NAME}_test_codegen_regex" ${discovery_options})
if(CPPYYJSON_USE_BUNDLED_YYJSON)
  gtest_discover_tests("${PROJECT_NAME}_test_depth_limit" ${discovery_options})
endif()

# benchmark
if(CPPYYJSON_BUILD_BENCH)
  # Google benchmark
  find_package(benchmark REQUIRED)

  # JSON libraries
  find_package(simdjson CONFIG REQUIRED)
  # simdjson 4.6.4 exports SIMDJSON_DEVELOPMENT_CHECKS for every GCC/Clang build, not
  # only for Debug (fixed upstream after that release), which leaves its API-misuse
  # checks in the inlined On Demand code of the release benchmarks.
  get_target_property(_simdjson_defs simdjson::simdjson
                      INTERFACE_COMPILE_DEFINITIONS)
  if(_simdjson_defs)
    list(REMOVE_ITEM _simdjson_defs SIMDJSON_DEVELOPMENT_CHECKS)
    set_target_properties(simdjson::simdjson PROPERTIES
                          INTERFACE_COMPILE_DEFINITIONS "${_simdjson_defs}")
  endif()
  find_package(RapidJSON CONFIG REQUIRED)
  find_package(nlohmann_json CONFIG REQUIRED)

  # cpp-yyjson comparison benchmarks
  add_executable("${PROJECT_NAME}_bench_read" bench_read.cpp)
  target_link_libraries(
    "${PROJECT_NAME}_bench_read" PRIVATE ${PROJECT_NAME} benchmark::benchmark
    simdjson::simdjson rapidjson nlohmann_json nlohmann_json::nlohmann_json)

    add_executable("${PROJECT_NAME}_bench_write" bench_write.cpp)
    target_link_libraries(
      "${PROJECT_NAME}_bench_write"
      PRIVATE ${PROJECT_NAME} benchmark::benchmark simdjson::simdjson rapidjson
      nlohmann_json nlohmann_json::nlohmann_json)

  add_executable("${PROJECT_NAME}_bench_typed" bench_typed.cpp)
  target_link_libraries("${PROJECT_NAME}_bench_typed"
                        PRIVATE ${PROJECT_NAME} benchmark::benchmark)

  # Glaze benchmark.  Glaze requires C++23, which the rest of the project does
  # not, so its rows are built from the same source into an executable of its
  # own, the way the upstream yyjson rows are.  cpp-yyjson is linked in as the
  # reference the Glaze results are checked against.
  find_package(glaze CONFIG REQUIRED)
  add_executable(glaze_bench_typed bench_typed.cpp)
  target_link_libraries(
    glaze_bench_typed PRIVATE ${PROJECT_NAME} benchmark::benchmark glaze::glaze)
  target_compile_features(glaze_bench_typed PRIVATE cxx_std_23)
  target_compile_definitions(glaze_bench_typed PRIVATE CPPYYJSON_GLAZE_BENCHMARKS)

  # Upstream yyjson C API benchmarks
  find_package(yyjson CONFIG REQUIRED)
  add_executable(yyjson_bench_read bench_read.cpp)
  target_link_libraries(
    yyjson_bench_read PRIVATE benchmark::benchmark yyjson::yyjson
                              simdjson::simdjson rapidjson nlohmann_json::nlohmann_json)
  target_compile_features(yyjson_bench_read PRIVATE cxx_std_20)
  target_compile_definitions(yyjson_bench_read PRIVATE CPPYYJSON_RAW_YYJSON_BENCHMARKS)

  add_executable(yyjson_bench_write bench_write.cpp)
  target_link_libraries(yyjson_bench_write PRIVATE benchmark::benchmark yyjson::yyjson simdjson::simdjson)
  target_compile_features(yyjson_bench_write PRIVATE cxx_std_20)
  target_compile_definitions(yyjson_bench_write PRIVATE CPPYYJSON_RAW_YYJSON_BENCHMARKS)

  # Keep the reference conversion on the same upstream yyjson as reflect-cpp.
  find_package(reflectcpp CONFIG REQUIRED)
  add_executable(reflectcpp_bench_typed bench_typed.cpp)
  target_link_libraries(reflectcpp_bench_typed PRIVATE benchmark::benchmark
                                                       reflectcpp::reflectcpp)
  target_compile_features(reflectcpp_bench_typed PRIVATE cxx_std_20)
  target_compile_definitions(reflectcpp_bench_typed PRIVATE CPPYYJSON_REFLECTCPP_BENCHMARKS)

  foreach(target yyjson_bench_read yyjson_bench_write reflectcpp_bench_typed)
    target_compile_definitions(${target} PRIVATE CPPYYJSON_USE_BUNDLED_YYJSON=0)
    target_include_directories(${target} SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/include")
    if(NOT CPPYYJSON_USE_BUNDLED_FIELD_REFLECTION)
      target_compile_definitions(${target} PRIVATE CPPYYJSON_USE_BUNDLED_FIELD_REFLECTION=0)
      target_link_libraries(${target} PRIVATE field_reflection::field_reflection)
    endif()
  endforeach()

  # The benchmark sources are shared between the cpp-yyjson and the upstream
  # yyjson executables, so a flag given to only one side would land on the
  # measured code itself and show up as a difference between the libraries.
  # LTO is turned on for the yyjson side as well even though the prebuilt yyjson
  # cannot take part in it; both libraries keep the flags they are shipped with,
  # which is the comparison the benchmarks are about.
  foreach(target "${PROJECT_NAME}_bench_read" "${PROJECT_NAME}_bench_write"
                 "${PROJECT_NAME}_bench_typed" yyjson_bench_read yyjson_bench_write
                 glaze_bench_typed
                 reflectcpp_bench_typed)
    cpp_yyjson_enable_lto(${target})
    if(NOT MSVC AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
      target_compile_options(${target} PRIVATE -march=x86-64-v3)
    endif()
  endforeach()
endif()

# compile commands
if(CMAKE_EXPORT_COMPILE_COMMANDS)
  add_custom_target(gen_compile_commands ALL
                    COMMENT "Generating compile_commands.json")

  # Generate a compilation database with header files
  find_program(COMPDB compdb)

  if(COMPDB)
    add_custom_command(
      TARGET gen_compile_commands
      PRE_BUILD
      WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
      COMMAND ${COMPDB} list > ${PROJECT_SOURCE_DIR}/compile_commands.json
      COMMENT "Running compdb")

  elseif(NOT WIN32)
    message(AUTHOR_WARNING "'compdb' not found")

    # Create symbolic link instead of compdb
    add_custom_command(
      TARGET gen_compile_commands
      PRE_BUILD
      WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
      COMMAND
        ${CMAKE_COMMAND} -E create_symlink
        ${CMAKE_BINARY_DIR}/compile_commands.json
        ${PROJECT_SOURCE_DIR}/compile_commands.json
      COMMENT "Creating symbolic link")
  endif()
endif()
