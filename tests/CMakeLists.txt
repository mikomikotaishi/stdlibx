# Find all offline test source files. The online/ subdirectory is handled
# separately below and deliberately excluded here so its network-dependent tests
# are never built or registered with CTest unless explicitly opted into.
file(GLOB_RECURSE TEST_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
file(GLOB_RECURSE ONLINE_TEST_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/online/*.cpp")
if(ONLINE_TEST_SOURCES)
    list(REMOVE_ITEM TEST_SOURCES ${ONLINE_TEST_SOURCES})
endif()

if(STDLIBX_BUILD_ONLINE_TESTS AND ONLINE_TEST_SOURCES)
    message(STATUS "Online tests enabled: adding ${CMAKE_CURRENT_SOURCE_DIR}/online")
    list(APPEND TEST_SOURCES ${ONLINE_TEST_SOURCES})
endif()

# Create an executable for each test file
foreach(TEST_SOURCE ${TEST_SOURCES})
    # Get the filename without extension
    get_filename_component(TEST_NAME ${TEST_SOURCE} NAME_WE)
    
    # Create executable
    add_executable(${TEST_NAME} ${TEST_SOURCE})
    
    target_link_libraries(${TEST_NAME} PRIVATE stdlibx)

    # Route contract violations into the framework instead of terminating the
    # test process (a no-op when the toolchain has no contract support).
    if(TARGET stdlibx_test_contracts)
        target_link_libraries(${TEST_NAME} PRIVATE stdlibx_test_contracts)
    endif()

    # Force test to wait for stdx and its dependencies to be completely built
    add_dependencies(${TEST_NAME} stdlibx::stdx)
    
    # Set C++ standard and properties
    set_target_properties(${TEST_NAME} PROPERTIES
        CXX_STANDARD ${STDLIBX_CXX_STANDARD}
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
    )

    # Serialize the heavy stdexec-coroutine consumer TUs against each other to
    # dodge the clang-22 concurrent-module-AST-reader crash (see top CMakeLists).
    if(TEST_NAME MATCHES "^(FlowTest|ExecTaskTest|ExecAsyncTest)$")
        set_target_properties(${TEST_NAME} PROPERTIES JOB_POOL_COMPILE stdexec_serial)
    endif()

    # Configure as a C++ module target if the function is available
    if(COMMAND configure_cpp_module_target)
        configure_cpp_module_target(${TEST_NAME})
    endif()
    
    # Add sanitizers if enabled
    if(COMMAND add_sanitizers)
        add_sanitizers(${TEST_NAME})
    endif()

    # Add to CTest. Run from the project root so tests that reference bundled
    # fixtures by relative path (e.g. ProcessTest's tests/scripts/*.py) resolve
    # them the same way they would when launched by hand from the repo root.
    add_test(NAME ${TEST_NAME} COMMAND ${TEST_NAME} WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
    
    message(STATUS "Added test executable: ${TEST_NAME}")
endforeach()

# Optional: Add a custom target to build all tests
add_custom_target(build_all_tests 
    DEPENDS ${TEST_SOURCES}
    COMMENT "Building all test executables"
)
