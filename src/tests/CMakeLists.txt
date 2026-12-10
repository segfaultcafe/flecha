add_executable(test_flecha
    test_async_lowering.cpp
    test_async_values.cpp
    test_try.cpp
    test_async_runtime.cpp
    test_async.cpp
    test_async_plan.cpp
    test_analysis_session.cpp
    test_analyzer_protocol.cpp
    test_analyzer_server_loop.cpp
    test_analyzer_client.cpp
    test_ast.cpp
    test_behavior_expansion.cpp
    test_behavior.cpp
    test_behavior_reflection.cpp
    test_codegen.cpp
    test_diagnostics.cpp
    test_analyzer_transport.cpp
    test_interface_lowering.cpp
    test_lowering.cpp
    test_longbow.cpp
    test_lsp_protocol.cpp
    test_method_key.cpp
    test_modules.cpp
    test_main.cpp
    test_parser.cpp
    test_runtime.cpp
    test_semantic.cpp
    test_source_overlays.cpp
    test_source_provider.cpp
    test_tokenizer.cpp
)

add_executable(process_fixture fixtures/process_fixture.cpp)
target_link_libraries(process_fixture PRIVATE flecha_project_options)
target_compile_definitions(test_flecha PRIVATE
    FLECHA_PROCESS_FIXTURE="$<TARGET_FILE:process_fixture>"
    FLECHA_ANALYZER_FIXTURE="$<TARGET_FILE:analyzer_fixture>"
    FLECHA_BEHAVIOR_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/behaviors"
    FLECHA_DECORATION_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations"
    FLECHA_INTERFACE_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/interfaces"
    FLECHA_NAMESPACE_ATTACHMENT_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/namespace_attachment"
    FLECHA_ASYNC_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/async"
)
add_executable(analyzer_fixture fixtures/analyzer_fixture.cpp)
target_link_libraries(analyzer_fixture
    PRIVATE
        flecha_project_options
        analyzer
)
add_dependencies(test_flecha process_fixture analyzer_fixture)

add_executable(compiler_stress compiler_stress.cpp)
target_link_libraries(compiler_stress
    PRIVATE
        flecha_project_options
        core
        llvm_codegen
)
target_compile_definitions(compiler_stress PRIVATE
    FLECHA_EXECUTABLE_SUFFIX="${CMAKE_EXECUTABLE_SUFFIX}"
)

add_executable(hardening_campaign hardening_campaign.cpp)
target_link_libraries(hardening_campaign
    PRIVATE
        flecha_project_options
        core
        longbow_model
)

target_link_libraries(test_flecha
    PRIVATE
        flecha_project_options
        diagnostics
        core
        semantic
        lowering
        longbow_model
        lsp
        analyzer
        llvm_codegen
        memory
        runtime
        utils
        flecha_std
        GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(test_flecha DISCOVERY_MODE PRE_TEST)

add_test(
    NAME CompilerStress.Fast
    COMMAND compiler_stress
        $<TARGET_FILE:flecha>
        ${PROJECT_SOURCE_DIR}/std/src
        ${CMAKE_CURRENT_BINARY_DIR}/compiler-stress-fast
        fast
)
set_tests_properties(CompilerStress.Fast PROPERTIES
    LABELS "stress"
    TIMEOUT 300
)

add_test(
    NAME HardeningCampaign.Fast
    COMMAND hardening_campaign
        ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/community_packages/package
        ${CMAKE_CURRENT_BINARY_DIR}/hardening-campaign-fast
        fast
)
set_tests_properties(HardeningCampaign.Fast PROPERTIES
    LABELS "hardening;property"
    TIMEOUT 300
)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_test(
        NAME CrashableFunctionTests.NativeCrashReport
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/crash_report.fl
            -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/crash_report_test
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_crash_report.cmake
    )

    add_executable(test_directory_allocation
        fixtures/directory_allocation_harness.cpp
    )
    target_link_libraries(test_directory_allocation
        PRIVATE
            flecha_project_options
            runtime
    )
    target_link_options(test_directory_allocation
        PRIVATE
            -Wl,--wrap=malloc
    )
    add_test(
        NAME RuntimeFilesystemMutationTests.PreservesPendingEntryOnAllocationFailure
        COMMAND test_directory_allocation
    )

    add_executable(test_temporary_file_allocation
        fixtures/temporary_file_allocation_harness.cpp
    )
    target_link_libraries(test_temporary_file_allocation
        PRIVATE
            flecha_project_options
            runtime
    )
    target_link_options(test_temporary_file_allocation
        PRIVATE
            -Wl,--wrap=malloc
    )
    add_test(
        NAME RuntimeFileStreamTests.CleansUpTemporaryFilesOnAllocationFailure
        COMMAND test_temporary_file_allocation
    )

    add_executable(test_temporary_directory_allocation
        fixtures/temporary_directory_allocation_harness.cpp
    )
    target_link_libraries(test_temporary_directory_allocation
        PRIVATE
            flecha_project_options
            runtime
    )
    target_link_options(test_temporary_directory_allocation
        PRIVATE
            -Wl,--wrap=malloc
    )
    add_test(
        NAME RuntimeFilesystemMutationTests.CleansUpTemporaryDirectoriesOnAllocationFailure
        COMMAND test_temporary_directory_allocation
    )

    add_executable(test_environment_allocation
        fixtures/environment_allocation_harness.cpp
    )
    target_link_libraries(test_environment_allocation
        PRIVATE
            flecha_project_options
            runtime
    )
    target_link_options(test_environment_allocation
        PRIVATE
            -Wl,--wrap=malloc
    )
    add_test(
        NAME RuntimeEnvironmentTests.PreservesStateOnAllocationFailure
        COMMAND test_environment_allocation
    )

    add_executable(test_udp_allocation
        fixtures/udp_allocation_harness.cpp
    )
    target_link_libraries(test_udp_allocation
        PRIVATE
            flecha_project_options
            runtime
    )
    target_link_options(test_udp_allocation
        PRIVATE
            -Wl,--wrap=_Znwm
    )
    add_test(
        NAME RuntimeUdpTests.ClosesNativeSocketOnAllocationFailure
        COMMAND test_udp_allocation
    )
endif()

add_test(NAME CliTests.FlechaVersion COMMAND $<TARGET_FILE:flecha> --version)
set_tests_properties(CliTests.FlechaVersion PROPERTIES
    PASS_REGULAR_EXPRESSION "^flecha ${PROJECT_VERSION}"
)
add_test(
    NAME CliTests.FlechaHelp
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_flecha_help.cmake
)
add_test(
    NAME CliTests.AnalyzerStdio
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DPROJECT_ROOT=${PROJECT_SOURCE_DIR}
        -DFLECHA_BUILD_VERSION=${FLECHA_BUILD_VERSION}
        -DANALYZER_INPUT=${CMAKE_CURRENT_BINARY_DIR}/analyzer-stdio-input.txt
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_analyzer_stdio.cmake
)
add_test(
    NAME CliTests.LspStdio
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_LSP=$<TARGET_FILE:flecha-lsp>
        -DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/lsp-stdio
        -P ${CMAKE_SOURCE_DIR}/cmake/verify_lsp_stdio.cmake
)
add_test(NAME CliTests.LongbowVersion COMMAND $<TARGET_FILE:longbow> --version)
set_tests_properties(CliTests.LongbowVersion PROPERTIES
    PASS_REGULAR_EXPRESSION "^longbow ${PROJECT_VERSION}"
)
add_test(
    NAME BuildVersionTests.TaglessDevelopmentVersion
    COMMAND ${CMAKE_COMMAND}
        -DSOURCE_ROOT=${PROJECT_SOURCE_DIR}
        -DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/build-version
        -DGIT_EXECUTABLE=${GIT_EXECUTABLE}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_build_version.cmake
)

add_test(
    NAME DocumentationExampleTests.CheckBuildRun
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DPROJECT_ROOT=${PROJECT_SOURCE_DIR}
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/documented_hello${CMAKE_EXECUTABLE_SUFFIX}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_documented_example.cmake
)
set_tests_properties(DocumentationExampleTests.CheckBuildRun PROPERTIES
    LABELS "documentation;native"
    TIMEOUT 60
)

add_test(
    NAME NativeCompilerTests.EmbeddedForeignSourceFixture
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/foreign_source.fl
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/foreign_source_test${CMAKE_EXECUTABLE_SUFFIX}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_foreign_source.cmake
)

add_test(
    NAME NativeCompilerTests.ForeignSourceAcrossModuleFiles
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/foreign_module/main.fl
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/foreign_module_test${CMAKE_EXECUTABLE_SUFFIX}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_foreign_source.cmake
)

add_test(
    NAME CrashableFunctionTests.SprintfSuccess
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/crashable/sprintf.fl
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/crashable_sprintf_test
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_crashable_sprintf.cmake
)

add_test(
    NAME CrashableFunctionTests.StringBuilderAllocationFailure
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/crashable/string_builder_allocation_failure.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/crashable/string_builder_allocation_failure_harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/crashable_string_builder_allocation_failure
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -DFLECHA_STRING_FAIL_CALL=1
        -DFLECHA_ALLOCATION_SYMBOL=malloc
        "-DFLECHA_EXPECTED_MESSAGE=failed to format string builder contents"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_crashable_allocation_failure.cmake
)

add_executable(test_compiler_probe fixtures/test_compiler_probe.cpp)
target_link_libraries(test_compiler_probe PRIVATE flecha_project_options llvm_codegen)
add_test(NAME LanguageTestTests.CompileEachLogicalModuleOnce
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_LONGBOW=$<TARGET_FILE:longbow>
        -DFLECHA_PROBE=$<TARGET_FILE:test_compiler_probe>
        -DFLECHA_STD_PACKAGE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/longbow_test_project/deps/std
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/test-module-batching
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_test_module_batching.cmake
)

add_library(test_output_probe STATIC fixtures/test_output_probe.cpp)
add_dependencies(test_flecha test_compiler_probe test_output_probe)
add_test(NAME LanguageTestTests.StreamingResults
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/streaming_tests/streaming_test.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_PROBE=$<TARGET_FILE:test_output_probe>
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/streaming-tests
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_streaming_tests.cmake
)

add_test(
    NAME LanguageTestTests.PassingModule
    COMMAND $<TARGET_FILE:flecha>
        test
        ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/language_tests/root/math_test.fl
        --root ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/language_tests/root
        --lib std=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/language_tests/std
)
set_tests_properties(LanguageTestTests.PassingModule PROPERTIES
    PASS_REGULAR_EXPRESSION "math_test.fl [\.]+ OK"
)

add_test(
    NAME LanguageTestTests.PassingModuleVerbose
    COMMAND $<TARGET_FILE:flecha>
        test
        ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/language_tests/root/math_test.fl
        --root ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/language_tests/root
        --lib std=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/language_tests/std
        --verbose
)
set_tests_properties(LanguageTestTests.PassingModuleVerbose PROPERTIES
    PASS_REGULAR_EXPRESSION "private_access [\.]+ ok"
)

add_test(
    NAME LanguageTestTests.FailingModule
    COMMAND $<TARGET_FILE:flecha>
        test
        ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/language_tests/root/failure_test.fl
        --root ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/language_tests/root
        --lib std=${PROJECT_SOURCE_DIR}/std/src
)
set_tests_properties(LanguageTestTests.FailingModule PROPERTIES WILL_FAIL TRUE)

add_test(
    NAME LanguageTestTests.FailureDiagnostics
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/language_tests/root/failure_test.fl
        -DFLECHA_ROOT=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/language_tests/root
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_test_failure.cmake
)

add_test(
    NAME LanguageTestTests.GoldenFailureDiagnostics
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/golden_tests/golden_failure_test.fl
        -DFLECHA_ROOT=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/golden_tests
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_golden_failure.cmake
)

add_test(
    NAME InterfaceFixtureTests.ValidHierarchy
    COMMAND $<TARGET_FILE:flecha>
        check
        ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/interfaces/valid_hierarchy.fl
)

add_test(
    NAME InterfaceFixtureTests.InvalidHierarchyDiagnostics
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/interfaces/invalid_hierarchy.fl
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_interface_hierarchy.cmake
)

add_test(
    NAME InterfaceFixtureTests.ValidMethodContracts
    COMMAND $<TARGET_FILE:flecha>
        check
        ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/interfaces/valid_method_contracts.fl
)

add_test(
    NAME InterfaceFixtureTests.InvalidMethodContractDiagnostics
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/interfaces/invalid_method_contracts.fl
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_interface_method_contracts.cmake
)

add_test(
    NAME InterfaceFixtureTests.ValidLoweringLayouts
    COMMAND $<TARGET_FILE:flecha>
        check
        ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/interfaces/valid_lowering_layouts.fl
)

add_test(
    NAME InterfaceFixtureTests.ValidInterfaceReferences
    COMMAND $<TARGET_FILE:flecha>
        check
        ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/interfaces/valid_interface_references.fl
)

add_test(
    NAME InterfaceFixtureTests.ValidAdjacentFieldBorrows
    COMMAND $<TARGET_FILE:flecha>
        check
        ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/interfaces/valid_adjacent_field_borrows.fl
)

add_test(
    NAME InterfaceFixtureTests.ValidDynamicDispatch
    COMMAND $<TARGET_FILE:flecha>
        check
        ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/interfaces/valid_dynamic_dispatch.fl
)

add_test(
    NAME InterfaceFixtureTests.ValidVariadicDispatch
    COMMAND $<TARGET_FILE:flecha>
        check
        ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/interfaces/valid_variadic_dispatch.fl
)

add_test(
    NAME InterfaceFixtureTests.ValidVariadicOwnership
    COMMAND $<TARGET_FILE:flecha>
        check
        ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/interfaces/valid_variadic_ownership.fl
)

add_test(
    NAME InterfaceFixtureTests.ValidQualifiedProviderOverloads
    COMMAND $<TARGET_FILE:flecha>
        check
        ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/interfaces/valid_qualified_provider_overloads.fl
)

add_test(
    NAME NativeRuntimeTests.InterfaceDynamicDispatch
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/interfaces/valid_dynamic_dispatch.fl
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/interface_dynamic_dispatch_test
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_interface_dynamic_dispatch.cmake
)

add_test(
    NAME NativeRuntimeTests.InterfaceVariadicDispatch
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/interfaces/valid_variadic_dispatch.fl
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/interface_variadic_dispatch_test
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_interface_variadic_dispatch.cmake
)

add_test(
    NAME NativeRuntimeTests.InterfaceVariadicOwnership
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/interfaces/valid_variadic_ownership.fl
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/interface_variadic_ownership_test
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_interface_variadic_dispatch.cmake
)

add_test(
    NAME NativeRuntimeTests.InterfaceQualifiedProviderOverloads
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/interfaces/valid_qualified_provider_overloads.fl
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/interface_qualified_provider_overloads_test
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_interface_variadic_dispatch.cmake
)

add_test(
    NAME NativeRuntimeTests.InterfaceCompletion
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/interface_completion
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/interface_completion_test
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_interface_completion.cmake
)

add_test(
    NAME InterfaceFixtureTests.InvalidLoweringProviderDiagnostics
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/interfaces/invalid_lowering_provider.fl
        -DEXPECTED_DIAGNOSTIC=structure\ 'MissingProvider'\ does\ not\ implement\ 'provide'\ required\ by\ interface\ 'RequiredProvider'
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake
)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_test(
        NAME StandardLibraryTests.AssertionAllocationFailure
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/assertion_allocation_failure.fl
            -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/assertion_allocation_failure_harness.cpp
            -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/assertion_allocation_failure_test
            -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
            -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
            -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
            -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_assertion_allocation_failure.cmake
    )

    add_test(
        NAME StandardLibraryTests.TestSupportAllocationFailure
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/test_support_allocation_failure.fl
            -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/test_support_allocation_failure_harness.cpp
            -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/test_support_allocation_failure_test
            -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
            -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
            -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
            -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_test_support_allocation_failure.cmake
    )

    add_test(
        NAME StandardLibraryTests.BenchmarkAllocationFailure
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/benchmark_allocation_failure.fl
            -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/benchmark_allocation_failure_harness.cpp
            -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/benchmark_allocation_failure_test
            -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
            -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
            -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
            -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_benchmark_allocation_failure.cmake
    )
endif()

add_test(
    NAME LanguageTestTests.LongbowDiscovery
    COMMAND ${CMAKE_COMMAND} -E env
        FLECHA_COMPILER=$<TARGET_FILE:flecha>
        $<TARGET_FILE:longbow> test
)
set_tests_properties(LanguageTestTests.LongbowDiscovery PROPERTIES
    WORKING_DIRECTORY
        ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/longbow_test_project
    PASS_REGULAR_EXPRESSION "OK \\[2/2\\] test files passed"
)

add_test(
    NAME LanguageTestTests.FileLocalSelection
    COMMAND $<TARGET_FILE:flecha>
        test
        ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/longbow_test_project/src/boundary_cases.fl
        --root ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/longbow_test_project/src
        --lib std=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/longbow_test_project/deps/std/src
        --verbose
)
set_tests_properties(LanguageTestTests.FileLocalSelection PROPERTIES
    PASS_REGULAR_EXPRESSION "aggregates_test_sources [\.]+ ok"
    FAIL_REGULAR_EXPRESSION "discovers_tests"
)

add_test(
    NAME StandardLibraryTests.FlechaModules
    COMMAND ${CMAKE_COMMAND} -E env
        FLECHA_COMPILER=$<TARGET_FILE:flecha>
        FLECHA_STANDARD_LIBRARY=${PROJECT_SOURCE_DIR}/std/src
        $<TARGET_FILE:longbow> test --verbose
)
set_tests_properties(StandardLibraryTests.FlechaModules PROPERTIES
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}/std
)

foreach(codec IN ITEMS base64url binary_varint percent)
    foreach(fail_call RANGE 1 2)
        add_test(NAME StandardLibraryTests.Encoding.${codec}_allocation_failure_${fail_call}
            COMMAND ${CMAKE_COMMAND}
                -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
                -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/encoding/${codec}_allocation_failure.fl
                -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
                -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/harness.cpp
                -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/${codec}_allocation_failure_${fail_call}
                -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
                -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
                -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
                -DFLECHA_ARRAY_FAIL_CALL=${fail_call}
                -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_dynamic_array.cmake)
    endforeach()
endforeach()

foreach(fail_call RANGE 1 2)
    add_test(NAME StandardLibraryTests.Stream.read_all_allocation_failure_${fail_call}
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/stream/read_all_allocation_failure.fl
            -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
            -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/harness.cpp
            -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/stream_read_all_allocation_failure_${fail_call}
            -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
            -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
            -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
            -DFLECHA_ARRAY_FAIL_CALL=${fail_call}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_dynamic_array.cmake)
endforeach()

add_test(NAME CompilerDiagnostics.SliceCopyability
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/slice_copy_diagnostics
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_slice_copy_diagnostics.cmake)

add_test(NAME CompilerDiagnostics.CollectionAlgorithms
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/collection_algorithm_diagnostics
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_collection_algorithm_diagnostics.cmake)

add_test(NAME CompilerDiagnostics.TemporaryFileOwnership
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/temporary_file_diagnostics
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_temporary_file_diagnostics.cmake)

add_test(NAME CompilerDiagnostics.TemporaryDirectoryOwnership
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/temporary_directory_diagnostics
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_temporary_directory_diagnostics.cmake)

add_test(NAME EditorTests.VSCodeManifest
    COMMAND ${CMAKE_COMMAND}
        -DEDITOR_ROOT=${PROJECT_SOURCE_DIR}/editors/vscode
        -DPROJECT_VERSION=${PROJECT_VERSION}
        -DSOURCE_ROOT=${PROJECT_SOURCE_DIR}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_vscode.cmake
)

add_test(NAME BuildDiagnostics.LLVM
    COMMAND ${CMAKE_COMMAND}
        -DSOURCE_ROOT=${PROJECT_SOURCE_DIR}
        -DOUTPUT_ROOT=${CMAKE_CURRENT_BINARY_DIR}/missing-llvm-config
        "-DGENERATOR=${CMAKE_GENERATOR}"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_llvm_diagnostics.cmake
)

add_test(NAME BuildDiagnostics.Compiler
    COMMAND ${CMAKE_COMMAND}
        -DSOURCE_ROOT=${PROJECT_SOURCE_DIR}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_compiler_diagnostics.cmake
)

add_test(NAME BuildDiagnostics.ToolchainConsistency
    COMMAND ${CMAKE_COMMAND}
        -DSOURCE_ROOT=${PROJECT_SOURCE_DIR}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_toolchain_consistency.cmake
)

add_test(NAME BuildDiagnostics.WindowsToolchain
    COMMAND ${CMAKE_COMMAND}
        -DSOURCE_ROOT=${PROJECT_SOURCE_DIR}
        -DOUTPUT_ROOT=${CMAKE_CURRENT_BINARY_DIR}/windows-toolchain
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_windows_toolchain.cmake
)

add_test(
    NAME NativeRuntimeTests.PrintsEveryPrintableType
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/stdout.fl
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/runtime_stdout_test
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_stdout.cmake
)

add_test(
    NAME NativeRuntimeTests.StringViewOperations
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/string_view_operations.fl
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/string_view_operations_test
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_string_view_operations.cmake
)

add_test(
    NAME NativeRuntimeTests.OwningStrings
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/owning_string.fl
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/owning_string_test
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_owning_string.cmake
)

add_test(
    NAME NativeRuntimeTests.OwningStringScalarFormatting
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/owning_string_scalars.fl
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/owning_string_scalars_test
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_owning_string_scalars.cmake
)

add_test(
    NAME NativeSemanticTests.DefiniteAssignment
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/definite_assignment.fl
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/definite_assignment_test
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_definite_assignment.cmake
)

add_test(
    NAME NativeSemanticTests.ControlFlowDefiniteAssignment
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/control_flow_definite_assignment.fl
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/control_flow_assignment_test
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_control_flow_assignment.cmake
)

# This fixture shares the control-flow fixture's output/exit contract and
# instrumented-runtime linking, so it can use the same native verifier.
add_test(
    NAME NativeSemanticTests.ConstDeclarations
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/const_declarations.fl
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/const_declarations_test
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_control_flow_assignment.cmake
)

add_test(
    NAME NativeSemanticTests.UnsafePointers
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/unsafe_pointer_api.fl
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/unsafe_pointer_harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/unsafe_pointers_test
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_unsafe_pointers.cmake
)

add_test(
    NAME NativeSemanticTests.CheckedReferences
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/checked_reference_api.fl
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/checked_reference_harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/checked_references_test
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_unsafe_pointers.cmake
)

add_test(
    NAME NativeSemanticTests.FixedArrays
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/fixed_array_api.fl
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/fixed_array_harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/fixed_arrays_test
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_fixed_arrays.cmake
)

add_test(
    NAME NativeSemanticTests.Iteration
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/iteration_api.fl
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/iteration_harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/iteration_test
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_unsafe_pointers.cmake
)

add_test(
    NAME NativeSemanticTests.CheckedSlices
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/checked_slice_api.fl
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/checked_slice_harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/checked_slices_test
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        "-DFLECHA_TRAP_MODES=r;w;b;o;e;n;f;k;u;m"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_fixed_arrays.cmake
)

add_test(
    NAME NativeSemanticTests.Defer
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/defer_api.fl
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/defer_harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/defer_test
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        "-DFLECHA_TRAP_MODES=t;a;c"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_fixed_arrays.cmake
)

add_test(
    NAME NativeSemanticTests.Tuples
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/tuple_api.fl
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/tuple_harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/tuples_test
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_unsafe_pointers.cmake
)

add_test(
    NAME NativeSemanticTests.ErrorValues
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/error_values_api.fl
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/error_values_harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/error_values_test
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_unsafe_pointers.cmake
)

add_test(
    NAME NativeSemanticTests.Structures
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/structure_api.fl
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/structure_harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/structures_test
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_unsafe_pointers.cmake
)

add_test(
    NAME NativeSemanticTests.RawAllocation
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/allocation_api.fl
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/allocation_harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/allocation_test
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -DFLECHA_LINK_OPTIONS=-Wl,--wrap=flecha_runtime_v1_alloc
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_unsafe_pointers.cmake
)

add_test(
    NAME CompilerDiagnostics.MemoryOwnership
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/memory_diagnostics.fl
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/rejected_memory.o
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_memory_diagnostics.cmake
)

add_test(NAME NativeSemanticTests.Modules
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/modules
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/modules_test
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_modules.cmake)

add_test(NAME NativeSemanticTests.CallableIntegration
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/callable_integration
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/callable_integration_test
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_callable_integration.cmake)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_test(NAME NativeSemanticTests.CallableAllocationFailure
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/callable_allocation_failure.fl
            -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/callable_allocation_failure_harness.cpp
            -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/callable_allocation_failure_test
            -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
            -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
            -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_callable_allocation_failure.cmake)
endif()

add_test(NAME LongbowTests.Projects
    COMMAND ${CMAKE_COMMAND}
        -DLONGBOW=$<TARGET_FILE:longbow>
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/longbow_projects
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_longbow.cmake)

add_test(NAME LongbowTests.CommunityPackageLifecycle
    COMMAND ${CMAKE_COMMAND}
        -DLONGBOW=$<TARGET_FILE:longbow>
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFIXTURES=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/community_packages
        -DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/community_packages
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_community_packages.cmake)

add_test(NAME LongbowTests.WorkspaceGuardNorthStar
    COMMAND ${CMAKE_COMMAND}
        -DLONGBOW=$<TARGET_FILE:longbow>
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFIXTURE=${PROJECT_SOURCE_DIR}/examples/workspace_guard
        -DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/workspace_guard
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_workspace_guard.cmake)
set_tests_properties(LongbowTests.WorkspaceGuardNorthStar PROPERTIES
    TIMEOUT 180)

add_test(NAME LongbowTests.LedgerNorthStar
    COMMAND ${CMAKE_COMMAND}
        -DLONGBOW=$<TARGET_FILE:longbow>
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFIXTURE=${PROJECT_SOURCE_DIR}/examples/ledger
        -DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/ledger
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_ledger.cmake)
set_tests_properties(LongbowTests.LedgerNorthStar PROPERTIES TIMEOUT 180)

add_test(NAME NativeExternTests.CAbiAndLinking
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DLONGBOW=$<TARGET_FILE:longbow>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/extern_link_test
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_extern.cmake)

add_test(NAME StandardLibraryTests.FilesystemReadFile
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/filesystem_test
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_filesystem.cmake)

add_test(NAME StandardLibraryTests.FilesystemCopyAllocationFailure
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/filesystem/copy_allocation_failure.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/filesystem_copy_allocation_failure
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -DFLECHA_ARRAY_FAIL_CALL=5
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_dynamic_array.cmake)

add_test(NAME StandardLibraryTests.Directory
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/directory_test
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_directory.cmake)

add_test(NAME StandardLibraryTests.FileStream
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/file_stream_test
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_file_stream.cmake)

add_test(NAME StandardLibraryTests.StandardStream
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/standard_stream.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/standard_stream_test
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_standard_stream.cmake)

add_test(NAME StandardLibraryTests.ProcessArguments
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/process_arguments/main.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/process_arguments_test
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_process_arguments.cmake)

add_test(NAME StandardLibraryTests.ProcessArgumentsAllocationFailure
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/process_arguments/allocation_failure.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/process_arguments_allocation_failure
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -DFLECHA_ARRAY_FAIL_CALL=1
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_dynamic_array.cmake)

add_test(NAME StandardLibraryTests.ProcessArgumentsCaptureFailure
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/process_arguments/capture_failure.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/process_arguments/capture_failure_harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/process_arguments_capture_failure
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_RUNTIME_INCLUDE=${PROJECT_SOURCE_DIR}/src/include
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_process_argument_capture_failure.cmake)

add_test(NAME StandardLibraryTests.ChildProcess
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/process/main.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_PROCESS_FIXTURE=$<TARGET_FILE:process_fixture>
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/child_process_test${CMAKE_EXECUTABLE_SUFFIX}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_process.cmake)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    foreach(failCall IN ITEMS 2 3)
        add_test(NAME StandardLibraryTests.ChildProcessAllocationFailure.${failCall}
            COMMAND ${CMAKE_COMMAND}
                -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
                -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/process/allocation_failure.fl
                -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
                -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/harness.cpp
                -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/child_process_allocation_failure_${failCall}
                -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
                -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
                -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
                -DFLECHA_ARRAY_FAIL_CALL=${failCall}
                -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_dynamic_array.cmake)
    endforeach()
endif()

add_test(NAME StandardLibraryTests.EnvironmentAllocationFailure
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/environment/allocation_failure.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/environment/allocation_failure_harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/environment_allocation_failure
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_RUNTIME_INCLUDE=${PROJECT_SOURCE_DIR}/src/include
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_environment_allocation_failure.cmake)

add_test(NAME StandardLibraryTests.RandomGeneratorRuntimeFixture
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/random/generator_runtime.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/random/generator_runtime_harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/random_generator_runtime
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_RUNTIME_INCLUDE=${PROJECT_SOURCE_DIR}/src/include
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_random_generator.cmake)

add_test(NAME StandardLibraryTests.Sha256Fixture
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/cryptography/sha256.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/sha256_fixture
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_sha256.cmake)

add_test(NAME StandardLibraryTests.Sha512Fixture
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/cryptography/sha512.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/sha512_fixture
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_sha512.cmake)

add_test(NAME StandardLibraryTests.HmacFixture
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/cryptography/hmac.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/hmac_fixture
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_hmac.cmake)

add_test(NAME StandardLibraryTests.NetworkAddressRuntimeFixture
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/network/address_runtime.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/network_address_runtime
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_network_address.cmake)

add_test(NAME StandardLibraryTests.DnsFailureMapping
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/network/dns_failure_mapping.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/network/dns_failure_mapping_harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/dns_failure_mapping
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_RUNTIME_INCLUDE=${PROJECT_SOURCE_DIR}/src/include
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_dns_failure_mapping.cmake)

add_test(NAME StandardLibraryTests.TcpRuntimeFixture
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/network/tcp_runtime.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/network/tcp_runtime_harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/tcp_runtime
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_RUNTIME_INCLUDE=${PROJECT_SOURCE_DIR}/src/include
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_tcp_runtime.cmake)

add_test(NAME StandardLibraryTests.TcpLoopbackFixture
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/network/tcp_loopback.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/network/tcp_loopback_harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/tcp_loopback
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_RUNTIME_INCLUDE=${PROJECT_SOURCE_DIR}/src/include
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_tcp_loopback.cmake)

add_test(NAME StandardLibraryTests.UdpLoopbackFixture
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/network/udp_loopback.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/udp_loopback
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_udp_loopback.cmake)

add_test(NAME StandardLibraryTests.UdpRuntimeFixture
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/network/udp_runtime.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/network/udp_runtime_harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/udp_runtime
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_RUNTIME_INCLUDE=${PROJECT_SOURCE_DIR}/src/include
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_udp_runtime.cmake)

add_test(NAME StandardLibraryTests.NetworkAddressAllocationFailure
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/network/address_allocation_failure.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/network_address_allocation_failure
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -DFLECHA_ARRAY_FAIL_CALL=1
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_dynamic_array.cmake)

add_test(NAME StandardLibraryTests.TimeRfc3339AllocationFailure
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/time/rfc3339_allocation_failure.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/crashable/string_builder_allocation_failure_harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/time_rfc3339_allocation_failure
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -DFLECHA_STRING_FAIL_CALL=1
        -DFLECHA_ALLOCATION_SYMBOL=malloc
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_network_socket_address_allocation_failure.cmake)

foreach(failCall IN ITEMS 1 2)
    add_test(NAME StandardLibraryTests.NetworkSocketAddressAllocationFailure.${failCall}
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/network/socket_address_allocation_failure.fl
            -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
            -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/network/socket_address_allocation_failure_harness.cpp
            -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/network_socket_address_allocation_failure_${failCall}
            -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
            -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
            -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
            -DFLECHA_STRING_FAIL_CALL=${failCall}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_network_socket_address_allocation_failure.cmake)
endforeach()

add_test(NAME StandardLibraryTests.NetworkAddressCrashableAllocationFailure
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/network/address_crashable_allocation_failure.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/network/socket_address_allocation_failure_harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/network_address_crashable_allocation_failure
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -DFLECHA_STRING_FAIL_CALL=1
        "-DFLECHA_EXPECTED_MESSAGE=failed to format IPv4 address"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_crashable_allocation_failure.cmake)

add_test(NAME StandardLibraryTests.NetworkIpv6AddressCrashableAllocationFailure
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/network/ipv6_address_crashable_allocation_failure.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/network_ipv6_address_crashable_allocation_failure
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -DFLECHA_STRING_FAIL_CALL=1
        -DFLECHA_ALLOCATION_SYMBOL=array
        "-DFLECHA_EXPECTED_MESSAGE=failed to format IPv6 address"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_crashable_allocation_failure.cmake)

add_test(NAME StandardLibraryTests.NetworkIpv6SocketAddressCrashableAllocationFailure
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/network/ipv6_socket_address_crashable_allocation_failure.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/network_ipv6_socket_address_crashable_allocation_failure
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -DFLECHA_STRING_FAIL_CALL=1
        -DFLECHA_ALLOCATION_SYMBOL=array
        "-DFLECHA_EXPECTED_MESSAGE=failed to format IPv6 socket address"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_crashable_allocation_failure.cmake)

foreach(failCall IN ITEMS 1 2)
    add_test(NAME StandardLibraryTests.NetworkSocketAddressCrashableAllocationFailure.${failCall}
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/network/socket_address_crashable_allocation_failure.fl
            -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
            -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/network/socket_address_allocation_failure_harness.cpp
            -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/network_socket_address_crashable_allocation_failure_${failCall}
            -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
            -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
            -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
            -DFLECHA_STRING_FAIL_CALL=${failCall}
            "-DFLECHA_EXPECTED_MESSAGE=failed to format IPv4 socket address"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_crashable_allocation_failure.cmake)
endforeach()

foreach(case IN ITEMS reader_allocation_failure writer_allocation_failure)
    add_test(NAME StandardLibraryTests.BufferedIo.${case}
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/buffered_io/${case}.fl
            -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
            -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/harness.cpp
            -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/buffered_io_${case}
            -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
            -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
            -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
            -DFLECHA_ARRAY_FAIL_CALL=1
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_dynamic_array.cmake)
endforeach()

add_test(NAME StandardLibraryTests.BufferedIo.record_allocation_failure
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/buffered_io/record_allocation_failure.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/buffered_io_record_allocation_failure
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -DFLECHA_ARRAY_FAIL_CALL=2
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_dynamic_array.cmake)

add_test(NAME StandardLibraryTests.Path.join_allocation_failure
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/path/join_allocation_failure.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/path_join_allocation_failure
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -DFLECHA_ARRAY_FAIL_CALL=1
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_dynamic_array.cmake)

foreach(fail_call RANGE 1 2)
    add_test(NAME StandardLibraryTests.Path.normalize_allocation_failure_${fail_call}
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/path/normalize_allocation_failure.fl
            -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
            -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/harness.cpp
            -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/path_normalize_allocation_failure_${fail_call}
            -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
            -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
            -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
            -DFLECHA_ARRAY_FAIL_CALL=${fail_call}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_dynamic_array.cmake)
endforeach()

add_test(NAME CompilerDiagnostics.Path
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/path_diagnostics
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_path_diagnostics.cmake)

add_test(NAME CompilerDiagnostics.BufferedIo
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/buffered_io_diagnostics
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_buffered_io_diagnostics.cmake)

add_test(NAME NativeSemanticTests.RuntimeArrays
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/runtime_array_api.fl
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/runtime_array_harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/runtime_array_test
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -DFLECHA_LINK_OPTIONS=-Wl,--wrap=flecha_runtime_v1_alloc_array
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_unsafe_pointers.cmake)

add_test(NAME StandardLibraryTests.RawArray
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/main.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/dynamic_array_test
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_dynamic_array.cmake)

add_test(NAME NativeSemanticTests.Generics
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/generics_api.fl
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/generics_harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/generics_test
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_unsafe_pointers.cmake)

add_test(NAME NativeSemanticTests.GenericModules
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/generics
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/generic_modules_test
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_modules.cmake)

add_test(NAME CompilerDiagnostics.Generics
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/generic_diagnostics
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_generic_diagnostics.cmake)

add_test(NAME StandardLibraryTests.RawArrayScalarTypes
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/scalars.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/array_scalar_types_test
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -DFLECHA_ARRAY_FAIL_CALL=0
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_dynamic_array.cmake)

add_test(NAME StandardLibraryTests.RawArrayStructures
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/structures.fl
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/array_structure_types_test
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -DFLECHA_ARRAY_FAIL_CALL=0
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_dynamic_array.cmake)

add_test(NAME NativeSemanticTests.NoneComparisons
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/none_comparisons_api.fl
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/none_comparisons_harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/none_comparisons_test
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_unsafe_pointers.cmake)

add_test(NAME NativeSemanticTests.StructureZero
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/structure_zero_api.fl
        -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/structure_zero_harness.cpp
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/structure_zero_test
        -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
        -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
        -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_unsafe_pointers.cmake)

# The safe fixtures exercise the public API without unsafe caller blocks.
foreach(case IN ITEMS
        main
        scalars
        structures
        lifecycle
        from_slice
        append
        clone
        remove
        swap_remove
        structure_mutations
        algorithms
        algorithms_move_only
        bulk_append_failure
        move_only_initial_failure
        move_only_push
        move_only_lifecycle
        owning_elements
        nested_ownership
        owning_slice_append
        borrow_views
        own_capture)
    set(array_fail_call 0)
    if(case STREQUAL "move_only_initial_failure")
        set(array_fail_call 1)
    elseif(case STREQUAL "main" OR case STREQUAL "move_only_push" OR
           case STREQUAL "bulk_append_failure")
        set(array_fail_call 2)
    endif()
    add_test(NAME StandardLibraryTests.SafeArray.${case}
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/safe/${case}.fl
            -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
            -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/harness.cpp
            -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/safe_array_${case}
            -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
            -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
            -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
            -DFLECHA_ARRAY_FAIL_CALL=${array_fail_call}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_dynamic_array.cmake)
endforeach()

find_program(FLECHA_OPT_EXECUTABLE NAMES opt HINTS ${LLVM_TOOLS_BINARY_DIR})
find_program(FLECHA_PYTHON_EXECUTABLE NAMES python3 python)
if(FLECHA_OPT_EXECUTABLE AND FLECHA_PYTHON_EXECUTABLE)
    add_test(NAME StandardLibraryTests.ReservedArrayCodegen
        COMMAND ${FLECHA_PYTHON_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/verify_reserved_array_codegen.py
            --compiler $<TARGET_FILE:flecha>
            --opt ${FLECHA_OPT_EXECUTABLE}
            --source ${PROJECT_SOURCE_DIR}/benchmarks/performance/flecha/main.fl
            --std ${PROJECT_SOURCE_DIR}/std/src
            --output ${CMAKE_CURRENT_BINARY_DIR}/reserved_array_codegen)
endif()

# Deque hardening uses the allocation-auditing collection harness. Failure
# cases inject at the initial allocation and at the first growth allocation;
# the remaining cases run under the configured sanitizers without injection.
foreach(case IN ITEMS
        move_only_initial_failure
        move_only_growth_failure
        move_only_front_growth_failure
        move_only_lifecycle
        owning_elements
        nested_ownership)
    set(deque_fail_call 0)
    if(case STREQUAL "move_only_initial_failure")
        set(deque_fail_call 1)
    elseif(case STREQUAL "move_only_growth_failure" OR
           case STREQUAL "move_only_front_growth_failure")
        set(deque_fail_call 2)
    endif()
    add_test(NAME StandardLibraryTests.SafeDeque.${case}
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/deque/${case}.fl
            -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
            -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/harness.cpp
            -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/safe_deque_${case}
            -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
            -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
            -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
            -DFLECHA_ARRAY_FAIL_CALL=${deque_fail_call}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_dynamic_array.cmake)
endforeach()

foreach(case IN ITEMS
        move_only_initial_failure
        move_only_growth_failure
        move_only_lifecycle
        nested_ownership)
    set(stack_fail_call 0)
    if(case STREQUAL "move_only_initial_failure")
        set(stack_fail_call 1)
    elseif(case STREQUAL "move_only_growth_failure")
        set(stack_fail_call 2)
    endif()
    add_test(NAME StandardLibraryTests.SafeStack.${case}
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/stack/${case}.fl
            -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
            -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/harness.cpp
            -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/safe_stack_${case}
            -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
            -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
            -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
            -DFLECHA_ARRAY_FAIL_CALL=${stack_fail_call}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_dynamic_array.cmake)
endforeach()

function(add_hash_map_case name source fail_call)
    set(compile_timeout 30)
    if(name STREQUAL "nested_ownership")
        set(compile_timeout 90)
    endif()
    add_test(NAME StandardLibraryTests.SafeHashMap.${name}
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/hash_map/${source}.fl
            -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
            -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/harness.cpp
            -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/safe_hash_map_${name}
            -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
            -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
            -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
            -DFLECHA_ARRAY_FAIL_CALL=${fail_call}
            -DFLECHA_COMPILE_TIMEOUT=${compile_timeout}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_dynamic_array.cmake)
endfunction()

add_hash_map_case(initial_state_failure move_only_initial_failure 1)
add_hash_map_case(initial_key_failure move_only_initial_failure 2)
add_hash_map_case(initial_value_failure move_only_initial_failure 3)
add_hash_map_case(growth_state_failure move_only_growth_failure 4)
add_hash_map_case(growth_key_failure move_only_growth_failure 5)
add_hash_map_case(growth_value_failure move_only_growth_failure 6)
add_hash_map_case(move_only_lifecycle move_only_lifecycle 0)
add_hash_map_case(nested_ownership nested_ownership 0)

function(add_hash_set_case name source fail_call)
    set(compile_timeout 30)
    if(name STREQUAL "nested_ownership")
        set(compile_timeout 90)
    endif()
    add_test(NAME StandardLibraryTests.SafeHashSet.${name}
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/hash_set/${source}.fl
            -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
            -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/harness.cpp
            -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/safe_hash_set_${name}
            -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
            -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
            -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
            -DFLECHA_ARRAY_FAIL_CALL=${fail_call}
            -DFLECHA_COMPILE_TIMEOUT=${compile_timeout}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_dynamic_array.cmake)
endfunction()

add_hash_set_case(initial_state_failure move_only_initial_failure 1)
add_hash_set_case(initial_key_failure move_only_initial_failure 2)
add_hash_set_case(initial_marker_failure move_only_initial_failure 3)
add_hash_set_case(growth_state_failure move_only_growth_failure 4)
add_hash_set_case(growth_key_failure move_only_growth_failure 5)
add_hash_set_case(growth_marker_failure move_only_growth_failure 6)
add_hash_set_case(move_only_lifecycle move_only_lifecycle 0)
add_hash_set_case(nested_ownership nested_ownership 0)

foreach(case IN ITEMS
        move_only_initial_failure
        move_only_growth_failure
        move_only_lifecycle
        nested_ownership)
    set(binary_heap_fail_call 0)
    if(case STREQUAL "move_only_initial_failure")
        set(binary_heap_fail_call 1)
    elseif(case STREQUAL "move_only_growth_failure")
        set(binary_heap_fail_call 2)
    endif()
    add_test(NAME StandardLibraryTests.SafeBinaryHeap.${case}
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/binary_heap/${case}.fl
            -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
            -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/harness.cpp
            -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/safe_binary_heap_${case}
            -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
            -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
            -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
            -DFLECHA_ARRAY_FAIL_CALL=${binary_heap_fail_call}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_dynamic_array.cmake)
endforeach()

foreach(case IN ITEMS
        move_only_initial_failure
        move_only_growth_failure
        move_only_lifecycle
        nested_ownership)
    set(queue_fail_call 0)
    if(case STREQUAL "move_only_initial_failure")
        set(queue_fail_call 1)
    elseif(case STREQUAL "move_only_growth_failure")
        set(queue_fail_call 2)
    endif()
    add_test(NAME StandardLibraryTests.SafeQueue.${case}
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/queue/${case}.fl
            -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
            -DFLECHA_HARNESS=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dynamic_array/harness.cpp
            -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/safe_queue_${case}
            -DFLECHA_RUNTIME=$<TARGET_FILE:runtime>
            -DFLECHA_LINKER=${CMAKE_CXX_COMPILER}
            -DFLECHA_SANITIZERS=${FLECHA_ENABLE_SANITIZERS}
            -DFLECHA_ARRAY_FAIL_CALL=${queue_fail_call}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_dynamic_array.cmake)
endforeach()

add_test(NAME CompilerDiagnostics.SafeDeque
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/safe_deque_diagnostics
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_safe_deque_diagnostics.cmake)

add_test(NAME CompilerDiagnostics.SafeStack
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/safe_stack_diagnostics
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_safe_stack_diagnostics.cmake)

add_test(NAME CompilerDiagnostics.SafeQueue
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/safe_queue_diagnostics
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_safe_queue_diagnostics.cmake)

add_test(NAME CompilerDiagnostics.SafeBinaryHeap
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/safe_binary_heap_diagnostics
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_safe_binary_heap_diagnostics.cmake)

add_test(NAME CompilerDiagnostics.SafeHashMap
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/safe_hash_map_diagnostics
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_safe_hash_map_diagnostics.cmake)

add_test(NAME CompilerDiagnostics.SafeHashSet
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/safe_hash_set_diagnostics
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_safe_hash_set_diagnostics.cmake)

add_test(NAME CompilerDiagnostics.SafeArray
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_STD=${PROJECT_SOURCE_DIR}/std/src
        -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/safe_array_diagnostics
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_safe_array_diagnostics.cmake)

# Typed decorations validate metadata without producing runtime declarations.
foreach(fixture IN ITEMS valid json_metadata zero_args generic)
    add_test(NAME Decorations.${fixture}
        COMMAND $<TARGET_FILE:flecha> check "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/${fixture}.fl")
endforeach()
add_test(NAME Decorations.reject_unsupported_target
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/unsupported_target.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0066
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_qualified_target
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/qualified_target.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0066
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_trailing_target
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/trailing_target.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0066
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_duplicate_signature
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/duplicate_signature.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0067
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_duplicate_parameter
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/duplicate_parameter.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0068
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_unknown_type
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/unknown_type.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0042
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_invalid_type
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/invalid_type.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0068
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_owning_type
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/owning_type.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0068
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_reference_type
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/reference_type.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0068
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_argument_count
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/argument_count.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0069
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_extra_argument
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/extra_argument.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0069
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_argument_type
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/argument_type.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0070
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_nonconstant
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/nonconstant.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0070
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_undeclared_target
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/undeclared_target.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0071
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_field_target
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/field_target.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0071
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_interface_target
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/interface_target.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0071
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_function_target
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/function_target.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0071
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_duplicate_application
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/duplicate_application.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0072
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_duplicate_field
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/duplicate_field.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0072
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_duplicate_enum
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/duplicate_enum.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0072
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_duplicate_interface
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/duplicate_interface.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0072
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_invalid_marker
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/invalid_marker.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0074
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_wrong_marker
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/wrong_marker.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0074
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_string_marker
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/string_marker.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0074
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_unknown_decoration
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/unknown_decoration.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0064
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_duplicate_declaration
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/duplicate_declaration.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0001
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_malformed_declaration
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/malformed_declaration.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-P0001
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_misplaced_declaration
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/misplaced_declaration.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-P0001
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_incomplete_body
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/incomplete_body.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0066
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME Decorations.reject_empty_contract
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/invalid/empty_contract.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0071
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
foreach(fixture IN ITEMS main peer shorthand)
    add_test(NAME Decorations.modules_${fixture}
        COMMAND $<TARGET_FILE:flecha> check "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/modules/${fixture}.fl"
            --root "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/decorations/modules")
endforeach()

# LANG-02 validates promises without generating conformance or methods.
foreach(fixture IN ITEMS
    records
    empty_bodies
    inherited
    defaults
    override_default
    field_only
    protected
    overloads
    closed_generic_signature
    generic_targets
    variadic_signature
    ownership_signature
    borrow_signature)
    add_test(NAME Behaviors.${fixture}
        COMMAND $<TARGET_FILE:flecha> check "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/behaviors/${fixture}.fl")
endforeach()
foreach(fixture IN ITEMS
    missing_parameter
    empty_parameters
    additional_parameter
    constraint
    default_parameter
    concrete_argument
    qualified_argument
    reference_argument)
    add_test(NAME Behaviors.reject_${fixture}
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/behaviors/invalid/${fixture}.fl
            -DEXPECTED_DIAGNOSTIC=FLECHA-S0076
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
endforeach()
foreach(fixture IN ITEMS
    unrelated_method
    wrong_return
    wrong_receiver
    wrong_parameter
    missing_override
    wrong_owner
    generic_method
    default_argument
    private_method
    wrong_visibility
    wrong_effect
    wrong_crashable
    no_receiver
    pointer_receiver
    duplicate_method
    duplicate_argument
    final_replacement
    borrow_mismatch
    variadic_mismatch
    ownership_mismatch
    shadowed_target_signature
    dependent_generic_signature)
    add_test(NAME Behaviors.reject_${fixture}
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/behaviors/invalid/${fixture}.fl
            -DEXPECTED_DIAGNOSTIC=FLECHA-S0078
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
endforeach()
foreach(fixture IN ITEMS
    duplicate_behavior)
    add_test(NAME Behaviors.reject_${fixture}
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/behaviors/invalid/${fixture}.fl
            -DEXPECTED_DIAGNOSTIC=FLECHA-S0077
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
endforeach()
foreach(fixture IN ITEMS
    unknown_owner
    unknown_root
    non_interface_root
    interface_target
    no_roots
    legacy_owner
    interface_only_owner)
    add_test(NAME Behaviors.reject_${fixture}
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/behaviors/invalid/${fixture}.fl
            -DEXPECTED_DIAGNOSTIC=FLECHA-S0075
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
endforeach()
foreach(fixture IN ITEMS
    duplicate_root
    redundant_root
    diamond_roots
    colliding_methods
    explicit_conflict
    derived_conflict)
    add_test(NAME Behaviors.reject_${fixture}
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/behaviors/invalid/${fixture}.fl
            -DEXPECTED_DIAGNOSTIC=FLECHA-S0079
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
endforeach()
foreach(fixture IN ITEMS
    explicit_instantiation)
    add_test(NAME Behaviors.reject_${fixture}
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/behaviors/invalid/${fixture}.fl
            -DEXPECTED_DIAGNOSTIC=FLECHA-S0054
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
endforeach()
add_test(NAME Behaviors.reject_receiver_ownership
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/behaviors/invalid/receiver_ownership.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-P0001
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)

# Bounded reflection fixtures run independently through the native loader.
foreach(fixture IN ITEMS
    borrow_projection
    const_projection
    enum
    fields
    folding
    generic
    metadata
    move_projection
    nested
    owning_projection
    owning_take
    prospective_siblings
    prospective_recursive
    prospective_mutual
    prospective_default
    visibility
    unique_keys
    unique_scopes
    requirements
    runtime_loop
    runtime_range
    visibility_runtime_loop
    type_query_loop
    break
    proceed
    runtime_nested_break
    runtime_nested_proceed)
    string(REPLACE "/" "_" fixture_name "${fixture}")
    add_test(NAME BehaviorReflection.${fixture_name}
        COMMAND $<TARGET_FILE:flecha> check
            "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/behaviors/reflection/${fixture}.fl")
endforeach()
add_test(NAME BehaviorReflection.modules_main
    COMMAND $<TARGET_FILE:flecha> check
        "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/behaviors/reflection/modules/main.fl"
        --root "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/behaviors/reflection/modules")
function(add_behavior_reflection_failure fixture code)
    add_test(NAME BehaviorReflection.reject_${fixture}
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/behaviors/reflection/invalid/${fixture}.fl
            -DEXPECTED_DIAGNOSTIC=${code}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
endfunction()
add_behavior_reflection_failure(arbitrary_decoration FLECHA-S0082)
add_behavior_reflection_failure(borrow_conflict FLECHA-S0029)
add_behavior_reflection_failure(const_write FLECHA-S0005)
add_behavior_reflection_failure(descriptor_address FLECHA-S0083)
add_behavior_reflection_failure(descriptor_call FLECHA-S0083)
add_behavior_reflection_failure(descriptor_capture FLECHA-S0083)
add_behavior_reflection_failure(descriptor_cast FLECHA-S0083)
add_behavior_reflection_failure(descriptor_local FLECHA-S0083)
add_behavior_reflection_failure(descriptor_return FLECHA-S0083)
add_behavior_reflection_failure(descriptor_type FLECHA-S0083)
add_behavior_reflection_failure(enum_fields FLECHA-S0081)
add_behavior_reflection_failure(field_type FLECHA-S0003)
add_behavior_reflection_failure(generic_function FLECHA-S0081)
add_behavior_reflection_failure(metadata_type FLECHA-S0003)
add_behavior_reflection_failure(missing_member FLECHA-S0085)
add_behavior_reflection_failure(move_twice FLECHA-S0046)
add_behavior_reflection_failure(nested_closure FLECHA-S0081)
add_behavior_reflection_failure(nested_iteration FLECHA-S0081)
add_behavior_reflection_failure(ordinary FLECHA-S0081)
add_behavior_reflection_failure(pack_escape FLECHA-S0083)
add_behavior_reflection_failure(record_call FLECHA-S0083)
add_behavior_reflection_failure(record_local FLECHA-S0083)
add_behavior_reflection_failure(record_return FLECHA-S0083)
add_behavior_reflection_failure(same_binder FLECHA-S0080)
add_behavior_reflection_failure(unguarded_field FLECHA-S0084)
add_behavior_reflection_failure(unguarded_target FLECHA-S0084)
add_behavior_reflection_failure(unknown_operation FLECHA-S0082)
add_behavior_reflection_failure(unrelated_private FLECHA-S0044)
add_behavior_reflection_failure(wrong_arity FLECHA-S0082)
add_behavior_reflection_failure(wrong_binder FLECHA-S0080)
add_behavior_reflection_failure(wrong_pack FLECHA-S0080)
add_behavior_reflection_failure(wrong_receiver FLECHA-S0082)
add_behavior_reflection_failure(wrong_shape FLECHA-S0080)
add_behavior_reflection_failure(wrong_target FLECHA-S0080)
add_behavior_reflection_failure(record_address FLECHA-S0083)
add_behavior_reflection_failure(record_cast FLECHA-S0083)
add_behavior_reflection_failure(descriptor_string FLECHA-S0083)
add_behavior_reflection_failure(interface_body FLECHA-S0081)
add_behavior_reflection_failure(decoration_body FLECHA-P0001)
add_behavior_reflection_failure(jumpto FLECHA-S0081)
add_behavior_reflection_failure(numeric_fold FLECHA-S0009)
add_behavior_reflection_failure(duplicate_keys FLECHA-S0087)
add_behavior_reflection_failure(duplicate_renamed_keys FLECHA-S0087)
add_behavior_reflection_failure(duplicate_empty_keys FLECHA-S0087)
add_behavior_reflection_failure(unique_runtime_guard FLECHA-S0081)
add_behavior_reflection_failure(unique_runtime_else FLECHA-S0081)
add_behavior_reflection_failure(unique_runtime_outer FLECHA-S0081)
add_behavior_reflection_failure(unique_runtime_also FLECHA-S0081)
add_behavior_reflection_failure(unique_runtime_key FLECHA-S0082)
add_behavior_reflection_failure(unique_type FLECHA-S0082)
add_behavior_reflection_failure(unique_value FLECHA-S0082)
add_behavior_reflection_failure(unique_defer FLECHA-S0082)
add_behavior_reflection_failure(unique_arity FLECHA-S0082)
add_behavior_reflection_failure(visibility_arity FLECHA-S0082)
add_behavior_reflection_failure(require_private FLECHA-S0088)
add_behavior_reflection_failure(require_target FLECHA-S0088)
add_behavior_reflection_failure(require_runtime FLECHA-S0082)
add_behavior_reflection_failure(require_message FLECHA-S0082)
add_behavior_reflection_failure(require_guard FLECHA-S0081)
add_behavior_reflection_failure(require_value FLECHA-S0082)
add_behavior_reflection_failure(require_arity FLECHA-S0082)
add_behavior_reflection_failure(require_condition_type FLECHA-S0082)
add_behavior_reflection_failure(require_message_type FLECHA-S0082)
add_behavior_reflection_failure(require_loop FLECHA-S0081)

# LANG-04: execute each positive fixture through the ordinary interface ABI.
foreach(fixture borrow composition type_queries reader_protocol runtime_loops field_transfers owned_slice_patterns derived_constraints
        derived_constraints_generated enum field_only_empty field_validation generic generic_methods
        library_json mutable overloads private_fields protected recursion structure suppression variadic)
    add_test(NAME BehaviorExpansion.runtime_${fixture}
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/behaviors/expansion/${fixture}.fl
            -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/behavior_${fixture}_test
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_behavior_runtime.cmake)
endforeach()
foreach(fixture modules composite_modules shorthand_modules)
    add_test(NAME BehaviorExpansion.runtime_${fixture}
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/behaviors/expansion/${fixture}/main.fl
            -DFLECHA_ROOT=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/behaviors/expansion/${fixture}
            -DFLECHA_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/behavior_${fixture}_test
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_behavior_runtime.cmake)
endforeach()
function(add_behavior_expansion_failure fixture code)
    add_test(NAME BehaviorExpansion.reject_${fixture}
        COMMAND ${CMAKE_COMMAND}
            -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
            -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/behaviors/expansion/invalid/${fixture}.fl
            -DEXPECTED_DIAGNOSTIC=${code}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
endfunction()
add_behavior_expansion_failure(atomic FLECHA-S0011)
add_behavior_expansion_failure(body_allocation FLECHA-S0048)
add_behavior_expansion_failure(body_borrow FLECHA-S0029)
add_behavior_expansion_failure(body_move FLECHA-S0046)
add_behavior_expansion_failure(body_type FLECHA-S0011)
add_behavior_expansion_failure(body_unknown FLECHA-S0002)
add_behavior_expansion_failure(body_unsafe FLECHA-S0025)
add_behavior_expansion_failure(borrow_contract FLECHA-S0065)
add_behavior_expansion_failure(duplicate_provider FLECHA-S0079)
add_behavior_expansion_failure(explicit_collision FLECHA-S0079)
add_behavior_expansion_failure(final FLECHA-S0078)
add_behavior_expansion_failure(generic_field FLECHA-S0003)
add_behavior_expansion_failure(horizontal FLECHA-S0079)
add_behavior_expansion_failure(interface_metadata FLECHA-S0018)
add_behavior_expansion_failure(missing FLECHA-S0065)
add_behavior_expansion_failure(missing_before_body FLECHA-S0065)
add_behavior_expansion_failure(missing_override FLECHA-S0065)
add_behavior_expansion_failure(no_propagation FLECHA-S0018)
add_behavior_expansion_failure(parameters FLECHA-S0065)
add_behavior_expansion_failure(receiver FLECHA-S0065)
add_behavior_expansion_failure(related FLECHA-S0079)
add_behavior_expansion_failure(return_contract FLECHA-S0065)
add_behavior_expansion_failure(shared FLECHA-S0079)
add_behavior_expansion_failure(variadic_cycle FLECHA-S0062)
add_behavior_expansion_failure(variadic_shape FLECHA-S0065)
add_behavior_expansion_failure(vertical FLECHA-S0065)
add_behavior_expansion_failure(body_initialization FLECHA-S0021)

add_behavior_expansion_failure(constraint_interface_metadata FLECHA-S0054)
add_behavior_expansion_failure(constraint_no_propagation FLECHA-S0054)
add_behavior_expansion_failure(constraint_invalid_metadata FLECHA-S0069)
add_behavior_expansion_failure(constraint_requirement FLECHA-S0088)
add_behavior_expansion_failure(constraint_missing_method FLECHA-S0065)

add_behavior_reflection_failure(type_query_unknown FLECHA-S0054)

add_behavior_reflection_failure(runtime_unique FLECHA-S0081)
add_behavior_reflection_failure(runtime_const_write FLECHA-S0005)
add_behavior_reflection_failure(runtime_closure FLECHA-S0081)
add_behavior_reflection_failure(runtime_borrow_conflict FLECHA-S0029)
add_behavior_reflection_failure(runtime_move_twice FLECHA-S0046)

add_test(NAME AsyncFixtures.checked_results_execute
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/async/checked.fl
        -DEXPECTED_EXIT=126
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_checked_async.cmake)
add_test(NAME AsyncFixtures.reject_unchecked_value
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/async/unchecked.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0021
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME AsyncFixtures.reject_unsupported_async_extern
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/async/unsupported_extern.fl
        -DEXPECTED_DIAGNOSTIC=FLECHA-S0090
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_single_diagnostic.cmake)
add_test(NAME AsyncFixtures.forwarding_executes
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/async/forwarding.fl
        -DEXPECTED_EXIT=42
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_checked_async.cmake)
add_test(NAME AsyncFixtures.synchronous_foreign_interop_executes
    COMMAND ${CMAKE_COMMAND}
        -DFLECHA_COMPILER=$<TARGET_FILE:flecha>
        -DFLECHA_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/async/foreign_interop.fl
        -DEXPECTED_EXIT=42
        -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_checked_async.cmake)
