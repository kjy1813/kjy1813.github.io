cmake_minimum_required(VERSION 3.24)
set(CMAKE_CUDA_ARCHITECTURES 87 CACHE STRING "Jetson AGX Orin CUDA architecture")
project(RTMLIRKernelM1 LANGUAGES CXX CUDA)

include(CTest)
find_package(CUDAToolkit 13.2 REQUIRED)

add_library(rtmlir_kernels STATIC
  kernels/reference/contracts.cpp
  kernels/reference/gemm_naive.cu
  kernels/reference/gemm_rows_sliced.cu
  kernels/reference/gemm_rows_tiled.cu
  kernels/reference/gemm_tiled.cu
  kernels/reference/vector_add.cu
)
target_include_directories(rtmlir_kernels PUBLIC kernels/include)
target_compile_features(rtmlir_kernels PUBLIC cxx_std_17 cuda_std_17)
target_link_libraries(rtmlir_kernels PUBLIC CUDA::cudart)

add_executable(rtmlir_host_contracts kernels/tests/host_contracts.cpp)
target_link_libraries(rtmlir_host_contracts PRIVATE rtmlir_kernels)
if(BUILD_TESTING)
  add_test(NAME host_contracts COMMAND rtmlir_host_contracts)
endif()

add_executable(rtmlir_cuda_correctness kernels/tests/cuda_correctness.cpp)
target_link_libraries(rtmlir_cuda_correctness PRIVATE rtmlir_kernels)

add_library(rtmlir_runtime STATIC
  runtime/logical_replay.cpp
  runtime/serial_dispatcher.cpp
)
target_include_directories(rtmlir_runtime PUBLIC runtime/include)
target_compile_features(rtmlir_runtime PUBLIC cxx_std_17)

add_executable(rtmlir_scheduler_tests runtime/tests/scheduler_tests.cpp)
target_link_libraries(rtmlir_scheduler_tests PRIVATE rtmlir_runtime)
if(BUILD_TESTING)
  add_test(NAME scheduler_tests COMMAND rtmlir_scheduler_tests)
endif()

add_library(rtmlir_cuda_completion STATIC runtime/cuda_completion.cpp)
target_include_directories(rtmlir_cuda_completion PUBLIC runtime/include)
target_compile_features(rtmlir_cuda_completion PUBLIC cxx_std_17)
target_link_libraries(rtmlir_cuda_completion PUBLIC rtmlir_runtime CUDA::cudart)

add_executable(rtmlir_cuda_completion_tests
  runtime/tests/cuda_completion_tests.cpp)
target_link_libraries(rtmlir_cuda_completion_tests PRIVATE
  rtmlir_cuda_completion)
if(BUILD_TESTING)
  add_test(NAME cuda_completion_tests COMMAND rtmlir_cuda_completion_tests)
endif()

add_executable(rtmlir_cuda_completion_gpu_tests
  runtime/tests/cuda_completion_gpu_tests.cpp)
target_include_directories(rtmlir_cuda_completion_gpu_tests PRIVATE
  kernels/tests)
target_link_libraries(rtmlir_cuda_completion_gpu_tests PRIVATE
  rtmlir_cuda_completion rtmlir_kernels)

add_executable(rtmlir_scheduler_gpu_experiment
  runtime/tests/scheduler_gpu_experiment.cpp
  runtime/tests/gpu_trial_support.cpp
  runtime/tests/priority_stream_trial.cpp
  runtime/tests/scheduler_gpu_trial.cpp)
target_include_directories(rtmlir_scheduler_gpu_experiment PRIVATE
  kernels/tests)
target_link_libraries(rtmlir_scheduler_gpu_experiment PRIVATE
  rtmlir_cuda_completion rtmlir_kernels)
