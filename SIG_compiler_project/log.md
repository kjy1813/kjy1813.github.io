# Project Log

## 2026-12-03 12:00 KST — M0/M1 progress (Hephaestus)

- M0: recorded the live AGX Orin / L4T 39.2.1 / Ubuntu 24.04.4 / CUDA 13.2.86 environment, feasibility limits, and preliminary related-work risks. No host package, kernel, power, boot, or firmware settings were changed.
- Container: built and started `rt-mlir-dev:ubuntu24.04-cuda13.2` using a pinned Ubuntu 24.04 ARM64 base and read-only host CUDA mount. The existing `aisa-vla-orin` container was left running.
- M1 code: implemented K0 vector add, K1 naive GEMM, K2 tiled GEMM, and K3 full-K output-row slicing, with host-side input/range contracts and a deterministic CPU-reference correctness harness.
- Verified inside the project container: CMake configure/build succeeded for `sm_87`; host contract CTest passed 1/1; `cuobjdump` found four `sm_87` cubins; CLI help and invalid-option behavior were checked.
- Not run: CUDA Runtime device query, any GPU kernel/correctness test, Compute Sanitizer, Nsight trace, or performance benchmark. The `--gpu` test option remains disabled operationally until a safe GPU window is available because `aisa-vla-orin` is active.
- Current status: M1 is **not complete**; numerical correctness on-device, scheduling boundary behavior, event/CPU timing, and baseline measurements remain open. LLVM/MLIR version selection and NVVM compatibility are also open.
- Storage status: project files are in `SIG_compiler_project/` in the local website checkout but are not yet committed/published. This log entry alone is being published; unrelated website changes are excluded.

---

# RT-MLIR M1 독립 코드 리뷰

**검토 결론: K0~K3의 정상 입력에 대한 인덱싱과 K2의 Shared Memory 동기화에서는 확정적인 결함을 발견하지 못했어. K3의 행 분할 수식도 올바르게 작성되어 있어.**

하지만 현재 M1에는 **입력 계약의 안전성 문제, 성능 비교의 공정성 위험, 실행 및 스케줄링 검증 공백**이 남아 있어. 이 문제들을 해결하기 전에는 M1 완료나 GPU 정확성 확보를 선언하면 안 돼.

첨부된 \`RT_MLIR_review_handoff_2026-12-03.zip\`의 실제 소스, CMake, Docker 설정, 명세서, 선행연구 검토 문서를 읽었어. 아래 줄 번호는 ZIP 내부 원본 파일 기준이야.

이번 리뷰에서는 **GPU Kernel 실행, CUDA Runtime 조회, 벤치마크, Compute Sanitizer를 수행하지 않았고 프로젝트 파일이나 로그도 수정하지 않았어.**

## 1. 발견 사항 — 심각도 순

### Finding 1. M1의 핵심인 GPU Scheduling 실험이 아직 존재하지 않음

**BLOCKER · 미구현**

**관련 위치**

- \`kernels/tests/cuda_correctness.cpp:125–138\`
- \`kernels/tests/cuda_correctness.cpp:76–86\`
- \`docs/M1_plan.md:42–60\`
- \`RT_MLIR_AGX_Orin_Unified_Project_Spec_v3.md:1714–1724\`

현재 K3 테스트는 모든 Slice를 동일한 기본 CUDA Stream에 연속 제출한 다음, 마지막에 동기화하고 결과를 비교하는 구조야.

\`\`\`cpp
for (int slice = 0; slice < slice_count; ++slice) {
    // ...
    launch_gemm_rows(view, {row_begin, row_end}, nullptr);
}
\`\`\`

**문제 발생 조건:** 이 코드를 GPU Scheduling 실험의 근거로 사용하려는 경우.

**영향:** Kernel을 여러 개로 분할했다는 것은 확인할 수 있어도, 그 사이에 들어온 High-Priority(HP) 요청을 우선 실행할 수 있다는 사실은 확인할 수 없어. 현재는 Request Queue, HP/LP Workload, Scheduler, 요청 도착시간 측정이 없기 때문이야.

CUDA Stream Priority도 이미 실행 중인 작업의 선점을 보장하지 않아.

**최소 수정 방안:** 정확성 테스트는 그대로 유지하고, 별도의 Scheduling 실험 프로그램을 개발해야 해. 먼저 LP Slice를 하나 제출하고 완료를 확인한 후 HP 대기열을 다시 검사하는 단일 Dispatcher를 구현해. 동일한 요청 도착 시퀀스로 Unsliced/FIFO, Priority Stream, Fixed Slicing을 비교하는 것이 우선이야.

이것은 현재 K3 코드의 수치 계산 결함이 아니라 **M1 완료를 차단하는 미구현 기능**이야.

### Finding 2. 입력 검증이 실제 메모리 안전성을 보장하지 않음

**HIGH · 잠재 위험**

**관련 위치**

- \`kernels/reference/contracts.cpp:5–29\`
- \`kernels/include/rtmlir/kernels.cuh:7–30\`
- \`kernels/tests/host_contracts.cpp:39–56\`

현재 \`validate_gemm()\`은 포인터가 \`nullptr\`인지, M/N/K가 양수인지만 확인해.

예를 들어 M=37, N=29, K=23인 GEMM에는 A의 851개, B의 667개, C의 1,073개 FP32 원소를 저장할 공간이 필요해.

그런데 현재 API는 실제 버퍼 크기를 전달받지 않기 때문에, 포인터가 유효하더라도 할당 공간이 부족한 경우를 걸러낼 수 없어.

실제로 \`host_contracts.cpp:40–43\`의 \`valid\` 테스트는 각각 원소 하나를 가리키는 Host 포인터를 사용하면서 M=37, N=29, K=23에 대해 \`cudaSuccess\`를 기대해. Host-only 계약 테스트라는 목적에는 부합하지만, **이 성공 반환값은 GPU에서 안전하게 실행할 수 있다는 의미가 아니야.**

**문제 발생 조건:** 크기가 부족한 버퍼, 잘못된 주소, Host 포인터 또는 GEMM 입력과 출력이 중첩되는 포인터가 전달되는 경우.

**영향:** 실행 시 잘못된 메모리 접근, 데이터 훼손 또는 잘못된 연산 결과가 발생할 수 있어. 실제 CUDA 실행이 없으므로 발생 여부는 확인되지 않았어.

**최소 수정 방안:** 검증을 두 계층으로 분리하는 게 좋아.

- Host-only 검증에서는 차원, RowRange, 원소 수 곱셈의 Overflow, 명시된 버퍼 용량을 확인.
- CUDA 실행 전 검증에서는 Device Pointer 및 접근 가능 메모리 여부를 확인하고, GEMM의 입력/출력 중첩을 금지하는 API 계약을 명시.

버퍼 용량 검사는 구조체에 원소 수 또는 Byte Size를 추가해야 가능해. 단, 범위 검사만으로 모든 CUDA 메모리 안전성이 증명되는 것은 아니므로 Compute Sanitizer도 필요해.

### Finding 3. K2와 K3를 성능 비교하면 최적화 효과가 혼재될 위험이 있음

**HIGH · 실험 설계 위험**

**관련 위치**

- \`kernels/reference/gemm_tiled.cu:8–43\`
- \`kernels/reference/gemm_rows_sliced.cu:8–24\`
- \`docs/M1_plan.md:43–49\`

K2는 Shared Memory를 활용하는 16×16 Tiled GEMM이지만, K3는 Naive GEMM에 행 분할을 추가한 형태야.

따라서 K2와 K3의 실행시간을 비교하면 **Tiling 유무와 Slicing 유무가 동시에 달라져**, 성능 변화의 원인을 분리하기 어려워.

특히 K3가 K2보다 느리더라도 이것이 Kernel Slicing의 오버헤드 때문인지, Shared Memory 최적화가 없기 때문인지 구분할 수 없어.

**최소 수정 방안:** 다음 비교를 별도로 구성해야 해.

| 비교 | 목적 |
|---|---|
| K1 Naive vs K3 Naive Sliced | 순수 Row Slicing의 효과 |
| K2 Tiled vs K2-Sliced Tiled | 최적화된 Kernel에서의 Slicing 효과 |
| K2 Tiled vs cuBLAS | 수동 구현 Kernel의 성능 수준 |
| 고정 Slice vs 적응형 Slice | Scheduling 알고리즘 자체의 효과 |

현재 K3는 정확성 검증용 초기 구현으로 적절해. 하지만 최종적인 GPU Scheduling 성능 개선의 근거로 사용하려면 최적화 수준이 일치하는 Baseline이 반드시 필요해.

### Finding 4. 컴파일 성공과 실제 GPU 실행 가능성 사이의 검증 공백

**HIGH · 미검증**

**관련 위치**

- \`CMakeLists.txt:1–17\`
- \`containers/Dockerfile:18–22\`
- \`containers/compose.yaml:5–30\`
- \`reports/m1_kernel_implementation.md:17–39\`

확인된 것은 NVCC가 \`sm_87\` 타깃 코드를 생성했고, 바이너리에서 해당 CUBIN이 발견되었다는 사실이야.

이것만으로는 다음을 보장하지 않아.

- CUDA Runtime의 실제 디바이스 접근 성공
- GPU Driver와 Runtime 라이브러리의 정상 연동
- GPU Kernel 실행 성공
- 수치 정확성 및 메모리 안전성
- GPU Profiling 도구의 동작
- 다른 AGX Orin 환경에서의 동일한 실행 결과

특히 개발 컨테이너는 NVIDIA가 제공하는 해당 L4T 버전의 전용 이미지가 아니라, Ubuntu 24.04 이미지에 Host CUDA Toolkit을 읽기 전용으로 Mount하는 구조야.

**최소 수정 방안:** 기존 연구 작업과 충돌하지 않는 GPU 테스트 환경이 확보되면 Device Query → K0 실행 → K1~K3 정확성 → Sanitizer → Nsight 순서로 단계적으로 검증해야 해.

현재 단계에서는 이 구성을 *컴파일이 가능한 Host 의존적 개발 환경*이라고 설명하는 것이 정확해.

### Finding 5. CUDA Grid Y축 한도를 초과하는 유효 Shape가 존재함

**HIGH · 정적 분석으로 확인된 구현 결함**

**관련 위치**

- \`kernels/reference/gemm_naive.cu:35–38\`
- \`kernels/reference/gemm_tiled.cu:55–57\`
- \`kernels/reference/gemm_rows_sliced.cu:40–44\`
- \`kernels/reference/contracts.cpp:14–21\`

세 GEMM Launch 함수는 행 방향 Grid 크기를 다음과 같이 계산해.

\`\`\`cpp
grid.y = (m - 1) / 16 + 1;
\`\`\`

그런데 Compute Capability 8.7에서 CUDA Grid의 최대 Y차원은 **65,535**야.

따라서 다음 입력을 생각해 볼 수 있어.

\`\`\`text
M = 1,048,561
N = 1
K = 1
\`\`\`

이 경우 필요한 Grid Y 크기는 65,536이야. 입력 크기 자체는 \`validate_gemm()\`을 통과하며, 필요한 배열 용량도 매우 크지 않아. 하지만 CUDA Grid 한도를 초과하므로 정상적으로 Launch할 수 없어.

현재 작은 테스트 Shape에서는 발생하지 않는 결함이야.

**영향:** 유효한 입력을 받았지만 CUDA Kernel Launch가 실패하는 경우가 생겨.

**최소 수정 방안:** \`cudaDeviceProp.maxGridSize\`에 근거한 Grid 크기 검증을 추가하고, 한도를 초과하면 명시적으로 오류를 반환해. 더 근본적으로는 Grid-stride Loop 또는 작업 범위 분할을 지원하면 돼.

GPU 실행은 하지 않았지만, **소스의 Grid 계산식과 CUDA 아키텍처의 명시적 제한을 통해 이 결함은 재현 조건을 특정할 수 있어.**

### Finding 6. FP32 수치 허용오차가 입력 데이터의 크기와 상쇄 오차를 충분히 반영하지 않음

**MEDIUM · 잠재적인 수치 검증 문제**

**관련 위치**

- \`kernels/tests/test_support.hpp:72–85\`
- \`kernels/tests/test_support.hpp:108–137\`

CPU Reference는 \`double\`로 곱셈 결과를 누적한 뒤 최종 결과를 \`float\`로 변환하고 있어. 기준값을 계산하는 방식으로는 타당해.

문제는 다음 허용오차야.

\[
8\epsilon K(1+|C_{\mathrm{ref}}|)
\]

여기서 \(\epsilon\)은 FP32 Machine Epsilon이야.

이 식은 초기 테스트에는 사용할 수 있지만, 두 가지 한계가 있어.

첫째, 결과가 0에 가까운 경우에도 \(8\epsilon K\)만큼의 절대 오차를 허용해. 예를 들어 K=23이면 기준값이 0일 때도 약 \(2.19\times10^{-5}\)의 오차가 통과할 수 있어.

둘째, 큰 양수와 음수가 서로 상쇄되어 최종 결과가 작아진 경우에는 실제 부동소수점 누적 오차가 최종 결과의 크기보다 각 곱셈항의 절댓값 합에 더 크게 영향을 받을 수 있어.

따라서 큰 값과 Cancellation이 포함된 GEMM을 추가하면 이 기준이 과도하게 엄격해지거나 느슨해질 수 있어.

또한 \`test_support.hpp:130–131\`의 \`max_relative_error\`는 분모에 \`tolerance_scale\`을 하한으로 사용하므로, 엄밀한 의미의 최대 상대오차가 아니라 **분모를 제한한 정규화 오차**야.

**최소 수정 방안:**

- K1과 K3는 동일한 FMA 누적 순서를 사용하므로, 서로의 출력이 Bitwise 동일하거나 매우 가깝다는 점을 별도로 검증.
- CPU Double Reference와의 비교에는 \(K\), 입력 크기, \(\sum_k |A_{ik}B_{kj}|\)를 고려한 오차 한계 추가.
- 일반적인 \`atol + rtol × |reference|\` 기준도 보조적으로 사용하고, Near-zero/Cancellation 데이터를 별도 테스트.
- 진정한 상대오차와 현재의 정규화 오차를 서로 다른 이름으로 출력.

**현재 테스트가 실제 GPU에서 통과했는지는 확인되지 않았어.** 허용오차도 아직 실측으로 정당화되지 않았어.

### Finding 7. Slice 개수 및 비정형 Shape의 경계 테스트가 부족함

**MEDIUM · 테스트 공백**

**관련 위치**

- \`kernels/tests/cuda_correctness.cpp:108–139\`
- \`kernels/tests/cuda_correctness.cpp:155–174\`
- \`kernels/tests/host_contracts.cpp:18–75\`

현재 GPU Correctness 테스트에는 \`(37,29,23)\`, \`(17,13,7)\`, \`(5,7,3)\`이 포함되어 있어.

그리고 M=17에 대해 Slice 개수 1/2/4/8/16을 테스트하도록 작성되어 있어. 이 범위 자체는 적절해.

다만 다음 사례가 아직 빠져 있어.

| 추가 테스트 | 검증 목적 |
|---|---|
| M=N=K=1 | 최소 유효 GEMM |
| M=16, 17, 18 | Block 경계 직전/직후 |
| K=1, 15, 16, 17, 31, 32, 33 | Reduction Tile Tail |
| N=1, 15, 16, 17 | 출력 열 Tail |
| M=17, Slice=17 | 모든 Slice가 정확히 한 행 |
| M=17, Slice=18 | 빈 Slice 생성 시의 정책 |
| S=0, S 음수 | Slice 개수 검증 |
| 역전된 RowRange | \`begin > end\` 검증 |
| 최대 Grid 크기 경계 | CUDA Launch 제한 검증 |
| NaN/Inf/Subnormal 입력 | 수치 처리 정책 |

\`run_row_slices()\`는 현재 호출되는 Slice 개수가 모두 유효해서 문제가 없지만, 일반적인 실행 함수로 확장하려면 \`1 ≤ slice_count ≤ M\` 조건을 명시하는 편이 좋아.

특히 현재 Host 계약 테스트는 K3의 **분할 전체가 중첩 없이 출력 범위를 덮는지** 직접 확인하지 않아. 개별 RowRange의 유효성만 검사해.

**최소 수정 방안:** GPU 없이 실행 가능한 Partition Invariant 테스트를 별도로 만들어, 모든 출력 행의 Coverage Count가 정확히 1인지 검사하도록 해.

### Finding 8. CUDA Launch 성공과 Kernel 실행 성공의 구분이 필요함

**MEDIUM · Runtime API 계약 위험**

**관련 위치**

- \`kernels/reference/vector_add.cu:23–27\`
- \`kernels/reference/gemm_naive.cu:35–39\`
- \`kernels/reference/gemm_tiled.cu:55–58\`
- \`kernels/reference/gemm_rows_sliced.cu:40–45\`

각 Launch 함수가 \`cudaGetLastError()\`를 반환하는 구조는 일반적인 초기 Kernel Launch 검사 방식으로 적절해.

하지만 GPU 실행은 비동기적이므로 이 값이 \`cudaSuccess\`라고 해서 Kernel 내부 실행이 성공적으로 완료되었다는 의미는 아니야.

현재 Correctness 테스트에는 \`cudaDeviceSynchronize()\`가 있어 이 문제를 다룰 준비가 되어 있어.

다만 향후 Scheduler가 Launch 함수의 반환값을 근거로 작업을 \`COMPLETED\` 상태로 전환하면 잘못된 상태 관리가 발생할 수 있어.

**최소 수정 방안:** Runtime에 \`SUBMITTED → RUNNING/IN_FLIGHT → COMPLETED/FAILED\` 상태 전이를 정의하고, CUDA Event 또는 Stream 완료 확인 이후에만 최종 완료로 처리해.

### Finding 9. 빌드 재현성과 실행환경 격리가 아직 충분하지 않음

**MEDIUM · 환경 및 재현성 위험**

**관련 위치**

- \`CMakeLists.txt:1–6\`
- \`containers/Dockerfile:1–22\`
- \`containers/compose.yaml:5–30\`
- \`docs/container_workflow.md:61–67\`

여기서는 빌드 성공과 재현성을 구분해야 해.

| 항목 | 현재 확인된 내용 | 남은 위험 |
|---|---|---|
| CUDA 13.2 | NVCC 13.2.86 빌드 성공 | 다른 Toolkit Patch 조합 |
| \`sm_87\` | CUBIN 생성 성공 | 실제 Device 실행 미확인 |
| CMake | 구성 및 Build 성공 | CUDA Compiler/Toolkit 경로 고정 부족 |
| Docker Base | 이미지 Digest 고정 | APT 저장소 Snapshot 미고정 |
| CUDA Mount | Host Toolkit을 읽기 전용 사용 | Host 버전과 파일 구조에 의존 |
| NVIDIA Runtime | 장치 노드/Driver Library 노출 | 실제 CUDA API 동작 미확인 |
| Resource Limit | CPU 2개/메모리 12GB | 이후 성능 실험 조건에 영향 |

\`find_package(CUDAToolkit 13.2 REQUIRED)\`는 13.2 이상 버전의 Toolkit도 선택할 수 있어. 정확한 버전을 강제하려면 CMake의 버전 요구 정책을 명시하고, 최소한 탐색된 Toolkit 및 NVCC 경로를 검증 결과에 남기는 게 좋아.

또한 \`containers/compose.yaml:9–10\`의 고정 보조 그룹 \`"44"\`는 다른 장비에서 실제 GPU 장치 노드의 그룹 권한과 일치한다고 보장할 수 없어.

\`LD_LIBRARY_PATH\`의 CUDA 라이브러리 경로도 Host CUDA 설치 구조와 일치하는지 확인해야 해. 현재 자료만으로 경로 오류가 발생했다고 판단할 근거는 없어.

마지막으로 CPU 2개/메모리 12GB로 제한된 개발 컨테이너에서 측정한 결과를 네이티브 실행 결과와 직접 비교하면 안 돼. 모든 실험군이 동일한 CPU 및 메모리 제한을 사용했는지 기록해야 해.

---

## 2. K0~K3의 정적 정확성 검토

위 발견 사항과 별개로, 현재 Kernel의 정상 입력 경로도 직접 확인했어.

| Kernel | 인덱싱 및 경계 처리 | 정적 검토 판정 |
|---|---|---|
| K0 Vector Add | \`index < count\` 조건으로 범위 밖 Thread 차단 | 문제 발견 없음 |
| K1 Naive GEMM | Row/Col 검사 후 Row-major 인덱싱 | 정상 범위에서 문제 발견 없음 |
| K2 Tiled GEMM | M/N/K Tail Zero-padding, 두 번의 Barrier | 문제 발견 없음 |
| K3 Row-sliced GEMM | Global Row 복원, 범위 검사, Full-K Reduction | 문제 발견 없음 |

### K2 Shared Memory 동기화

\`kernels/reference/gemm_tiled.cu:19–37\`을 보면 다음 순서야.

1. 각 Thread가 Shared Memory에 A/B Tile 원소를 저장하고, 유효 범위를 벗어난 원소는 0으로 초기화.
2. 첫 번째 \`__syncthreads()\`로 Tile 적재 완료를 보장.
3. Tile 내부의 16개 K 원소를 이용해 FMA 누적.
4. 두 번째 \`__syncthreads()\`로 이전 Tile에 대한 사용이 완료된 후 다음 Tile이 Shared Memory를 덮어쓰도록 보장.

모든 Thread가 조건부 조기 반환 없이 두 Barrier에 도달하도록 작성되어 있어.

**따라서 현재 코드에서는 Shared Memory 동기화 누락이나 비정형 Tile 때문에 발생하는 명백한 Barrier Deadlock을 발견하지 못했어.**

물론 이것은 정적 검토 결과이고, 실제 Race/Sync 오류 여부는 Compute Sanitizer로 추가 확인해야 해.

### K3 Full-K Reduction

\`kernels/reference/gemm_rows_sliced.cu:15–24\`에서는 Global Row를 계산한 뒤,

\`\`\`cpp
for (int inner = 0; inner < view.k; ++inner) {
    // A[row, inner] * B[inner, col] 누적
}
\`\`\`

형태로 반복하고 있어.

따라서 각 Slice는 담당하는 출력 행에 대해 **K축 전체 Reduction을 수행**해. Partial Sum을 생성하지 않으므로 Slice 사이에 Reduction Merge도 필요하지 않아.

---

## 3. M=17에서 Slice 분할을 독립적으로 검증한 결과

분할 수식은 다음과 같아.

\[
r_{\mathrm{begin}}(i)=\left\lfloor \frac{Mi}{S}\right\rfloor
\]

\[
r_{\mathrm{end}}(i)=\left\lfloor \frac{M(i+1)}{S}\right\rfloor
\]

여기서 \(S\)는 Slice 개수야.

ZIP의 코드를 읽고 별도의 CPU 계산으로 M=17, S=1/2/4/8/16 범위를 확인했어.

| Slice 개수 | 생성되는 행 범위 | Coverage 판정 |
|---:|---|---|
| 1 | [0,17) | 정확 |
| 2 | [0,8), [8,17) | 정확 |
| 4 | [0,4), [4,8), [8,12), [12,17) | 정확 |
| 8 | [0,2), [2,4), …, [14,17) | 정확 |
| 16 | [0,1), [1,2), …, [14,15), [15,17) | 정확 |

*이 검증은 분할 수식을 CPU에서 확인한 것이며 CUDA Kernel을 실행한 결과는 아님.*

이 수식은 연속된 Slice에 대해 앞 Slice의 종료 위치가 다음 Slice의 시작 위치와 같아.

\[
r_{\mathrm{end}}(i)=r_{\mathrm{begin}}(i+1)
\]

또한 첫 Slice는 0에서 시작하고 마지막 Slice는 M에서 끝나므로, \(1\leq S\leq M\)이면 출력 행 전체를 빈틈이나 중복 없이 분할해.

**M=17, S=16에서는 15개의 1행 Slice와 마지막 2행 Slice가 생성돼.** 마지막 Tail도 빠짐없이 포함돼.

다만 이는 행 분할 수식의 정확성을 확인한 것이지 GPU 메모리 쓰기가 실제로 정확하게 수행되었다는 증거는 아니야.

---

## 4. 명세서 대비 M1 완료 현황

\`docs/M1_plan.md:53–61\` 및 통합 명세서의 M1 완료 기준을 적용하면 다음과 같아.

| 항목 | 상태 | 판단 |
|---|---|---|
| K0~K3 CUDA 소스 구현 | 구현됨 | 정적 검토 완료 |
| \`sm_87\` 컴파일 | 통과 기록 | 빌드 근거 있음 |
| Host-only CTest | 1/1 통과 기록 | GPU 검증과 무관 |
| GPU Device Query | 미수행 | 차단 |
| GPU Kernel 실제 실행 | 미수행 | 차단 |
| GPU 수치 정확성 | 미검증 | 차단 |
| M=17 Slice Coverage | 수식 검토 완료 | GPU 결과 대기 |
| Compute Sanitizer | 미수행 | 대기 |
| CUDA Event Timing | 미구현 | 개발 필요 |
| CPU Monotonic Timing | 미구현 | 개발 필요 |
| HP/LP Workload | 미구현 | 개발 필요 |
| FIFO/Stream Priority Baseline | 미구현 | 개발 필요 |
| Slice Dispatcher | 미구현 | 개발 필요 |
| Nsight Timeline | 미수행 | 대기 |
| cuBLAS Baseline | 미구현 | 개발 필요 |
| MLIR Custom Pass | 미구현 | M2 범위 |
| Cost-Aware Runtime | 미구현 | M3 범위 |

**현재 M1은 CUDA Kernel 구현과 Host 계약 테스트를 준비한 단계**라고 판단하는 것이 정확해.

핵심 연구 질문인 *Kernel 경계에서 HP 요청의 대기시간을 줄일 수 있는가*는 아직 실험으로 검증되지 않았어.

---

## 5. 선행연구 및 신규성 위험 검토

### Finding 10. 현재 Related Work Matrix는 신중하지만, 중요한 중복 가능성을 더 상세하게 다뤄야 함

**MEDIUM · 연구 신규성 위험**

**관련 위치**

- \`docs/related_work_matrix.md:7–12\`
- \`docs/related_work_matrix.md:14–23\`
- \`docs/novelty_risk.md:5–20\`

현재 문서의 가장 좋은 점은 **신규성이 입증되지 않았다고 명확히 선언했다는 것**이야. 이는 유지해야 해.

특히 다음 구별은 대체로 적절해.

| 선행연구 | 확인된 메커니즘 | RT-MLIR과의 주요 관계 |
|---|---|---|
| **REEF (OSDI 2022)** | Reset 기반 GPU Kernel 선점, Dynamic Kernel Padding | 선점 방법은 다르지만 Kernel 변환 및 스케줄링과 겹침 |
| **Orion (EuroSys 2024)** | 연산별 Profiling 기반 GPU Operator Scheduling | Cost-Aware Runtime과 직접 겹침 |
| **RTSS 2025 TensorRT** | 연속된 DNN Layer를 Engine Chunk로 분할해 경계에서 스케줄링 | 가장 직접적인 비교 대상 |
| **Quilt (JSA 2026)** | 메모리 인식 Compiler Partitioning 및 Runtime Scheduling | Compiler/Memory/Runtime 공동 설계와 겹침 |
| **RTInfer (ICML 2026)** | 모델 Variant 최적화, Memory-Layout-Aware Scheduling, On-demand Loading | Variant 선택과 멀티모델 스케줄링이 겹침 |
| **DySM (ECRTS 2026)** | SM 자원 할당을 동적으로 조절하는 Feedback Scheduling | 적응형 GPU 자원 제어라는 목표가 겹침 |

각 메커니즘은 출판사/학회 공식 자료로 확인했어.

#### 특히 보완할 점 세 가지

**첫째, REEF의 코드 변환과도 비교해야 해.**

\`docs/related_work_matrix.md:7\`에서는 REEF와의 차이를 Reset 기반 선점이라고 설명해. 이 구별 자체는 맞아.

하지만 REEF의 공개 구현에는 변환된 GPU 코드와 Kernel 실행시간 Profile이 포함되어 있어. 따라서 RT-MLIR이 GPU Kernel을 변환하고 Cost Model과 Runtime을 결합한다는 것 자체를 새로운 기여라고 주장하면 안 돼.

**둘째, Quilt의 Compiler 역할을 더 깊게 비교해야 해.**

Quilt에는 Liveness Analyzer, Model Partitioner, Memory Pool Generator, Runtime Interface Generator 등 여러 Compiler 구성 요소가 있어. 단순히 모델을 분할하는 시스템으로만 이해하면 RT-MLIR과의 기술적 중복을 과소평가할 수 있어.

**셋째, RTSS 2025가 가장 중요한 직접 비교 대상이야.**

실제 논문을 확인해 보니 RTSS 2025는 DNN을 **연속된 Layer로 구성된 여러 Chunk**로 분할하고, TensorRT Engine 단위로 제한적 선점 스케줄링을 수행해.

RT-MLIR의 잠재적 차별점은 **하나의 GEMM Operator 내부에서 독립적인 출력 영역을 분할하고, 그 경계를 컴파일러가 생성한다는 점**이야. 그러나 이 차이가 실제 이득으로 이어지는지는 아직 입증되지 않았어.

따라서 다음 비교가 특히 중요해.

- Operator/Layer 경계에서만 스케줄링하는 방식
- 고정된 Intra-operator Slice 방식
- Cost Model 기반 Intra-operator Slice 방식

동일한 HP/LP 요청과 Deadline 조건에서 이들을 비교해야 **컴파일러가 Operator 내부에 실행 경계를 추가한 가치**를 분리할 수 있어.

Orion, RTInfer 등의 Intra-operator 분할 지원 여부는 현재 확보된 근거만으로 부정할 수 없어. 전체 구현을 더 확인하기 전에는 *해당 기능이 없다*고 단정하지 않는 게 맞아.

### 신규성에 대한 현재 판정

**입증된 신규성: 없음.**

다만 다음은 여전히 검증할 가치가 있는 연구 질문이야.

> MLIR이 생성한 합법적인 Intra-operator Scheduling Boundary를 프로파일 기반 Runtime이 활용하면, 최적화된 Kernel의 처리량 손실을 제한하면서 AGX Orin의 High-Priority Tail Latency를 줄일 수 있는가?

이 주제의 성패는 단순 구현 여부가 아니라 **기존 연구 및 강력한 Baseline과 비교한 정량적 결과**에 달려 있어.

---

## 6. 추가적인 경미한 문서 문제

**LOW · 문서 일관성**

- \`AGENTS.md:3–5\`
- \`reports/ai_review_brief.md:3–5\`
- \`log.md:11\`

현재 공식 작업 루트는 \`/home/junyeong/sig_project/\`로 설명되어 있는데, \`log.md:11\`에는 프로젝트 파일이 Website Checkout의 \`SIG_compiler_project/\`에 있다는 취지의 문장이 남아 있어.

이 두 위치는 서로 다른 작업 디렉터리로 설명되어 있으므로, 향후 실험 결과나 Commit의 출처가 혼동될 수 있어.

**최소 수정 방안:** 후속 문서 정리 시 작업 루트, Git Repository, Website Mirror를 별도로 기록하고 어떤 버전이 기준인지 명시하면 돼.

이번 리뷰에서는 로그를 수정하지 않았어.

---

# 7. 다음 안전한 검증 순서

현재 AGX Orin에는 기존 \`aisa-vla-orin\` 연구 컨테이너가 실행 중이라는 기록이 있어. GPU가 공유 자원이라는 점을 고려하면, GPU 테스트를 임의로 시작하는 것은 권장하지 않아.

1. **GPU 없는 정적 테스트 보강** — Row Partition Coverage, S>M, M=1, Grid Limit, 입력 계약 테스트. 즉시 수행 가능.
2. **CUDA Runtime Device Query** — Compute Capability, SM 수, 최대 Grid 크기, Stream Priority 범위 조회. 안전한 테스트 환경 확인 후.
3. **K0 → K1 → K2 → K3 정확성** — 작은 Shape부터 실행하고 Double Reference 및 Unsliced 결과 비교. GPU 테스트 환경 확인 후.
4. **Compute Sanitizer** — Memcheck / Racecheck / Synccheck, Tail 및 Slice 경계 검사. 정확성 확인 후.
5. **Timing Infrastructure 구현** — CPU Monotonic Timestamp, CUDA Event, 반복 실행 및 원시 데이터 저장. 개발 및 검증 필요.
6. **HP/LP Scheduler 구현** — FIFO, Priority Stream, Fixed Slicing, Runtime Dispatcher. M1 핵심 완료 과제.
7. **Nsight Timeline 및 Baseline 평가** — GPU Blocking, HP Response, LP Throughput, Kernel Launch Overhead. 최종 M1 완료 검증.

여기서 가장 먼저 수정할 코드상 문제는 **GEMM의 Grid Y 크기 한도 처리, 입력/버퍼 계약, Slice 분할 경계 테스트**야. GPU를 실행하지 않고도 검토 및 테스트 코드를 보강할 수 있는 항목들이야.

그 다음에는 GPU 실행 정확성을 확보하고, 반드시 **High-Priority 작업이 실제로 얼마나 기다리는지** 측정할 수 있는 Scheduling 실험으로 넘어가야 해.

---

# 최종 판정

| 항목 | 판정 |
|---|---|
| 코드 구조 | 정상 입력에 대한 K0~K3의 핵심 계산 구조는 타당 |
| 확정적 경계 결함 | 대형 GEMM에서 CUDA Grid Y 한도 초과 |
| 입력 안전성 | 버퍼 용량/메모리 유형/중첩에 대한 계약 부족 |
| K3 분할 수식 | M=17, S=1/2/4/8/16 모두 정상 |
| GPU 정확성 | 미검증 |
| Scheduling | 미구현 |
| Compiler 신규성 | 연구 가설 단계 |
| 마일스톤 판정 | **M1 미완료** |

**프로젝트의 진행 방향은 유지해도 좋아.** 지금 K0~K3는 M1을 위한 초기 CUDA 구현으로 설계가 비교적 명확하고, K3의 출력 범위 분할 방식도 올바르게 선택했어.

다만 앞으로 가장 중요한 것은 CUDA Kernel 개수를 늘리는 게 아니야. **현재 구현이 실제 GPU에서 정확하게 동작한다는 증거를 확보하고, 실행 경계가 GPU Scheduling에 어떤 영향을 미치는지 재현하는 것**이 우선이야.

이후 M2에서 실제 MLIR Pass가 그 실행 경계를 자동 생성하게 만들면, 단순 CUDA 예제를 넘어 컴파일러 개발 프로젝트로서의 핵심 기술적 성과를 갖추게 될 거야.

이번 검토는 정적 코드 분석과 문헌 확인에 한정했으며, **프로젝트 소스/설정/로그를 수정하거나 GPU를 실행하지 않았어.**

---

## 2026-12-06 22:30 KST — RT-MLIR 프로젝트 인수인계 정리 및 Host Scheduling Model

### 작업 목적

다른 AI 협력자가 이전 대화에 의존하지 않고 프로젝트 목표, 구현 상태, 검증 근거, 하드웨어 안전 경계와 다음 결정을 파악할 수 있도록 프로젝트 진입 문서와 상세 인수인계 문서를 정리했다. 이전 독립 리뷰에서 즉시 가능한 GPU-free M1 보완 항목을 구현하고, 실제 GPU scheduler 결과와 혼동되지 않도록 논리시간 Host Model을 별도 경계로 명시했다.

### 현재 프로젝트 상태

- 목표: Jetson AGX Orin에서 MLIR이 합법적인 독립 GEMM 출력 Slice를 생성하고 C++ Runtime이 실제 CUDA 완료 경계마다 다음 요청을 고를 수 있는지 검증한다.
- K0 Vector Add, K1 Naive GEMM, K2 Tiled GEMM, K3 Naive Row-Sliced GEMM 및 공정한 비교를 위한 Tiled Row-Sliced baseline이 있다.
- Host-side 입력 용량 계약, `sm_87` Grid Y guard, 행 Partition helper와 GPU-free 계약 테스트가 있다.
- CUDA와 분리된 `SerialDispatcher`는 FIFO/Fixed Priority, 단일 in-flight Slice 및 일치하는 completion token 이후의 cursor 진행을 구현한다.
- `replay_logical`은 단위 없는 논리시간과 입력된 Slice 비용을 사용하는 재현 가능한 Host Model이다. 동일 Arrival Trace에서 FIFO unsliced, Fixed-priority unsliced, Fixed-priority fixed-sliced 동작을 비교한다.
- README와 handoff 문서는 `README.md`, `reports/ai_handoff_2026-12-06.md`에 있다. M1 계획과 상태 보고서도 이 경계에 맞게 갱신했다.

### 검증 근거

- 관찰 환경: CUDA Toolkit 13.2.86, 프로젝트 개발 컨테이너 `rt-mlir-dev` 실행 중.
- CMake/Ninja 빌드가 `CMAKE_CUDA_ARCHITECTURES=87`로 성공했다.
- Host-only CTest는 2/2 통과: `host_contracts`, `scheduler_tests`.
- `rtmlir_host_contracts`와 `rtmlir_scheduler_tests`를 직접 실행해 통과를 확인했다.
- `rtmlir_cuda_correctness --help` 및 기본 인자 경로를 확인했다. `--gpu` 옵션은 실행하지 않았다.
- 빌드 및 테스트 산출물은 `/tmp/rt-mlir-m1-build`에 기록했다.

### Host Model 결과 해석

고정 시나리오에서 LP는 5 논리 Tick Slice 네 개를 가지고 Tick 0에 도착하고, HP는 2 Tick 비용으로 Tick 6에 도착한다. 두 unsliced baseline은 LP 완료 후 Tick 20에 HP를 선택한다. Fixed-priority sliced 모델은 LP 경계까지 실행한 뒤 Tick 10에 HP를 선택한다. 이 값은 테스트의 논리 Tick일 뿐이며 GPU latency, 성능 개선, 하드웨어 Deadline Miss 또는 실측 Scheduling Evidence가 아니다.

Host 테스트는 같은 시각의 도착 순서, Slice 경계 도착, FIFO/우선순위 선택, 완료 토큰 검증, 단일 in-flight 제한, 중복 ID, 잘못된/0 비용, Deadline 및 시간 Overflow, 반복 실행 Determinism을 확인한다. 모델 완료는 CUDA Event가 아니며, 향후 Runtime은 실제 CUDA completion 확인 후에만 Dispatcher에 완료를 전달해야 한다.

### 실행하지 않은 항목과 안전 경계

- `aisa-vla-orin`은 2026-12-06 22:28 KST 확인 당시 Up 13 days 상태였다. 내부에서 `esl.droid_compute_peer` 및 `sleep infinity` 프로세스가 보였다.
- 프로세스 목록만으로 현재 GPU 사용률을 증명할 수 없지만, 안전한 비경합 테스트 창도 확인되지 않았다. 따라서 어떠한 CUDA Device Query, Kernel launch, `--gpu`, Compute Sanitizer, Nsight, Benchmark도 수행하지 않았다.
- GPU 수치 정확성, Runtime/Driver 호환성, 실제 Grid 제한, 메모리 안전성, CUDA completion 경계, HP response/LP throughput, 실제 Deadline Miss, 성능 개선은 미검증이다.
- M1은 완료되지 않았다. CUDA adapter, 실제 Device 검증, Sanitizer, 측정 Trace와 재현 Raw Data가 남아 있다.
- M2 MLIR Pass/Codegen은 시작되지 않았다. LLVM/MLIR/NVVM/CUDA 호환성 결정도 여전히 선행 조건이다.
- PREEMPT_RT, AUTOSAR Adaptive, SPE/FreeRTOS 및 시스템 패키지/전력/부트/펌웨어 변경은 작업하지 않았다.

### 다음 작업 순서

1. 기존 연구 workload와 경합하지 않는 GPU 테스트 창을 먼저 확보하고 이를 확인한다. `aisa-vla-orin`을 정지하거나 변경하지 않는다.
2. 허용된 창에서 장치/Driver/Runtime 정보, Compute Capability, SM 수, 실제 `maxGridSize`, Stream Priority 범위를 읽고 환경 Snapshot으로 기록한다.
3. K0부터 K1/K2/K3/Tiled-Sliced 순서로 작은 Shape 및 Tail 정확성을 확인하고, 비동기 오류는 실제 완료 지점에서 확인한다.
4. 기본 정확성이 확보된 뒤에만 Compute Sanitizer를 수행한다.
5. 실제 CUDA Event/Stream completion adapter와 CPU monotonic timing을 연결하되 Clock Domain을 혼합하지 않는다.
6. 동일 고정 Trace로 B0 FIFO unsliced, B1 실제 CUDA Priority Stream, B2 Host Fixed-priority unsliced, B3 Fixed-priority fixed slicing을 비교하고 Raw timeline, HP response, LP throughput, launch overhead 및 불리한 결과도 보존한다.
7. M1/Core Gate 통과와 LLVM/MLIR/NVVM 호환성 결정을 확인한 뒤에만 M2 Pass를 시작한다.

### AI 협력자 읽기 순서

`README.md` → `AGENTS.md` → `RT_MLIR_AGX_Orin_Unified_Project_Spec_v3.md` → 이 원격 `log.md`의 최신 항목 → `docs/M1_plan.md` → `reports/m1_kernel_implementation.md` → `reports/next_actions_after_review.md` → `reports/ai_handoff_2026-12-06.md` 순서로 읽는다. 명세서와 요약이 충돌하면 통합 명세서를 따른다. Host test pass는 GPU pass로 간주하지 않는다.

### 상태

**M1 foundation 및 GPU-free scheduling semantics 구현/검증 완료. M1 Hardware Gate 미완료. GPU workload 비경합 창 대기.**

---

## 2026-12-06 23:09 KST — 문제 해결 중심 개발 방법 및 최종 RTOS/AUTOSAR 목표 구체화

### 사용자 방향

사용자는 프로젝트가 기능/기술을 단순히 나열하는 데 그치지 않고, **문제를 발견하고 구체적으로 정의한 뒤 원인을 분석하고, 해결책을 구현·검증하여 의미 있는 결과를 얻는 과정**까지 포함하길 원한다. 또한 PREEMPT_RT/RTOS와 AUTOSAR Adaptive를 최종 결과물의 중요한 비중으로 다루길 원한다.

### 반영한 프로젝트 방향

- `docs/problem_discovery_and_improvement.md`를 추가해 주요 문제별 공통 절차, 사전 acceptance 기준, 실험/장애 기록 template, 계층별 예시와 최종 성과 기준을 문서화했다.
- `RT_MLIR_AGX_Orin_Unified_Project_Spec_v3.md`에 사용자 결정과 문제 해결 루프를 추가하고 M4/M5/M6을 최종 통합 목표로 명시했다. 새 방향에서도 실행 순서는 Core 우선으로 유지한다.
- `README.md`와 `reports/ai_handoff_2026-12-06.md`에 이 방향을 연결해 후속 AI가 단순 기능 완료와 검증된 문제 해결을 구분하게 했다.

### 요구하는 증거 루프

각 주요 GPU/Runtime, PREEMPT_RT, AUTOSAR, SPE 작업에서 다음을 기록한다.

1. 재현 가능한 workload와 요청/서비스 경로, 관찰된 증상.
2. 문제 영향 범위, 시작/종료 이벤트, metric, baseline 및 실패 조건.
3. 동일 조건에서 수집한 raw baseline과 환경/configuration.
4. 경쟁 원인 가설과 CPU wake-up, dispatch, CUDA submit/execution/completion, middleware/IPC, monitor 등 계층별 원인 근거.
5. 해결 개입의 작동 원리, 부작용, 안전/rollback 계획.
6. 변경 전 정한 correctness, 주 metric, 비회귀 metric, 장애 동작 acceptance 기준.
7. 고정 입력/arrival trace를 재사용한 A/B 비교, 반복/분포, 부정적 결과 및 불확실성.
8. solved / improved / unresolved / regressed 판정과 다음 문제.

수치 기준은 baseline과 요구사항에서 정하며, 결과를 본 후 유리하게 만들지 않는다. 미측정 값이나 root cause를 추정으로 확정하지 않는다.

### 최종 통합 목표의 역할

- **M4 PREEMPT_RT Linux:** CPU wake-up/dispatch jitter와 GPU 제출 지연의 관계를 일반 Linux와 matched workload로 비교한다. PREEMPT_RT는 GPU 선점/Hard RT를 보장하지 않는다. Kernel 설치/boot 변경은 별도 승인·복구 계획이 필요하다.
- **M5 AUTOSAR Adaptive:** inference request/service lifecycle, discovery, health/deadline reporting, overload/fault/recovery와 서비스 오버헤드를 검증한다. CAPI 불가 시 대체 SOME/IP를 실제 AUTOSAR 구현과 구분한다.
- **M6 SPE Cortex-R5 FreeRTOS:** heartbeat/timeout/IVC monitoring, fault-detection/recovery와 통신 비용을 검증한다. SPE monitor는 GPU를 스케줄하거나 선점하지 않는다. Firmware/Device Tree/IVC 변경에는 명시적 승인이 필요하다.
- **통합 결과:** 동일한 end-to-end 요청/장애 시나리오에서 Compiler/GPU, RT Linux, Middleware, SPE가 더한 효과와 비용을 단계별로 분리한다.

이들은 사용자의 최종 목표에서 중요한 결과물이나, M1 GPU correctness/scheduling evidence → M2 실제 MLIR GPU Codegen → M3 Runtime Core 순서를 건너뛰지 않는다. Core 통과 전에 RTOS/AUTOSAR/SPE 구현을 시작하지 않는다.

### 이번 변경의 검증 범위

- 문서와 명세만 수정했다. 코드, kernel, container, host configuration은 변경하지 않았고 build/test/GPU 실험도 수행하지 않았다.
- 성능 개선, M1 완료, AUTOSAR 적합성, RTOS safety, WCET/Hard RT 또는 인증을 주장하지 않는다.
- 기존 `aisa-vla-orin` workload 보호 및 GPU 비경합 창 확보 규칙은 그대로 유지한다.

### 상태

**문제 발견→정의→원인 증거→해결 개입→동일 조건 검증을 모든 주요 track의 개발 방법으로 채택. PREEMPT_RT, AUTOSAR Adaptive, SPE FreeRTOS는 Core 뒤에 수행할 중요한 최종 목표로 구체화. 현재 M1 Hardware Gate는 여전히 미완료.**

---

## 2026-12-07 17:41 KST — Matrix 문서 정합성 및 소스 before/after 아카이브

### 수행 내용

- 원격 handoff log의 기존 내용을 보존하고 이 항목을 append했다. 최신 작업 기준은 canonical `/home/junyeong/sig_project/`이며, website repository는 별도 publication mirror다.
- M1 계획 문서에서 최신 correctness 실행을 9개 shape로 통일하고, 과거 8-shape 실행은 historical로 표시했다. 최신 scheduler matrix는 80-row/four-policy evidence로, 기존 12-row four-baseline 실행과 구분했다.
- Reproduction 안내가 80-row matrix report의 실제 내용(중앙값과 HP-before-LP 관측수)을 가리키도록 정리했다.
- `history/2026-12-07/`에 프로젝트 경로만 포함하는 전체 커밋 patch, 공개 변경 직전 source snapshot, 변경 후 source snapshot, continuation diff, manifest와 SHA-256 목록을 보존한다. 기준 공개 commit은 `7d827adc5467d81956d4c659b3dc1063e333ef26`이다. website의 무관한 파일, build 산출물, `.git/`, `.omo/`, container volume 및 credential은 제외한다.

### 검증 범위 및 상태

- 최신 80-row CSV는 기존 보고된 검증값과 일치한다고 기록되어 있다: 80개 unique matrix key, 각 cell 5회, HP response 산식 불일치 0. 이 작업에서는 matrix를 재실행하거나 GPU를 사용하지 않았다.
- 문서 전용 수정에 대해 Markdown LSP는 설정되어 있지 않아 LSP 진단을 수행할 수 없었다. GitHub publication 이후 manifest/hash, archive 풀기, patch 적용 및 원격 branch 내용을 검증한다.
- 현재 상태: M1 미완료. Nsight trace 없음, AISA 영향 미측정, 80-trial matrix Sanitizer 미실행. 결과는 exploratory이며 성능 보장/인과 결론이 아니다.

---

## 2026-12-07 20:19 KST — 20회 반복 M1 scheduler matrix follow-up

### 수행 내용

- 사용자가 `aisa-vla-orin`이 유휴 상태라고 확인하고 GPU 실행을 허용했다. 직전 live 확인에서 `rt-mlir-dev`와 `aisa-vla-orin`은 Up 상태였고, `docker top aisa-vla-orin`에는 `sleep infinity`만 보였다. `nvpmodel -q`는 `MODE_50W`를 보고했으며 전력 모드는 변경하지 않았다.
- `runtime/tests/scheduler_gpu_experiment.cpp`에 `--repetitions N` 옵션을 추가했다. 기존 `--gpu` 기본값 5는 유지하고 N은 1–1000 범위로 제한하며, 실행 metadata에 device/CC/SM/grid/runtime/driver-supported-CUDA/stream-priority 정보를 기록한다.
- `reports/m1_scheduler_followup_20rep_2026-12-07.md`에 반복 수, primary contrast, negative control, 분석법, claim limits를 GPU 데이터 수집 전에 기록했다.
- 동일한 2 LP shape × 2 HP release offset × 4 policy 설계를 cell당 20회 수행해 320 trial을 얻었다. 실행 시간은 16.3초였고 runner exit 0, 각 LP/HP output의 CPU-reference 검사가 모두 통과했다.
- `reports/m1_scheduler_followup_analysis.py`로 raw matrix를 검증했다. 320개 unique trial key, cell당 20행, HP response 산식 mismatch 0이다. 전체 runner stdout와 출력 검증 메시지는 `.log`로 보존하고, CSV data rows는 별도 clean CSV로 추출했다.

### 요약 및 해석 제한

- 주 cell `(256,128,256) @ 20 µs`: HP response 중앙값은 fixed-slice 55.5 µs, FIFO 143 µs. 20 repetition block의 paired 차이(sliced − FIFO) 중앙값은 -88 µs, IQR 2 µs, seed `20261207`의 20,000회 percentile-bootstrap 구간은 [-88,-86.5] µs다. Order rotation은 deterministic이지 randomization은 아니며, 구간은 exploratory이고 causal claim이 아니다.
- 이 cell의 median CUDA stream span은 slicing 0.867488 ms, FIFO 0.191040 ms(약 4.54×). 작은 `(128,64,128) @ 100 µs` negative control에서 HP response 중앙값은 slicing 28 µs, FIFO 27.5 µs인 반면 stream span은 약 4.08×였다.
- CMake/Ninja rebuild와 CTest 3/3 통과. Runner `--help` 및 `--repetitions 0` invalid-input 경로(status 2) 확인. Correctness preflight GPU harness도 실행되어 encoded fixtures가 통과했다.
- Nsight Systems 2025.6.3은 CUDA 13.2 pairing을 계속 거부한다. 320-trial matrix는 Sanitizer로 돌리지 않았다. AISA utilization/latency/power/thermal telemetry는 수집하지 않았으므로 비간섭을 주장하지 않는다. M1은 미완료이며 p95/p99, WCET, 일반적인 성능 우위 주장은 하지 않는다.

---

## 2026-12-07 21:05 KST — M1 completion-boundary trace 대체 경로

### 조사 및 시행착오

- Nsight Systems 2025.6.3은 CUDA Toolkit 13.2와 pairing이 불가능해 기존처럼 timeline을 수집하지 못했다. 호스트 도구나 package는 설치/변경하지 않았다.
- CUPTI 13.2 공식 Activity API 문서에서 Runtime API 및 kernel activity record가 가능한 경로임을 확인했다. 그러나 이 장비/toolkit에는 `cupti_activity.h` 개발 헤더가 없었다. `/usr/local/cuda/targets/sbsa-linux/lib` 경로에는 `libcupti.so.2026.1.2` shared library가 있지만 매칭되는 CUDA 13.2 header는 없으며, `ncu --version`은 Nsight Compute가 설치되지 않았다고 보고했다. 지원되지 않는 header를 추측하거나 system package를 추가하지 않고 이 방법은 보류했다.
- 대체로 기존 runtime의 실제 `CudaCompletionEvent::query()`가 complete를 반환하는 시점, dispatcher의 completion 적용, 다음 dispatch decision, launch return을 `steady_clock` 상대시간으로 기록하는 application-level host trace 모드를 추가했다. 이 trace는 GPU profiler timeline이 아니며 그와 동일한 주장을 하지 않는다.

### Trace 결과

- `--gpu --trace-boundary`로 큰 LP `(256,128,256)`, HP `(16,16,32)`, release 20 µs, `fixed_sliced16` 한 건을 실행했다. live 재확인에서 `aisa-vla-orin`은 계속 `sleep infinity`만 보였다. 전력 모드는 읽기 전용 `MODE_50W`였다.
- LP/HP CPU-reference 검사가 통과했다. Clean trace는 70 event row: launch return 17, 성공한 CUDA event-query completion 17, dispatcher completion 적용 17, 전체 host timestamp 단조 증가.
- HP ready 411 µs → LP slice 0 event query complete 435 µs → dispatcher completion 438 µs → HP dispatch decision 440 µs 순서를 확인했다. LP의 마지막 slice는 1,744 µs에 완료되었다. 이 한 trace는 완료 경계에서 다음 요청을 선택한 것을 보이나 GPU clock timeline이나 in-flight preemption의 증거는 아니다.
- 전체 출력은 `reports/m1_completion_boundary_trace_stdout_2026-12-07.log`, 검증 stderr는 `reports/m1_completion_boundary_trace_stderr_2026-12-07.log`, 70행 clean trace는 `reports/m1_completion_boundary_trace_raw_2026-12-07.csv`, 조사 및 제한은 `reports/m1_completion_boundary_trace_2026-12-07.md`에 저장했다.

### 상태

**M1 trace의 host-observed completion-boundary 부분은 1회 diagnostic trace로 재현했다. Nsight/CUPTI GPU activity timeline과 AISA 영향 측정은 여전히 미완료이므로 M1을 닫지 않는다.**

---

## 2026-12-07 23:12 KST — 공식 Nsight Systems 대체 조합으로 GPU timeline 수집

### Profiler 시행착오와 복구

- 기존 Nsight Systems 2025.6.3은 mounted CUDA Toolkit 13.2와 pairing되지 않아 `nsys profile` 이전에 종료됐다. CUPTI 문서를 확인했지만 CUDA 13.2 Activity API 개발 헤더가 없었다. `libcupti.so.2026.1.2`만 존재했고 matching headers가 없어 직접 CUPTI build를 보류했다. Nsight Compute CLI도 설치되어 있지 않았다.
- NVIDIA 공식 JetPack 7.2.1/L4T 39.2.1 자료는 Nsight Systems 2026.3을 포함한다. 공식 arm64 `nsight-systems-2026.3.1` package를 NVIDIA Jetson repository에서 `/tmp`로 다운로드해 압축 해제했고, package manager에는 설치하지 않고 target CLI 파일을 `rt-mlir-dev`의 `/tmp`에 복사했다. 처음 target 디렉터리만 평탄화해 복사한 시도는 CLI wrapper가 요구하는 `target-linux-sbsa-armv8/` 구조가 없어 실패했다. 전체 package layout을 보존해 다시 실행하자 Nsight 2026.3.1 CLI가 동작했다. 호스트 package, CUDA, driver, power mode는 변경하지 않았다.

### 성공한 수집과 검증

- 같은 `--gpu --trace-boundary` fixed-sliced LP `(256,128,256)` / HP `(16,16,32)` / release 20 µs 실행에 Nsight Systems `--trace=cuda --sample=none --cpuctxsw=none`을 적용했다. `.nsys-rep`과 `cuda_gpu_trace`, `cuda_api_sum`, `cuda_api_trace` exports를 보존했다.
- CUDA GPU timeline에서 16개 `gemm_rows_tiled_kernel` LP slices와 1개 `gemm_tiled_kernel` HP가 확인됐다. 첫 LP slice GPU interval은 `[344244025,344298047] ns`, HP는 `[344528856,344542329] ns`, 다음 LP slice 시작은 `344577181 ns`였다. CUDA API summary/correlation trace는 17개의 성공 launch와 300개의 성공 event-query call을 기록했다.
- 같은 실행의 application host trace는 HP admission 411 µs → LP slice 0 completion query 435 µs → dispatcher completion 438 µs → HP dispatch decision 440 µs를 기록했다. 따라서 이 bounded run에서 HP kernel은 완료된 LP slice 경계 사이에서 선택된 것이 profiler timeline 및 host event trace로 확인된다. In-flight preemption은 주장하지 않는다.

### 상태와 제한

- **M1의 bounded hand-written CUDA/scheduling reproduction gate는 충족**: encoded correctness/sanitizer, 320-row follow-up, 그리고 한 고정 workload에 대한 실제 Nsight CUDA timeline이 있다.
- AISA workload는 실행되지 않았으며 AISA 서비스 지연/전력/thermal 영향은 여전히 측정되지 않았다. broader shapes, stable p95/p99, WCET, hard-real-time, 일반적인 성능 우위는 주장하지 않는다.
- M2 MLIR pass는 아직 시작하지 않았다. 먼저 LLVM/MLIR/NVVM/CUDA compatibility를 근거와 함께 pinning해야 한다.
