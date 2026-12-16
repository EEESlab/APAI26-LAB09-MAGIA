# Exercise 2: one test per file in src/ (src/ex2_1_offload.c -> test_ex2_1_offload).
#
# Every test embeds the same two task binaries: the PULP cluster tasks of pulp_task/ and the Spatz
# tasks of spatz_task/, plus the Spatz fp16 GEMM of the SDK (tests/spatz_on_magia/onnx_gemm).

set(ONNX_GEMM_DIR ${CMAKE_SOURCE_DIR}/tests/spatz_on_magia/onnx_gemm)

# The CORE-V hardware loops of this clang miscompile code that follows a loop: the compiler assumes
# that the loop leaves its count register at 0 (as a software count-down loop would), but the
# hardware loop does not change it. A 0 that the code reuses from that register is then the trip
# count instead. Hardware loops are turned off for the code of this exercise (CV32 and PULP).
list(APPEND PULP_COMPILE_FLAGS "-mllvm=--hwloops-disable")

add_pulp_task(
    TEST_NAME ex2_pulp
    TASK_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/pulp_task/empty_pulp_task.c
        ${CMAKE_CURRENT_SOURCE_DIR}/pulp_task/fork_empty_pulp_task.c
        ${CMAKE_CURRENT_SOURCE_DIR}/pulp_task/gemm_pulp_task.c
        ${CMAKE_CURRENT_SOURCE_DIR}/pulp_task/relu_pulp_task.c
    INCLUDE_DIRS
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

add_spatz_task(
    TEST_NAME ex2_spatz
    FIRST_TASK_NAME empty_spatz_task
    TASK_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/spatz_task/empty_spatz_task.c
        ${ONNX_GEMM_DIR}/spatz_task/onnx_gemm_task.c
    INCLUDE_DIRS
        ${ONNX_GEMM_DIR}/include
)

file(GLOB EX2_SRCS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/src/*.c)
foreach(src ${EX2_SRCS})
    get_filename_component(name ${src} NAME_WE)
    set(TEST_NAME test_${name})
    add_cv32_executable_with_pulp_and_spatz(
        TARGET_NAME     ${TEST_NAME}
        SPATZ_TEST_NAME ex2_spatz
        PULP_TEST_NAME  ex2_pulp
        SOURCES         ${CMAKE_CURRENT_SOURCE_DIR}/src/${src}
        INCLUDE_DIRS
            ${CMAKE_CURRENT_SOURCE_DIR}/include
            ${ONNX_GEMM_DIR}/include
    )
    target_link_libraries(${TEST_NAME} PUBLIC mglib)
    # Spatz boots from a ROM image built by its own target: `make build test=...` builds only the
    # test and what it depends on, so without this the ROM is missing and Spatz never starts.
    add_dependencies(${TEST_NAME} spatz_bootrom)
endforeach()
