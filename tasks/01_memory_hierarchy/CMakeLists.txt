# Exercise 1: memory hierarchy. Every src/<name>.c is a separate test, test_<name>:
# `make build test=test_<name> test_path=...` builds it, `make run test=test_<name>` runs it.

file(GLOB EX1_SRCS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/src/*.c)

foreach(src ${EX1_SRCS})
    get_filename_component(name ${src} NAME_WE)
    set(TEST_NAME test_${name})

    add_executable(${TEST_NAME} src/${src})
    target_include_directories(${TEST_NAME} PUBLIC include)
    # -mllvm=--hwloops-disable: the CORE-V hardware loops of this clang can produce wrong code after
    # a loop (see tasks/02_compute_engines/CMakeLists.txt).
    target_compile_options(${TEST_NAME} PRIVATE -O2 -mllvm=--hwloops-disable)
    target_link_libraries(${TEST_NAME} PUBLIC runtime hal mglib)

    # Disassembly next to the binary (used by `make run_profiling` to name the functions)
    add_custom_command(
        TARGET ${TEST_NAME}
        POST_BUILD
        COMMAND ${CMAKE_OBJDUMP} -dhS ${OBJDUMP_ARCH_FLAGS} $<TARGET_FILE:${TEST_NAME}> > $<TARGET_FILE:${TEST_NAME}>.s)
endforeach()
