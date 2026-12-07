# libFuzzer harnesses for oat_tui and the posix address checks. See README.md.

if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  message(FATAL_ERROR "OAT_BUILD_FUZZ needs Clang with libFuzzer (-fsanitize=fuzzer); "
                      "this build uses ${CMAKE_CXX_COMPILER_ID}. Configure with CXX=clang++.")
endif()
if(NOT OAT_BUILD_TUI AND NOT OAT_BUILD_POSIX)
  message(FATAL_ERROR "OAT_BUILD_FUZZ has nothing to fuzz: turn on OAT_BUILD_TUI or OAT_BUILD_POSIX")
endif()

set(OAT_FUZZ_SANITIZE address,undefined)

# The libraries get coverage instrumentation too, so libFuzzer sees their branches.
# Whatever else links them (the tests) needs the sanitizer runtimes.
foreach(lib oat oat_tui oat_posix)
  if(TARGET ${lib})
    target_compile_options(${lib} PRIVATE -fsanitize=fuzzer-no-link,${OAT_FUZZ_SANITIZE}
                           -fno-sanitize-recover=all -fno-omit-frame-pointer -g)
  endif()
endforeach()
target_link_options(oat INTERFACE $<BUILD_INTERFACE:-fsanitize=${OAT_FUZZ_SANITIZE}>)

function(oat_fuzz name lib)
  add_executable(${name} ${name}.cpp)
  target_link_libraries(${name} PRIVATE ${lib})
  oat_internal_warnings(${name})
  target_compile_options(${name} PRIVATE -fsanitize=fuzzer,${OAT_FUZZ_SANITIZE}
                         -fno-sanitize-recover=all -fno-omit-frame-pointer -g -O1)
  target_link_options(${name} PRIVATE -fsanitize=fuzzer,${OAT_FUZZ_SANITIZE})
endfunction()

if(OAT_BUILD_TUI)
  foreach(target input detect text render placement image)
    oat_fuzz(fuzz_${target} oat_tui)
  endforeach()
endif()

if(OAT_BUILD_POSIX)
  oat_fuzz(fuzz_address oat_posix)
  target_include_directories(fuzz_address PRIVATE ${PROJECT_SOURCE_DIR}/src/os/posix)
endif()
