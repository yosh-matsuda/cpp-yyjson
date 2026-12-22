# Give in `result` the version of the existing target `field_reflection::field_reflection` if it is known and older
# than `minimum`, or an empty string. An imported target exports no version, and CMake before 3.19 cannot read one
# from an interface library.
function(cpp_yyjson_old_field_reflection minimum result)
  get_target_property(imported field_reflection::field_reflection IMPORTED)
  set(version "")
  if(imported)
    set(version "${field_reflection_VERSION}")
  elseif(NOT CMAKE_VERSION VERSION_LESS 3.19)
    get_target_property(version field_reflection::field_reflection VERSION)
  endif()
  if(version AND version VERSION_LESS minimum)
    set(${result} "${version}" PARENT_SCOPE)
  else()
    set(${result} "" PARENT_SCOPE)
  endif()
endfunction()
