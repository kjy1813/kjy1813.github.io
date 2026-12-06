# M0 실현 가능성 평가

> **후속 증거 안내 (2026-12-07):** 아래 표는 2026-12-03 M0 snapshot이다. 이후 사용자가 허용한 제한적 GPU correctness/sanitizer/scheduling 시험은 `reports/m1_gpu_completion_and_correctness_2026-12-07.md` 및 `reports/m1_scheduler_experiment_2026-12-07.md`에 기록했다. 이 후속 결과는 당시 미확인을 해당 fixture와 해당 실행 범위에서만 갱신하며, M1 전체 완료나 비간섭·일반 성능을 뜻하지 않는다.

**결론: 조건부 진행(Conditional GO).** CUDA 사용자 공간 툴체인과 Orin 장치 노드는 존재하고, 설치된 CUDA 컴파일러가 `compute_87` 타깃을 제공한다. 그러나 MLIR/LLVM toolchain은 설치되어 있지 않고, 실제 GPU 실행/capability 검증은 하지 않았다. 기존 추론 컨테이너가 가동 중이므로 M1 GPU 측정은 안전한 사용 시간 확인 전 보류한다.

## 판정

| 작업 | 상태 | 근거 / 다음 확인 |
|---|---|---|
| CUDA K0–K3 구현 | 구현 및 `sm_87` compile 통과, runtime correctness 미검증 | CUDA Toolkit 13.2.86, GCC 13.3, CMake 3.28.3, Ninja 1.11.1; CTest host contracts pass. 실제 device query/K0–K3 수치 비교는 안전 창 전 보류 |
| sm_87용 코드 생성 | 컴파일 타깃은 확인, 장치 실행 미확인 | CUDA `nvcc --list-gpu-arch`에 `compute_87` 포함. 실제 GPU capability와 실행 결과는 CUDA Runtime 조회로 확인 필요 |
| cuBLAS baseline | 의존성 존재, 동작 미검증 | cuBLAS 13.4.1.3 패키지/라이브러리 확인; 별도 최소 GEMM에서 correctness와 실행을 확인 |
| Nsight 계측 | 일부 준비됨 | `nsys` 실행파일/버전 확인. GPU trace collection 권한과 해당 Orin 조합은 실제 수집 전 미확인 |
| C++ out-of-tree MLIR pass | MLIR 단계는 차단, 기본 빌드 컨테이너 준비됨 | Project container에 GCC/G++ 13.3, CMake 3.28.3, Ninja 1.11.1 설치 확인. LLVM/MLIR은 아직 없으므로 고정 revision과 NVVM 호환성 선택 후 격리 빌드 필요 |
| MLIR → NVVM/PTX/CUBIN → CUDA 실행 | 불확실, 핵심 기술 위험 | 현재 LLVM/MLIR 버전이 없고 CUDA 13.2/Orin R39.2.1과의 lowering 조합을 검증하지 않음. M2 이전에 최소 upstream pipeline을 고정 버전으로 증명해야 함 |
| PREEMPT_RT 비교 | 구현 전 조사만 가능 | NVIDIA R39.2 Developer Guide는 AGX Orin RT kernel을 Developer Preview로 명시. 현재 장비 상태/해당 패치의 정확한 적용 절차는 미확인. 설치/부팅 변경은 승인 전 금지 |
| SPE/IVC | 미평가 | 현재 R39.2.1에서 지원 SDK, 채널, 복구 경로 확인 필요. Flash/DT 변경 승인 전 Emulator만 허용 |
| AUTOSAR Adaptive | Core 이후 별도 평가 | CAPI 버전·license·AGX 지원을 확인하지 않음. CAPI와 SOME/IP prototype을 같은 구현 수준으로 표기하지 않을 것 |
| Project dev container | 빌드/기동 및 compile-only 검증 통과; GPU runtime 미검증 | Ubuntu 24.04 ARM64 image + read-only CUDA 13.2 host mount. NVIDIA runtime에서 GPU nodes/`libcuda.so.1`이 보이고 `sm_87` object compile 가능; CUDA Runtime API/device query는 미실행 |

## 진행 조건 및 차단 항목

1. **M1 GPU 실행 전:** `aisa-vla-orin`의 연구 workload와 충돌하지 않는 시간/절차를 확인한다. 기존 container를 멈추지 않는다.
2. **Build 체계 결정 전:** 현재 미설치인 CMake/Ninja/LLVM/MLIR을 시스템에 설치하지 않는다. 별도 workspace 또는 승인된 개발 container에서 revision·license·용량·build 소요를 검증한다.
3. **정확한 SKU 및 runtime capability:** 현 상태에서 미확인으로 유지한다. `compute_87` 컴파일 지원을 하드웨어 runtime 검증으로 표현하지 않는다.
4. **RTOS/Automotive:** Competitive Core 완료 전 범위 밖이다. RT kernel, power/clock, boot, SPE, Device Tree 변경은 별도 사용자 승인과 rollback 계획이 필요하다.

## M0 종료 / M1 진입 게이트

- [x] 현재 OS/L4T/CUDA 및 주요 툴 존재 여부를 읽기 전용으로 기록.
- [x] 시스템 설정/패키지/커널/전력 변경을 하지 않음.
- [x] 사용자 지정 세션 worktree `/home/junyeong/sig_project/`에 프로젝트 자료 통합; website mirror의 기존 변경은 보존.
- [ ] 프로젝트 자료를 website mirror/GitHub에 publish할지는 별도 요청 후 처리.
- [x] CPU-only CUDA compile-only smoke test (`sm_87`) in project container; no kernel launched.
- [x] K0–K3 CUDA object compile and host contract CTest; GPU numerical tests remain opt-in.
- [ ] Actual GPU runtime query and CUDA device test after confirming a safe workload window.
- [ ] LLVM/MLIR pinned revision 및 isolated build feasibility 승인.

미완료 항목이 있으므로 이것은 feasibility 보고이지 M0 완료 선언이 아니다.
