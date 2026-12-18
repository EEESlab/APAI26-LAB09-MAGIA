# Exercise 4a: test_stream_gemm. Only src/main.c is compiled: it includes src/stream_gemm.c, which
# mgc generates from stream_gemm.mgc.
set(TEST_NAME test_stream_gemm)

add_executable(${TEST_NAME} src/main.c)
target_include_directories(${TEST_NAME} PUBLIC include src)
# -mllvm=--hwloops-disable: the CORE-V hardware loops of this clang can produce wrong code after a
# loop (see tasks/02_compute_engines/CMakeLists.txt).
target_compile_options(${TEST_NAME} PRIVATE -O2 -mllvm=--hwloops-disable)
target_link_libraries(${TEST_NAME} PUBLIC runtime hal mglib)

# Disassembly next to the binary (used by `make run_profiling` to name the functions)
add_custom_command(
    TARGET ${TEST_NAME}
    POST_BUILD
    COMMAND ${CMAKE_OBJDUMP} -dhS ${OBJDUMP_ARCH_FLAGS} $<TARGET_FILE:${TEST_NAME}> > $<TARGET_FILE:${TEST_NAME}>.s)
