extern "C" __global__ void rt_mlir_cuda_compile_smoke(float* output) {
  if (threadIdx.x == 0) {
    output[0] = 1.0F;
  }
}
