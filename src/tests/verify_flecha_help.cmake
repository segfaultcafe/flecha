if(NOT DEFINED FLECHA_COMPILER OR "${FLECHA_COMPILER}" STREQUAL "")
    message(FATAL_ERROR "FLECHA_COMPILER is required")
endif()

function(run_help label expected)
    execute_process(
        COMMAND "${FLECHA_COMPILER}" ${ARGN}
        RESULT_VARIABLE result
        OUTPUT_VARIABLE output
        ERROR_VARIABLE error
    )
    if(NOT result EQUAL 0)
        message(FATAL_ERROR
            "${label} exited with ${result}:\n${output}${error}")
    endif()
    if(NOT error STREQUAL "")
        message(FATAL_ERROR "${label} wrote to stderr:\n${error}")
    endif()
    string(FIND "${output}" "${expected}" position)
    if(position EQUAL -1)
        message(FATAL_ERROR
            "${label} output does not contain '${expected}':\n${output}")
    endif()
endfunction()

run_help("long help" "Commands:" --help)
run_help("short help" "Commands:" -h)
run_help("help command" "Commands:" help)
run_help("check help" "check INPUT" check --help)
run_help("test short help" "test INPUT_TEST" test -h)
run_help("analyzer help" "analyze --stdio" help analyze)
