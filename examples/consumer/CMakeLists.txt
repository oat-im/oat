# A sample consumer: how a game uses oat. oat_use puts the umbrella headers
# in the precompiled header, so the sources include nothing, and the lint
# keeps it that way.
#
# In a real project this file would start with
#   add_subdirectory(third_party/oat)

add_executable(oat_consumer src/main.cpp src/inventory.cpp)
oat_use(oat_consumer LINT src)
if(TARGET oat::sdl3)
  oat_use(oat_consumer sdl3)
  target_compile_definitions(oat_consumer PRIVATE CONSUMER_HAS_OS=1)
endif()

if(OAT_BUILD_TESTS)
  add_test(NAME oat_consumer COMMAND oat_consumer)
endif()
