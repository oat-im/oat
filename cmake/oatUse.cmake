# oat_use(<target> [tui] [math] [net] [os | sdl3 | posix] [LINT <dir>])
#
# Everything a target that uses oat needs, in one call: links oat::core and
# the libraries named, precompiles the umbrella header of each so the sources
# include nothing, and stops CMake scanning the target for modules. With LINT
# it also checks the sources under <dir> against the oat rules on every build.
# `os` is the OS backend of this build of oat, whichever one that is.
function(oat_use target)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "LINT" "")
  target_link_libraries(${target} PRIVATE oat::core)
  target_precompile_headers(${target} PRIVATE <oat/oat.h>)
  set_target_properties(${target} PROPERTIES CXX_SCAN_FOR_MODULES OFF)

  foreach(library IN LISTS arg_UNPARSED_ARGUMENTS)
    if(library STREQUAL "os" AND NOT TARGET oat::os)
      message(FATAL_ERROR "oat_use(${target} os): this build of oat has no single OS backend; name sdl3 or posix")
    elseif(NOT library MATCHES "^(tui|math|net|os|sdl3|posix)$" OR NOT TARGET oat::${library})
      message(FATAL_ERROR "oat_use(${target} ${library}): this build of oat has no library oat::${library}")
    endif()
    target_link_libraries(${target} PRIVATE oat::${library})
    if(library MATCHES "^(os|sdl3|posix)$")
      target_precompile_headers(${target} PRIVATE <oat/os.h>)
    endif()
    if(NOT library MATCHES "^(os|sdl3)$")
      target_precompile_headers(${target} PRIVATE <oat/${library}.h>) # posix.h: the sockets and the poller
    endif()
  endforeach()

  if(arg_LINT)
    cmake_path(ABSOLUTE_PATH arg_LINT BASE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" OUTPUT_VARIABLE dir)
    oat_enable_lint(${target} "${dir}")
  endif()
endfunction()

# oat::os is the OS backend where there is exactly one, so a project can link
# it without saying which.
function(oat_internal_define_os)
  if(TARGET oat::sdl3 AND TARGET oat::posix)
    return()
  endif()
  foreach(backend IN ITEMS sdl3 posix)
    if(TARGET oat::${backend})
      add_library(oat::os INTERFACE IMPORTED GLOBAL)
      target_link_libraries(oat::os INTERFACE oat::${backend})
    endif()
  endforeach()
endfunction()
