# Exercise 4b: test_flat_attn, from flat_attn_naive.mgc. Adapted from
# magia-sdk/tests/magia/mgc/flat_attn_naive/CMakeLists.txt: the data (include/test.h, 3.8 MB) and
# the L1 kernels (src/kernels.c) are the SDK's; the kernel, its header and the test are generated
# here by mgc (src/mgc_flat_attn_naive.c, include/mgc_flat_attn_naive.h, src/test.c).
set(TEST_NAME test_flat_attn)
set(SDK_TEST_DIR ${CMAKE_SOURCE_DIR}/tests/magia/mgc/flat_attn_naive)
set(SDK_KERNEL_DIR ${CMAKE_SOURCE_DIR}/kernels/mgc_kernels/flat_attn_naive)
set(KERNELS_DIR ${CMAKE_SOURCE_DIR}/kernels)

# The Spatz kernels called by src/kernels.c, all in one Spatz binary
set(SPATZ_KERNELS add exp expminus max memset mul mul_broadcast reducemax reducesum rowdiv rowscale sub)
set(SPATZ_TASK_SRCS)
set(SPATZ_KERNEL_SRCS)
set(SPATZ_KERNEL_INCS ${KERNELS_DIR}/common)
foreach(K ${SPATZ_KERNELS})
  list(APPEND SPATZ_TASK_SRCS ${KERNELS_DIR}/${K}/fp16/spatz/spatz_task/${K}_fp16_spatz_task.c)
  list(APPEND SPATZ_KERNEL_SRCS ${KERNELS_DIR}/${K}/fp16/spatz/src/${K}_fp16_spatz.c)
  list(APPEND SPATZ_KERNEL_INCS ${KERNELS_DIR}/${K}/fp16/spatz/include)
endforeach()
add_spatz_task(
  TEST_NAME flat_attn_naive_spatz # the name src/kernels.c expects
  TASK_SOURCES ${SPATZ_TASK_SRCS}
  FIRST_TASK_NAME add_fp16_spatz_task
  INCLUDE_DIRS ${SPATZ_KERNEL_INCS}
)

# Each kernel source includes its own <kernel>_task_bin.h: point them all to the shared header,
# without redefining the binary array (defined once, in src/kernels.c).
set(SPATZ_SHIM_DIR ${CMAKE_CURRENT_BINARY_DIR}/spatz_shim)
foreach(K ${SPATZ_KERNELS})
  file(WRITE ${SPATZ_SHIM_DIR}/${K}_fp16_spatz_task_bin.h
       "#define SPATZ_BINARY_NO_DEFINE\n#include \"flat_attn_naive_spatz_task_bin.h\"\n")
endforeach()
get_filename_component(SPATZ_HEADER_DIR ${flat_attn_naive_spatz_SPATZ_HEADER} DIRECTORY)

add_executable(${TEST_NAME} src/test.c src/mgc_flat_attn_naive.c ${SDK_KERNEL_DIR}/src/kernels.c
                            ${SPATZ_KERNEL_SRCS})
add_dependencies(${TEST_NAME} ${flat_attn_naive_spatz_SPATZ_TARGET} spatz_bootrom)
# include/ first: the generated mgc_flat_attn_naive.h, not the SDK's
target_include_directories(${TEST_NAME} PUBLIC include ${SDK_TEST_DIR}/include)
target_include_directories(${TEST_NAME} PRIVATE ${SPATZ_KERNEL_INCS} ${SPATZ_HEADER_DIR})
set_source_files_properties(${SPATZ_KERNEL_SRCS} PROPERTIES INCLUDE_DIRECTORIES ${SPATZ_SHIM_DIR})

# As in the SDK test. --allow-multiple-definition: io.c's libc stubs are compiled both here and in
# libeu_lib.a (identical source).
target_compile_options(${TEST_NAME} PRIVATE -O3 -flto -mllvm=--hwloops-disable)
target_link_options(${TEST_NAME} PRIVATE -flto -Wl,--allow-multiple-definition)
target_link_libraries(${TEST_NAME} PUBLIC runtime mglib)

add_custom_command(
    TARGET ${TEST_NAME}
    POST_BUILD
    COMMAND ${CMAKE_OBJDUMP} -dhS ${OBJDUMP_ARCH_FLAGS} $<TARGET_FILE:${TEST_NAME}> > $<TARGET_FILE:${TEST_NAME}>.s)
