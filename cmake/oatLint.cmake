# oat_enable_lint(<target> <dir>): checks every .h and .cpp under <dir> against
# the oat rules each time <target> is built.
function(oat_enable_lint target dir)
  add_custom_target(${target}_oat_lint
    COMMAND ${CMAKE_COMMAND} -DOAT_LINT_DIR=${dir} -DOAT_LINT_MODE=project -P ${OAT_LINT_SCRIPT}
    COMMENT "oat lint: ${dir}"
    VERBATIM)
  add_dependencies(${target} ${target}_oat_lint)
endfunction()
