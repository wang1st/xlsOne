add_executable(xlsone_core_tests
    test_core.c
)

target_link_libraries(xlsone_core_tests PRIVATE xlsone_core)
target_include_directories(
    xlsone_core_tests
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../src"
)
target_compile_definitions(xlsone_core_tests PRIVATE
    XLSONE_REPOSITORY_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../.."
    XLSONE_TEST_OUTPUT_DIR="${CMAKE_CURRENT_BINARY_DIR}"
)

if(MSVC)
    target_compile_options(xlsone_core_tests PRIVATE /W4)
    if(XLSONE_C_WARNINGS_AS_ERRORS)
        target_compile_options(xlsone_core_tests PRIVATE /WX)
    endif()
else()
    target_compile_options(xlsone_core_tests PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Wconversion
        -Wshadow
    )
    if(XLSONE_C_WARNINGS_AS_ERRORS)
        target_compile_options(xlsone_core_tests PRIVATE -Werror)
    endif()
endif()

add_test(NAME xlsone_core_tests COMMAND xlsone_core_tests)

add_executable(xlsone_i18n_tests
    test_i18n.c
)
target_link_libraries(xlsone_i18n_tests PRIVATE xlsone_i18n)
if(MSVC)
    target_compile_options(xlsone_i18n_tests PRIVATE /W4)
    if(XLSONE_C_WARNINGS_AS_ERRORS)
        target_compile_options(xlsone_i18n_tests PRIVATE /WX)
    endif()
else()
    target_compile_options(xlsone_i18n_tests PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Wconversion
        -Wshadow
    )
    if(XLSONE_C_WARNINGS_AS_ERRORS)
        target_compile_options(xlsone_i18n_tests PRIVATE -Werror)
    endif()
endif()
add_test(NAME xlsone_i18n_tests COMMAND xlsone_i18n_tests)

add_executable(
    xlsone_drop_paths_tests
    test_drop_paths.c
    ../app/drop_paths.c
)
target_include_directories(
    xlsone_drop_paths_tests
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../app"
)
if(MSVC)
    target_compile_options(xlsone_drop_paths_tests PRIVATE /W4)
    if(XLSONE_C_WARNINGS_AS_ERRORS)
        target_compile_options(xlsone_drop_paths_tests PRIVATE /WX)
    endif()
else()
    target_compile_options(xlsone_drop_paths_tests PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Wconversion
        -Wshadow
    )
    if(XLSONE_C_WARNINGS_AS_ERRORS)
        target_compile_options(xlsone_drop_paths_tests PRIVATE -Werror)
    endif()
endif()
add_test(NAME xlsone_drop_paths_tests COMMAND xlsone_drop_paths_tests)

add_executable(
    xlsone_sheet_tabs_tests
    test_sheet_tabs.c
    ../app/sheet_tabs.c
)
target_include_directories(
    xlsone_sheet_tabs_tests
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../app"
)
if(MSVC)
    target_compile_options(xlsone_sheet_tabs_tests PRIVATE /W4)
    if(XLSONE_C_WARNINGS_AS_ERRORS)
        target_compile_options(xlsone_sheet_tabs_tests PRIVATE /WX)
    endif()
else()
    target_compile_options(xlsone_sheet_tabs_tests PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Wconversion
        -Wshadow
    )
    if(XLSONE_C_WARNINGS_AS_ERRORS)
        target_compile_options(xlsone_sheet_tabs_tests PRIVATE -Werror)
    endif()
endif()
add_test(NAME xlsone_sheet_tabs_tests COMMAND xlsone_sheet_tabs_tests)

add_executable(
    xlsone_source_list_tests
    test_source_list.c
    ../app/source_list.c
)
target_include_directories(
    xlsone_source_list_tests
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../app"
)
if(MSVC)
    target_compile_options(xlsone_source_list_tests PRIVATE /W4)
    if(XLSONE_C_WARNINGS_AS_ERRORS)
        target_compile_options(xlsone_source_list_tests PRIVATE /WX)
    endif()
else()
    target_compile_options(xlsone_source_list_tests PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Wconversion
        -Wshadow
    )
    target_link_libraries(xlsone_source_list_tests PRIVATE m)
    if(XLSONE_C_WARNINGS_AS_ERRORS)
        target_compile_options(xlsone_source_list_tests PRIVATE -Werror)
    endif()
endif()
add_test(NAME xlsone_source_list_tests COMMAND xlsone_source_list_tests)

if(TARGET xlsone_cjson)
    add_executable(
        xlsone_update_checker_tests
        test_update_checker.c
        ../app/update_checker.c
    )
    target_include_directories(
        xlsone_update_checker_tests
        PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/../app"
    )
    target_link_libraries(
        xlsone_update_checker_tests
        PRIVATE xlsone_cjson
    )
    if(MSVC)
        target_compile_options(xlsone_update_checker_tests PRIVATE /W4)
        if(XLSONE_C_WARNINGS_AS_ERRORS)
            target_compile_options(
                xlsone_update_checker_tests PRIVATE /WX
            )
        endif()
    else()
        target_compile_options(
            xlsone_update_checker_tests
            PRIVATE
                -Wall
                -Wextra
                -Wpedantic
                -Wconversion
                -Wshadow
        )
        if(XLSONE_C_WARNINGS_AS_ERRORS)
            target_compile_options(
                xlsone_update_checker_tests PRIVATE -Werror
            )
        endif()
    endif()
    add_test(
        NAME xlsone_update_checker_tests
        COMMAND xlsone_update_checker_tests
    )
endif()

if(TARGET xlsone_cjson
    AND TARGET xlsone_monocypher
    AND XLSONE_LICENSE_PUBLIC_KEY)
    add_executable(
        xlsone_license_tests
        test_license.c
        ../app/license_manager.c
    )
    target_include_directories(
        xlsone_license_tests
        PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/../app"
    )
    target_compile_definitions(
        xlsone_license_tests
        PRIVATE
            XLSONE_LICENSE_PUBLIC_KEY="${XLSONE_LICENSE_PUBLIC_KEY}"
    )
    target_link_libraries(
        xlsone_license_tests
        PRIVATE
            xlsone_cjson
            xlsone_monocypher
    )
    if(MSVC)
        target_compile_options(xlsone_license_tests PRIVATE /W4)
        if(XLSONE_C_WARNINGS_AS_ERRORS)
            target_compile_options(xlsone_license_tests PRIVATE /WX)
        endif()
    else()
        target_compile_options(
            xlsone_license_tests
            PRIVATE
                -Wall
                -Wextra
                -Wpedantic
                -Wconversion
                -Wshadow
        )
        target_link_libraries(xlsone_license_tests PRIVATE m)
        if(XLSONE_C_WARNINGS_AS_ERRORS)
            target_compile_options(xlsone_license_tests PRIVATE -Werror)
        endif()
    endif()
    add_test(NAME xlsone_license_tests COMMAND xlsone_license_tests)
endif()

add_executable(xlsone_ai_core_tests test_ai_core.c)
target_link_libraries(xlsone_ai_core_tests PRIVATE xlsone_core)
add_test(NAME xlsone_ai_core_tests COMMAND xlsone_ai_core_tests)
file(READ "${XLSONE_RULES_FILE}" XLSONE_BASE_TEST_RULES)
string(JSON XLSONE_TEST_RULES SET "${XLSONE_BASE_TEST_RULES}" policy decisions 3 action "\"review\"")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/aggregation-override.json" "${XLSONE_TEST_RULES}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/aggregation-invalid.json" "{\"schema\":999}")
add_test(NAME xlsone_rules_override_tests COMMAND xlsone_ai_core_tests --external-rules)
set_tests_properties(xlsone_rules_override_tests PROPERTIES ENVIRONMENT
    "XLSONE_RULES_FILE=${CMAKE_CURRENT_BINARY_DIR}/aggregation-override.json")
add_test(NAME xlsone_rules_invalid_tests COMMAND xlsone_ai_core_tests --invalid-rules)
set_tests_properties(xlsone_rules_invalid_tests PROPERTIES ENVIRONMENT
    "XLSONE_RULES_FILE=${CMAKE_CURRENT_BINARY_DIR}/aggregation-invalid.json")

add_executable(xlsone_ai_assist_tests test_ai_assist.c)
target_link_libraries(xlsone_ai_assist_tests PRIVATE xlsone_ai)
add_test(NAME xlsone_ai_assist_tests COMMAND xlsone_ai_assist_tests)
add_library(xlsone_ai_connection_test_backend STATIC ../app/ai_connection.c)
target_compile_definitions(xlsone_ai_connection_test_backend PUBLIC XLSONE_AI_TESTING=1)
target_include_directories(xlsone_ai_connection_test_backend PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/../app")
target_link_libraries(xlsone_ai_connection_test_backend PUBLIC xlsone_ai CURL::libcurl)
if(APPLE)
    target_link_libraries(xlsone_ai_connection_test_backend PRIVATE "-framework Security" "-framework CoreFoundation")
elseif(WIN32)
    target_link_libraries(xlsone_ai_connection_test_backend PRIVATE advapi32)
endif()
add_executable(xlsone_ai_connection_tests test_ai_connection.c)
target_link_libraries(xlsone_ai_connection_tests PRIVATE xlsone_ai_connection_test_backend)
add_test(NAME xlsone_ai_connection_tests COMMAND xlsone_ai_connection_tests)

if(TARGET xlsone_app)
    get_target_property(XLSONE_APP_TEST_SOURCES xlsone_app SOURCES)
    set(XLSONE_AI_WORKSPACE_SOURCES test_ai_workspace.c)
    foreach(source IN LISTS XLSONE_APP_TEST_SOURCES)
        if(source MATCHES "\\.c$" AND NOT source STREQUAL "main.c")
            list(APPEND XLSONE_AI_WORKSPACE_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/../app/${source}")
        endif()
    endforeach()
    add_executable(xlsone_ai_workspace_tests ${XLSONE_AI_WORKSPACE_SOURCES})
    target_include_directories(xlsone_ai_workspace_tests SYSTEM PRIVATE "$<TARGET_PROPERTY:xlsone_app,INCLUDE_DIRECTORIES>")
    get_target_property(XLSONE_AI_WORKSPACE_LIBRARIES xlsone_app LINK_LIBRARIES)
    list(REMOVE_ITEM XLSONE_AI_WORKSPACE_LIBRARIES xlsone_ai_connection)
    target_link_libraries(xlsone_ai_workspace_tests PRIVATE ${XLSONE_AI_WORKSPACE_LIBRARIES} xlsone_ai_connection_test_backend)
    target_compile_definitions(xlsone_ai_workspace_tests PRIVATE XLSONE_AI_TESTING=1 XLSONE_VERSION="test")
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/ai-state-fixtures")
    add_test(NAME xlsone_ai_workspace_tests COMMAND xlsone_ai_workspace_tests)
    set_tests_properties(xlsone_ai_workspace_tests PROPERTIES ENVIRONMENT "XLSONE_AI_TEST_DIRECTORY=${CMAKE_CURRENT_BINARY_DIR}/ai-state-fixtures")
endif()
if(TARGET xlsone_ai_workspace_tests)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
        add_test(NAME xlsone_ai_mock_service_tests
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_ai_mock_service.py"
                "$<TARGET_FILE:xlsone_ai_connection_tests>" "$<TARGET_FILE:xlsone_ai_workspace_tests>")
        set_tests_properties(xlsone_ai_mock_service_tests PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
    endif()
endif()
add_executable(xlsone_ai_xlsx_tests test_ai_xlsx.c)
target_link_libraries(xlsone_ai_xlsx_tests PRIVATE xlsone_core)
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_test(NAME xlsone_ai_xlsx_roundtrip_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_ai_xlsx.py" "$<TARGET_FILE:xlsone_ai_xlsx_tests>")
endif()

if(APPLE AND TARGET xlsone_app AND Python3_Interpreter_FOUND)
    add_test(NAME xlsone_macos_bundle_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_macos_bundle.py" "${CMAKE_BINARY_DIR}")
    set_tests_properties(xlsone_macos_bundle_tests PROPERTIES TIMEOUT 40 RUN_SERIAL TRUE)
endif()

if(TARGET xlsone_ai_workspace_tests)
    add_test(NAME xlsone_ai_key_editor_tests COMMAND xlsone_ai_workspace_tests --key-editor-smoke)
    set_tests_properties(xlsone_ai_key_editor_tests PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy")
endif()

if(TARGET xlsone_ai_workspace_tests AND Python3_Interpreter_FOUND)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/partial-export-state")
    add_test(NAME xlsone_partial_export_tests COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/test_partial_export.py" "$<TARGET_FILE:xlsone_ai_workspace_tests>")
    set_tests_properties(xlsone_partial_export_tests PROPERTIES ENVIRONMENT
        "XLSONE_AI_TEST_DIRECTORY=${CMAKE_CURRENT_BINARY_DIR}/partial-export-state")
endif()

if(TARGET xlsone_ai_workspace_tests)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/optional-sheet-state")
    add_test(NAME xlsone_optional_sheet_ai_tests COMMAND xlsone_ai_workspace_tests --optional-sheet)
    set_tests_properties(xlsone_optional_sheet_ai_tests PROPERTIES ENVIRONMENT
        "XLSONE_AI_TEST_DIRECTORY=${CMAKE_CURRENT_BINARY_DIR}/optional-sheet-state")
endif()

if(TARGET xlsone_ai_workspace_tests AND Python3_Interpreter_FOUND)
    add_test(NAME xlsone_operations_regression_tests COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/test_operations_regression.py" "$<TARGET_FILE:xlsone_ai_workspace_tests>")
endif()

if(TARGET xlsone_ai_workspace_tests)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/manual-review-state")
    add_test(NAME xlsone_manual_ai_review_tests COMMAND xlsone_ai_workspace_tests --manual-review)
    set_tests_properties(xlsone_manual_ai_review_tests PROPERTIES ENVIRONMENT
        "XLSONE_AI_TEST_DIRECTORY=${CMAKE_CURRENT_BINARY_DIR}/manual-review-state")
endif()

if(TARGET xlsone_ai_workspace_tests)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/inline-ai-state")
    add_test(NAME xlsone_inline_ai_tests COMMAND xlsone_ai_workspace_tests --inline-identify)
    set_tests_properties(xlsone_inline_ai_tests PROPERTIES ENVIRONMENT
        "XLSONE_AI_TEST_DIRECTORY=${CMAKE_CURRENT_BINARY_DIR}/inline-ai-state")
endif()

if(TARGET xlsone_ai_workspace_tests)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/batch-evidence-state")
    set(xlsone_samples "${CMAKE_CURRENT_SOURCE_DIR}/../../samples/monthly-report-sample-v1.1")
    add_test(NAME xlsone_batch_evidence_tests COMMAND xlsone_ai_workspace_tests --batch-evidence
        "${xlsone_samples}/01-operations-team-1-june-2026.xlsx"
        "${xlsone_samples}/02-operations-team-2-june-2026.xlsx"
        "${xlsone_samples}/03-operations-team-3-june-2026.xlsx")
    set_tests_properties(xlsone_batch_evidence_tests PROPERTIES ENVIRONMENT
        "XLSONE_AI_TEST_DIRECTORY=${CMAKE_CURRENT_BINARY_DIR}/batch-evidence-state")
endif()
