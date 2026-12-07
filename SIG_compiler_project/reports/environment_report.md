# M0 환경 조사

**조사 시각:** 2026-12-03 05:24 KST  
**방법:** 읽기 전용 명령만 실행. 패키지·부팅·전력 설정 변경 및 GPU 계산은 하지 않음.

> 이 환경 snapshot은 `/home/junyeong/sig_project`에서 수집했다. 이 경로가 세션의 통합 작업 root이며, `kjy1813.github.io/SIG_compiler_project/`는 별도 website mirror다.

## 확인된 사실

| 항목 | 관측 결과 | 비고 |
|---|---|---|
| 보드 | NVIDIA Jetson AGX Orin Developer Kit | `/proc/device-tree/model`; 모듈 SKU/P-number는 미확인 |
| Jetson Linux | R39, revision 2.1; 설치 `nvidia-l4t-core` 39.2.1 | `/etc/nv_tegra_release`, dpkg |
| OS / Kernel | Ubuntu 24.04.4 LTS / `6.8.12-1021-tegra`, aarch64 | `uname -a`, `/etc/os-release` |
| CPU | Cortex-A78AE, 12 online CPU | `lscpu` |
| 메모리 | 61 GiB total, 43 GiB available | 시점 의존 값; 메모리 SKU 증거로 사용하지 않음 |
| 디스크 | `/` 915 GiB, 676 GiB used, 193 GiB available (78%) | 신규 LLVM 빌드 시 용량 추적 필요 |
| Power mode | `MODE_50W` | `nvpmodel -q` 조회만 수행; 변경 금지 |
| CUDA | Toolkit 13.2.86, CUDA packages 13.2.2; CUDA 13.2 경로 존재 | `/usr/local/cuda` → `/usr/local/cuda-13.2`; `nvcc`는 PATH에 없지만 `/usr/local/cuda-13.2/bin/nvcc` 실행 가능 |
| CUDA 타깃 | `nvcc --list-gpu-arch`에 `compute_87` 포함 | 컴파일러 타깃 지원 증거이지 실제 디바이스 capability 조회는 아님 |
| CUDA 라이브러리 | cuBLAS 13.4.1.3, CUDA Runtime 13.2.86 패키지 | 패키지/파일 존재 확인; 실행 검증 아님 |
| GPU driver | NVIDIA open kernel module `r595_00` | `/proc/driver/nvidia/version` |
| Profiling | Nsight Systems 2025.6.3.541 (`nsys` PATH 접근 가능); `ncu`는 CUDA 디렉터리 내 실행 파일 확인 | profiler 실행/권한은 미검증 |
| 컴파일러 / 빌드 | GCC 13.3.0, Python 3.12.3, Docker 29.7.2 | `clang`, CMake, Ninja는 PATH에서 확인되지 않음 |
| LLVM / MLIR | `llvm-config`, `mlir-opt`, LLVM/MLIR 패키지 미확인 | `llvm-20-dev`는 not-installed; out-of-tree 설치/빌드 필요성 평가 대상 |
| 실시간 커널 | 현재 kernel 문자열은 `PREEMPT`; `/sys/kernel/realtime` 및 읽을 수 있는 kernel config 미확인 | RT 커널 여부를 확정하지 않음 |
| 장치 노드 | `/dev/nvidia0`, `/dev/nvhost-gpu` 등 존재 | CUDA 실행 가능성의 충분조건 아님 |
| Git | Git 2.43.0 설치; 이번 M0 작업에서 빈 repository를 `main`으로 초기화 | 아직 commit 없음; global author identity 미설정 |

## 간섭·안전 관측

- Docker에 `aisa-vla-orin` 컨테이너(`aisa-vla-runtime-minimal:v2`)가 `Up 9 days`로 실행 중이다. 임의 중지·변경하지 않는다.
- 시스템은 9명의 사용자가 있고 snapshot 당시 load average는 `1.62, 1.75, 1.59`; 상위 프로세스에 Python 작업이 관측됐다.
- `fuser`가 GPU 노드 사용 PID를 출력하지 않았으나, 이는 GPU idle 증거가 아니다. GPU load 조회/커널 실행은 하지 않았다.
- CPU/GPU 온도 snapshot: CPU 약 48.0°C, GPU 약 43.8°C, Tj 약 48.2°C. 순간값이며 측정 성능의 thermal 안정성 증거가 아니다.

## 미확인

1. AGX Orin 모듈의 정확한 SKU/P-number 및 실제 메모리 구성.
2. CUDA Runtime에서 실제 GPU compute capability, SM 수, stream-priority 범위 조회.
3. 현 계정의 CUDA device 권한과 비간섭 GPU 테스트 가능 시간.
4. MLIR/NVVM lowering 조합 및 R39.2.1 + CUDA 13.2에서 실행 가능한 CUBIN 생성.
5. 현재 kernel의 `CONFIG_PREEMPT_RT`, SPE/IVC 상태, AUTOSAR CAPI/vsomeip 사용 가능성.

이 항목들은 현 장비를 점유하지 않는 승인된 테스트 창 또는 독립 빌드 환경에서 확인한다. 본 조사는 장비 지원 또는 성능을 보장하지 않는다.
