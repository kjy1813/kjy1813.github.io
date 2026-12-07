# RT-MLIR: Jetson AGX Orin 기반 GPU Compiler / Real-Time Runtime / AUTOSAR Adaptive 통합 프로젝트

> **UNIFIED PROJECT SPECIFICATION — Single Source of Truth (v3.0)**

> **단일 마스터 명세서 / AGX Orin AI 개발 에이전트 인수인계 문서**  
> 작성 기준일: **2026-12-03**  
> 대상 하드웨어: **NVIDIA Jetson AGX Orin** (정확한 32/64 GB SKU 및 JetPack 버전은 현장 확인 전)  
> 목적: **취업 포트폴리오 + 깊이 있는 컴파일러/시스템 SW 연구 + 재현 가능한 성능 검증**  
> 상태: **설계안** — 아직 실제 장비 환경, 코드, 성능 개선 수치는 검증되지 않았음  
> 우선순위: **실제 MLIR GPU Codegen 및 Runtime > RT Linux/RTOS 심화 > AUTOSAR Adaptive 심화 > SPE R5 실물 통합**  
> 문서 지위: **이 파일 하나에 모든 요구사항, 설계 보완, 우선순위, 실험과 에이전트 지침을 통합**. 다른 명세서 파일을 요구하지 않음.

> **상태 해석:** 위 상태/작성일은 이 명세서의 원래 설계 시점(2026-12-03)을 나타낸다. 이후 코드·장비·시험 증거는 `README.md`, `reports/`, `docs/dossier/`의 날짜가 있는 기록을 따른다. 현재도 M1은 완료되지 않았으며, 이 명세서의 완료 게이트가 우선한다.

---

## 0. 이 문서를 받은 AI 에이전트에게: 가장 먼저 읽을 지시사항

이 문서는 단순 아이디어 소개가 아니라 실제 프로젝트의 **요구사항, 아키텍처, 구현 순서, 인터페이스, 시험 계획, 완료 기준, 변경 관리 정책**을 담는다. 모든 항목을 한꺼번에 구현하지 말고 **M0 → M1 → M2 → M3 → M4**의 검증 가능한 단계로 진행한다.

**절대 규칙:**

1. 작업 전에 현 장비의 JetPack/L4T, Ubuntu, 커널, CUDA, 컴파일러, 메모리, GPU 아키텍처, 사용 중인 서비스/컨테이너를 **읽기 전용 명령으로** 파악한다.
2. 이미 연구용으로 운영 중인 AGX Orin 환경을 보호한다. 기존 프로젝트, Docker 이미지, 모델, 시스템 라이브러리, 커널 설정을 지우거나 덮어쓰지 않는다. 독립된 작업 디렉터리와 Git 저장소를 사용한다.
3. `sudo apt install`, JetPack 업그레이드, NVIDIA 드라이버 교체, CUDA 변경, 커널 설치, 부트 설정 변경, `nvpmodel` 변경, `jetson_clocks` 적용, Device Tree 수정, SPE 펌웨어 플래싱, 재부팅 등 **시스템 상태를 바꾸는 작업은 선제적으로 실행하지 않는다.** 필요성/영향/복구 경로를 보고하고 사용자 승인 후 진행한다.
4. **핵심 연구 기여는 MLIR 기반 GPU Kernel Slicing/Variant Generation/Cost-Aware Selection과 C++/CUDA Runtime Scheduling이다.** 단지 CUDA 예제를 작성하고 '컴파일러 개발'이라고 주장하지 않는다.
5. CUDA Stream Priority는 **우선순위 힌트**이며 실행 중인 Kernel의 즉각적인 선점을 보장하지 않는다. 본 프로젝트는 **독립적으로 실행 가능한 작은 Kernel 경계에서의 협력적 스케줄링**을 연구한다. 일반적 의미의 하드웨어 선점/하드 리얼타임 보장을 주장하지 않는다.
6. PREEMPT_RT는 Linux CPU 선점 및 스케줄링 지연 개선 기술이다. GPU에 자동으로 실시간 성질을 부여하지 않는다. FreeRTOS는 AGX Orin SPE의 Cortex-R5에 올리는 **후반 통합 단계**이며, Linux의 PREEMPT_RT와 동일한 것이 아니다. 두 RT 축은 Core 완료 후 최종 프로젝트에서 비중 있게 검증한다.
7. AUTOSAR Adaptive는 POSIX 기반 서비스/애플리케이션 아키텍처다. SOME/IP 데모만 구현하고 AUTOSAR 완전 구현 또는 인증을 주장하지 않는다. 공식 CAPI의 라이선스와 호환성을 먼저 확인한다.
8. **측정하지 않은 수치, 성공률, 개선율, 논문 수준 신규성을 만들어내지 않는다.** 개선 실패도 원인 분석과 실험 데이터로 기록한다.
9. 모든 변경은 작은 Git Commit 단위로 진행하고, 각 마일스톤마다 재현 가능한 명령, 테스트, 측정 원본 데이터를 남긴다.
10. 예제 명령 중 `[PLACEHOLDER]`는 실제 환경에 맞춰 결정하며, 최신 LLVM/MLIR의 Pass 이름/옵션은 설치 버전에 따라 달라질 수 있으므로 실제 `--help` 및 문서를 확인한다.

**처음 수행할 일:** §22의 `M0`만 수행해 `reports/environment_report.md`, `reports/feasibility.md`, `docs/implementation_decisions.md`를 작성하라. 환경 조사 결과 없이 OS/SDK를 변경하지 말 것.

---

## 0.1 최종 의사결정, 구현 범위 및 용어 충돌 해소

**반드시 이 부분을 먼저 읽는다.** 본 파일은 초기 설계, 신규성 검토, RTOS/AUTOSAR 심화 개발 요구사항을 통합한 **유일한 실행 명세서**다. 사용자는 하드웨어로 Jetson AGX Orin을 보유하나 현재 소프트웨어 버전/권한/자원 상태는 확인되지 않았다. 완성된 코드나 측정 결과는 아직 제공되지 않았다.

| 논점 | 본 통합본의 최종 결정 |
|---|---|
| 프로젝트의 검증 대상 | **컴파일러가 정당한 GPU Scheduling Boundary를 생성하고 C++ Runtime이 이를 활용하면 HP Tail/Deadline과 LP Throughput 간 Trade-off가 개선되는가?** |
| 최우선 산출물 | MLIR C++ Pass의 **실제 IR Rewrite → GPU Binary → AGX Orin 실행**, CUDA/C++ Scheduler, 재현 가능한 강력한 비교 실험 |
| Variant 선택의 두 단계 | **M3 기본:** 요청 시작 전 정적 Variant 선택 + Slice마다 Dispatch 재결정. **M3+ 심화:** 연산 진행 중 남은 출력 영역 크기를 변경. 후자를 구현하기 전에는 Runtime-adaptive Slice Resizing을 성과로 주장하지 않음 |
| GPU 동시 실행 | 직렬 1 in-flight는 인과관계 분석용 MVP. 최종 평가는 CUDA Priority Streams와 **bounded concurrency 1/2/4** 포함 |
| 비용 모델 | Hardware Profiler 기반, **p50/p95/상위 분위수/예측 오차/미학습 조건** 포함. 관측 최댓값 및 p99는 WCET가 아님 |
| RTOS/실시간 Linux | CPU-only RTA, Priority Inversion, POSIX RT Thread, PREEMPT_RT A/B, SPE R5 FreeRTOS Task/IVC (실물은 승인 필요) |
| AUTOSAR | Adaptive 서비스 3프로세스, 서비스 탐색, Lifecycle, State Management, Alive/Deadline/Logical PHM 감독 + 오류 주입. 실제 CAPI와 vsomeip 대체를 엄격히 구분 |
| 노력 배분(목표) | **Compiler/GPU Runtime 50% / RT Linux·RTOS 20% / AUTOSAR Adaptive 20% / 통합 검증 10%**. 단, 구현 순서는 Core를 우선 |
| 완료 수준 | Foundation → Competitive Core → Research-grade Stretch → Automotive Integration. 완료한 항목만 이력서에 사용 |
| 안전성 | 시스템 전역 변경, RT Kernel, Device Tree, SPE Flash, 재부팅/전력 설정은 **사전 승인 없는 실행 금지** |

### 0.1.1 프로젝트에 관해 아직 확인되지 않은 것

- AGX Orin SKU/보드 종류/메모리, 설치 JetPack/L4T, CUDA 및 Kernel 버전
- MLIR NVVM GPU Codegen이 현재 설치 환경에서 실제로 빌드/실행 가능한지
- PREEMPT_RT Kernel의 현재 L4T 호환성과 복구 경로
- AUTOSAR CAPI의 현재 버전/사용권/AGX ARM64 지원 여부, 기능별 실제 API 제공 상태
- SPE 펌웨어 변경 권한, 현재 IVC 채널의 활성화 여부
- Kernel Slicing의 성능 개선 또는 연구 신규성

**모두 M0에서 검증하며, 사실/가정/미확인/실험 결과를 반드시 구별할 것.**

---

## 0.2 사용자 우선순위 업데이트: 문제 해결 중심의 최종 RTOS/AUTOSAR 통합

**2026-12-06 결정:** 사용자는 PREEMPT_RT/RTOS와 AUTOSAR Adaptive를 단순한 선택 데모가 아니라 최종 프로젝트에서 **비중 있게 활용하는 주요 통합 결과물**로 만들기를 원한다. 각 통합도 기술을 붙이는 데 그치지 않고 실제 문제를 발견·정의하고, 원인을 확인하고, 해결 개입 및 개선 효과를 검증하는 프로젝트 흐름에 포함한다.

이에 따라 최종 프로젝트는 다음을 모두 추구한다.

1. GPU Compiler/Runtime Core에서 재현 가능한 문제를 정의하고, MLIR·CUDA·C++ Runtime의 개입과 실제 결과를 측정한다.
2. PREEMPT_RT Linux에서 CPU wake-up / dispatch / GPU submission 경로의 지연 문제를 식별하고, 일반 Linux와 통제된 A/B 실험으로 해결 또는 한계를 확인한다.
3. AUTOSAR Adaptive 서비스 경로에서 request 전달, lifecycle, health/deadline 보고, 장애 복구 중의 실측 가능한 문제를 정의하고 개선을 검증한다. CAPI를 사용할 수 없으면 대체 구현을 AUTOSAR 적합 구현으로 표현하지 않는다.
4. SPE Cortex-R5 FreeRTOS에서 Runtime 상태 감시, Heartbeat/Timeout/IVC 문제를 정의하고 탐지·통지·복구 동작과 비용을 검증한다. SPE가 GPU를 스케줄하거나 선점한다고 주장하지 않는다.
5. 각 축을 단일 최종 통합 trace에서 연결하되, Compiler/GPU, RT Linux, Middleware, SPE가 추가한 효과와 Overhead를 단계적으로 분리한다.

**순서는 바꾸지 않는다.** M0 feasibility → M1 GPU correctness/scheduling evidence → M2 실제 MLIR Pass/GPU Codegen → M3 Cost-Aware Runtime을 Core Gate로 완료한 후 M4 PREEMPT_RT, M5 AUTOSAR Adaptive, M6 SPE FreeRTOS를 차례로 구현한다. PREEMPT_RT Kernel, Device Tree, Firmware, IVC 등 시스템 변경에는 기존 승인·안전·복구 규칙을 그대로 적용한다.

모든 단계는 §5.5의 문제 발견·정의·해결·개선 검증 절차를 따른다. 실험 기록 양식은 `docs/problem_discovery_and_improvement.md`에 둔다. K4 2D Tile-Range Sliced GEMM과 DATS, SA-LLF, QAPS, SHMP의 상세 설계 가설·알고리즘·실험군은 `docs/advanced_algorithm_kernel_research_plan.md`에 정리한다. 이 문서는 제안서이며, 구현·검증 전에는 성과로 간주하지 않는다.

---

## 1. 프로젝트 한 문장 정의

> **NVIDIA Jetson AGX Orin의 ARM CPU/GPU에서 여러 추론 작업이 경쟁할 때, MLIR 컴파일러가 GPU 연산을 우선순위 개입이 가능한 독립 Slice로 변환하고 C++ Runtime이 Deadline과 메모리/연산 비용을 고려해 실행 순서를 결정함으로써, 중요 작업의 응답시간 및 Deadline Miss를 줄이는 시스템을 구현한다.** 이후 PREEMPT_RT, AUTOSAR Adaptive 서비스, Cortex-R5 FreeRTOS 모니터를 단계적으로 통합한다.

**가칭**: `RT-MLIR` / `Deadline-Aware AI Compiler and Runtime for Automotive Heterogeneous Computing Systems`  
**한글명**: `차량용 이기종 컴퓨팅 환경을 위한 실시간 제약 인식형 AI 컴파일러 및 Runtime 개발`

### 1.1 왜 이 주제인가

- 일반적인 TensorRT/ONNX 사용법 또는 모델 경량화보다 더 낮은 계층인 **Compiler IR, GPU Kernel, Runtime Dispatcher, OS Scheduling**에 직접 기여한다.
- AGX Orin에서 실제 GPU Kernel과 CPU Scheduling을 측정할 수 있다.
- AMD/Arm/AI 가속기 회사의 **LLVM·MLIR·Code Generation·Kernel·Runtime** 역량과 차량/임베디드 회사의 **C/C++·Linux·실시간 실행·AUTOSAR Adaptive** 역량을 연결한다.
- 사용자 기존 경험(임베디드 CNN 최적화, NPU 모델 탑재, TensorRT/Jetson 측정)보다 한 단계 아래 소프트웨어 계층으로 확장한다. **기존 VLA 모델/미공개 연구 내용은 이 프로젝트에 필요하지 않으며, 별도 요청 없이는 가져오지 않는다.**

### 1.2 핵심 연구 질문

- **RQ1:** 긴 GPU 연산을 독립 Kernel Slice로 분리할 때, 낮은 우선순위 작업이 높은 우선순위 작업을 막는 시간을 얼마나 줄일 수 있는가?
- **RQ2:** Slice 수/크기를 증가시키면 추가 Launch, 메모리 접근, Occupancy 변화로 전체 추론시간이 얼마나 악화되는가? 어떤 조건에서 이득인가?
- **RQ3:** Hardware Cost Model + Deadline/Slack 기반 정책이 고정 Slice 크기 및 CUDA 우선순위 스트림보다 **High-priority Response Time / Deadline Miss Ratio**를 개선할 수 있는가?
- **RQ4:** CPU 실시간 스케줄링(PREEMPT_RT, affinity, priority)과 GPU 실행의 결합에서 병목이 어디에 있는가?
- **RQ5(최종 통합):** PREEMPT_RT, AUTOSAR Adaptive 서비스 경로, SPE FreeRTOS 감시를 추가할 때 어떤 CPU/GPU/Service/IVC 병목과 장애가 드러나며, 이를 해결하면 End-to-End 지연·오버헤드·복구 동작이 어떻게 바뀌는가?

### 1.3 작업 범위 우선순위

- **P0 필수:** 재현 가능한 CUDA Kernel, 정확한 CPU/GPU 타임라인, MLIR Custom Pass, 커널 다중 버전, C++ Scheduler, 비교 실험. K4 2D Tile-Range Sliced GEMM은 M2의 후보 핵심 커널로 검증한다.
- **알고리즘 설계 후보:** M3 DATS(Deadline-Aware Tile Scheduler), M4 SA-LLF(Submission-Aware CPU Dispatcher), M5 QAPS(Queue-Aware Progress Supervision), M6 SHMP(Session-aware Health Monitoring Protocol). 각 항목은 문제 재현과 Baseline 확인 후 구현하며, 신규성·성능 이득은 실험 전까지 미확정이다.
- **P1 중요:** 메모리 계획 및 Cost Model 고도화, PREEMPT_RT A/B 비교, 혼합 AI Graph.
- **P2 최종 통합 목표:** AUTOSAR Adaptive 호환 서비스/실제 구현체 시험, Cortex-R5 FreeRTOS + IVC, 실시간 제약 프로토콜. Core Gate 이후 문제 정의·해결·실측이 포함된 중요한 결과물로 추진한다.
- **P3 선택:** Conv2D/Attention, DLA 분배, 다중 프로세스 GPU 경쟁, 추가 MCU, 논문 투고.

**프로젝트 성공의 Core 최소 정의**는 P0 완료다. 최종 목표에는 PREEMPT_RT, AUTOSAR Adaptive, SPE FreeRTOS 통합도 비중 있게 포함한다. 이 통합들은 Core가 검증된 이후 별도 Gate에 따라 추진하며, Core만으로도 핵심 컴파일러 연구 질문에 답할 수 있어야 한다.

---

### 1.4 프로젝트 가설과 핵심 기여 3개

#### 권장 프로젝트 명칭

**RT-MLIR: Profile-Guided Compiler Insertion of GPU Scheduling Boundaries for Deadline-Sensitive Edge AI**  
**한글:** `AGX Orin 실시간 AI 추론을 위한 프로파일 기반 MLIR GPU 스케줄링 경계 생성 및 런타임 공동 최적화`

#### 정확한 프로젝트 가설

> 특정 GPU 연산에 대해 **컴파일러가 독립 실행 가능한 scheduling boundary를 합법적으로 생성**하고, **실측 변동성을 반영한 비용 모델**로 분할 크기와 실행 형태를 선택하며, **런타임이 우선순위·Deadline·큐 상태에 따라 작업을 끼워 넣으면**, GPU의 즉시 강제 선점 없이도 중요한 요청의 응답시간을 개선할 수 있다. 대신 Kernel launch/SM utilization/전체 throughput 손실을 정량화해야 한다.

이것은 **학술적 독창성을 입증한 결론이 아니라 검증할 시스템 가설**이다.

#### 핵심 기여 3개만 필수로 설정

1. **MLIR Legality-Aware Slicing/Execution Boundary Pass**: 별도 CUDA 템플릿의 옵션만 바꾸는 것이 아니라, IR에서 의미 보존 가능한 분할/독립 실행 경계를 만들어 실제 GPU 바이너리까지 연결한다.
2. **Profile-Guided Robust Cost Model**: 총 실행 비용뿐 아니라 Slice 최대 관측 시간, 상위 분위수, Queue/Dispatch 비용, GPU/CPU 간섭에 대한 예측 및 오차를 관리한다. 단, 실험 분위수는 WCET 보장이 아니다.
3. **Deadline/Queue-Aware GPU Runtime Scheduler**: Completion/Arrival 이벤트에 따라 제출 제어를 하되, 드라이버에 다수의 LP Kernel을 미리 제출하지 않는다. 전체 GPU 직렬 처리 방식과 통제된 동시 실행 방식을 별도로 평가한다.

`PREEMPT_RT`, `AUTOSAR Adaptive`, `SPE FreeRTOS`는 **별도 시스템 통합 결과물**로 구분한다. 컴파일러 차별성보다 앞서 구현하지 않는다.

---

## 2. 용어와 오해 방지

| 용어 | 이 문서에서의 정확한 의미 |
|---|---|
| GPU Kernel | GPU에서 실행하는 CUDA Device Function. Linux Kernel과 무관 |
| Kernel Slicing | 하나의 연산을 **서로 독립적인 출력 영역별 여러 GPU Kernel 실행**으로 쪼개는 변환. 실행 중인 Kernel을 강제로 쪼개는 기법이 아님 |
| Tile | 한 Kernel 내부에서 Thread Block/Warps가 담당하는 데이터 블록. **Tile 수 증가 ≠ Kernel Launch 수 증가** |
| Slice | Runtime이 우선순위 요청을 확인할 수 있도록 **별도의 GPU Kernel Launch 경계**로 분리한 작업 단위 |
| Preemption | 실행 중인 작업을 중단하고 다른 작업을 실행하는 기능. CUDA Stream Priority로 보장되지 않음 |
| Cooperative Scheduling | 자발적으로 나뉜 Kernel 경계에서 다음 작업을 선택하는 소프트웨어 수준의 개입 |
| Compiler Pass | MLIR/LLVM IR을 분석하거나 변환하는 정식 Pass, 통과 전후 IR/테스트 증거 필요 |
| Cost Model | 예상 계산/메모리/Launch/간섭/Blocking 비용을 추정하는 모델. 실제 측정으로 보정 |
| Deadline | 요청별 절대 마감시각 또는 Release 시각부터 정해진 상대 기한. 모델 순수 GPU 시간과 다름 |
| Response Time | 작업 도착/Release부터 출력 준비까지의 시간; Queueing 포함 |
| PREEMPT_RT | Linux CPU 측 Real-Time Preemption 지원. 별도 MCU RTOS가 아님 |
| FreeRTOS on SPE | AGX Orin의 Cortex-R5 Sensor Processing Engine 펌웨어. GPU 연산을 대신 실행하지 않음 |
| AUTOSAR Adaptive | POSIX 기반 자동차 서비스형 플랫폼 표준. Classic의 RTE/MCAL 계층 구조와 다름 |
| DLA | AGX Orin의 Deep Learning Accelerator. GPU CUDA Kernel 스케줄러와는 별도 경로; 본 프로젝트 초기 범위 제외 |
| WCET | 이론적/분석적으로 보증된 Worst-Case Execution Time. **실험상 관측 최대값과 구분** |

### 2.1 가장 중요한 전제

- GPU가 높은 우선순위 Kernel을 동시 실행하거나 내부 자원 관리로 빠르게 수행할 가능성도 있다. **큰 Kernel이 항상 높은 우선순위 작업을 완전히 차단한다고 가정하지 말고 측정으로 검증한다.**
- Slice 구현은 처리량/Latency에 손실을 낼 수 있다. 유리한 Workload와 불리한 Workload를 **둘 다** 기록한다.
- 모든 Kernel을 일반적으로 자동 Slicing하는 컴파일러는 본 프로젝트 범위를 초과한다. 먼저 **MatMul의 독립적인 출력 영역 분할**을 정확히 구현하고 Conv2D로 확장한다.
- `cudaStreamSynchronize` 같은 블로킹 호출을 CPU 메인 Scheduling Loop에 남발하지 않는다. 이벤트/비차단 상태 추적 또는 별도 완료 관리 스레드를 사용한다.
- 하드웨어 강제 선점, GPU 하드 실시간 성능, AUTOSAR 인증, ISO 26262 기능안전 인증은 **달성 범위가 아니다.**

---

## 3. 하드웨어 및 소프트웨어 가정

### 3.1 NVIDIA Jetson AGX Orin

AGX Orin의 실제 SKU(예: 32GB/64GB), 모듈/보드, JetPack/L4T 버전을 먼저 읽어야 한다. GPU는 Ampere, CUDA Compute Capability는 **8.7(`sm_87`)**이고 ARM Cortex-A78AE CPU를 활용할 수 있다. 32GB와 64GB 모델은 GPU 코어 수와 메모리 등이 다를 수 있다. Jetson에는 통합 메모리 구조와 DLA, SPE Cortex-R5가 있지만 기능 노출은 **보드/펌웨어/JetPack 버전**에 따라 다를 수 있다.

**예상 주요 구성:**

- CPU: ARM Cortex-A78AE, 모델/SKU에 따라 사용 가능 코어 및 Power Mode 상이.
- GPU: NVIDIA Ampere (`sm_87`), CUDA Stream / CUDA Events / Nsight 프로파일링.
- Memory: LPDDR5 시스템 메모리 공유. Host/Device 간 데이터 이동과 Sync 비용을 별도로 정의/측정.
- Planned final integration: SPE(AON) Cortex-R5, FreeRTOS 펌웨어. 일부 IVC 작업은 Device Tree/Flash 필요.
- Optional: DLA. 이번 프로젝트의 CUDA Kernel Slicing에 직접 포함하지 않음.

### 3.2 실제 설치 버전을 확정하기 전에는 단정하지 말 것

- JetPack 5.x/6.x/7.x는 Ubuntu, Kernel, CUDA, 패키지, LLVM/MLIR 빌드 가능성 등이 달라질 수 있다.
- `nvcc` 부재가 GPU 고장을 의미하지 않는다. CUDA Toolkit 미설치 또는 PATH 누락일 수 있다.
- `nvidia-smi`는 Jetson 환경에서 일반 데스크톱 GPU처럼 제공되지 않을 수 있다. `tegrastats`/`deviceQuery`/CUDA Runtime API를 사용한다.
- PREEMPT_RT는 실행 중인 정확한 L4T 릴리스의 문서를 확인해 설치한다. **다른 릴리스 명령을 그대로 복사하지 말 것.**

### 3.3 개발 언어 및 도구

| 계층 | 기술 | 중요도 |
|---|---|---|
| Compiler | C++17/20, LLVM, MLIR | 필수 |
| GPU | CUDA C++, CUDA Runtime API, NVPTX/NVVM | 필수 |
| Runtime | C++17/20, std::thread/jthread, lock-free가 필요하지 않다면 표준 동기화 | 필수 |
| Models | 초기 Synthetic GEMM, 이후 소형 MLP/CNN, 선택적으로 ONNX | 필수→확장 |
| Build | CMake, Ninja, pinned LLVM revision, Docker(호환 확인 후) | 필수 |
| Test | CTest, GoogleTest, FileCheck/lit, CUDA correctness tests | 필수 |
| Profile | CUDA Event, `clock_gettime(CLOCK_MONOTONIC_RAW)`, Nsight Systems, Nsight Compute, `tegrastats` | 필수 |
| Real-time | Linux `SCHED_FIFO`, affinity, optional PREEMPT_RT, `cyclictest`, `ftrace` | 중요 |
| AUTOSAR | AUTOSAR Adaptive 개념/인터페이스, 가능 시 AUTOSAR CAPI | 확장 |
| Middleware | COVESA vsomeip or usable ara::com implementation | 확장 |
| RTOS | NVIDIA SPE FreeRTOS, IVC | 확장 |
| SCM/CI | Git, GitHub, README, reproducible scripts | 필수 |

---

## 4. 전체 시스템 아키텍처

### 4.1 Compile Time (Host / AGX Linux)

```text
   [Synthetic GEMM / MatMul MLIR] ─── [Later: ONNX/Model Import]
                   |
                   v
          MLIR Frontend / IR Parser
                   |
                   v
       Graph and Dependency Analysis
                   |
                   v
      Slice Legality + Shape Analysis
                   |
                   v
       Multi-Version Generation Pass
      - unsliced
      - fixed output-row/column slices
      - optional tile/warp configurations
                   |
                   v
      Empirical Hardware Cost Database
      + Cost-Aware Selection / Metadata
                   |
                   v
   GPU Dialect -> NVVM -> PTX/CUBIN (verified pipeline)
                   |
              +----+--------------------+
              |                         |
      GPU Kernel Binaries      Execution Plan (JSON / binary)
              |                         |
              +------------+------------+
                           v
                    C++ Runtime
```

**중요 구현 설계:**

- 초반 CUDA C++ Kernel은 **정답 검증용 reference/prototype**다. 이것만 만들고 MLIR이 그 Kernel을 단순 호출하는 데 그치면 'Kernel Slicing Compiler' 성과로 부족하다.
- M2에서는 MLIR Pass가 **분할 계획/복수 `gpu.func` 또는 `gpu.launch_func`**를 생성하거나, 검증 가능한 MLIR 코드생성 파이프라인으로 이어져야 한다. 최소 산출물은 **변환 전후 IR, 실행 가능한 GPU Binary, Correctness Test**다.
- 만약 현재 LLVM/MLIR 버전에서 완전한 NVVM Binary 생성이 과도하게 어렵다면 **중간 단계**로 MLIR Pass가 구조화된 Slice Plan/Variant 정보를 생성하고 동일 의미의 CUDA 템플릿 Kernel을 호출할 수 있다. 이 경우 'MLIR 기반 스케줄링/코드생성 계획'이라고 정직하게 기술하고, 향후 GPU 코드생성까지 완료해야 최종 목표로 인정한다.

### 4.2 Runtime (AGX Orin)

```text
 [Request Generator / Perception Service / Monitoring Service]
                            |
                   Request Admission
                 release / deadline / priority
                            |
                Ready Queue & Cost Estimator
                            |
              Deadline-Aware C++ Dispatcher
                 - preallocated buffers
                 - slice-level dispatch
                 - dependency management
                 - completion events
                            |
                   CUDA Stream(s)
                            |
                  AGX Orin Ampere GPU
                            |
                 Completion / Error Record
                            |
                    Result + Trace

 Final integration tracks (after compiler/runtime Core gates):
 PREEMPT_RT Linux ---> CPU scheduling and jitter measurements
 AUTOSAR Adaptive ---> service lifecycle + communication
 SPE Cortex-R5 FreeRTOS ---> heartbeat / timeout monitor via IVC
```

### 4.3 계층 소유권

- Compiler owns: IR 변환, legality, Kernel Variant, 정적 성능/메모리 메타데이터.
- Runtime owns: Request Admission, Deadline, Queue, 변형 선택, 순차 Slice Submit, Completion 관리, Tensor 메모리 Lifetime.
- Linux owns: CPU Thread Scheduling, CUDA Driver 실행 환경, RT Priority/CPU Affinity.
- AUTOSAR middleware owns: Service Discovery, Communication, App Lifecycle (**GPU 스케줄링 자체는 Runtime 역할**).
- FreeRTOS owns: SPE에서 동작하는 별도 모니터 Task (**GPU Kernel 직접 실행/선점 불가**).

---

### 4.4 RTOS/AUTOSAR 심화 아키텍처와 책임 분리

```text
                                  COMPILE TIME
ONNX / MLIR IR → Analysis → Legality → Kernel Slicing / Multi-versioning
                         ↓
         Profile-guided Cost & Interference Model
                         ↓
     GPU Executables + Execution Manifest + Timing Contract
                         │
                         ▼
               JETSON AGX ORIN (Linux)
  ┌──────────────── AUTOSAR ADAPTIVE SERVICE SIDE ─────────────┐
  │ InferenceClient / ServiceDiscovery / ara::com (if CAPI)    │
  │ InferenceService / Execution-State Reporting / PHM          │
  │ State Management / Process Recovery / Health Notifications │
  └─────────────────────┬──────────────────────────────────────┘
                        ▼
  ┌──────────── CUSTOM C++ GPU RUNTIME ────────────────────────┐
  │ Admission → Deadline Queue → Variant/Slice Dispatch        │
  │ Completion Tracker → Trace → Degraded Mode / Status        │
  └─────────────────────┬──────────────────────────────────────┘
                        ▼
  ┌──────── PREEMPT_RT LINUX / POSIX CPU TASKS ────────────────┐
  │ SCHED_OTHER/FIFO/RR/(optional DEADLINE), affinity, IRQ     │
  │ CPU Task Analysis / Jitter / Priority Inversion Tests     │
  └─────────────────────┬──────────────────────────────────────┘
                        ▼
                 NVIDIA GPU (Slice Kernels)
                        │
                        │ Heartbeat / Sequenced Status
                        ▼
   PLANNED FINAL INTEGRATION: SPE Cortex-R5 / FreeRTOS / IVC Watchdog Protocol
```

**계층 소유권(통합 규칙):** Compiler는 실행 가능 Variant와 성능 메타데이터를 만든다. C++ GPU Runtime은 요청, GPU 큐, Admission, Slice Dispatch를 관리한다. Linux Scheduler는 CPU Thread를 스케줄링한다. Adaptive Middleware는 서비스 통신과 프로세스 생명주기/감독 기능을 담당한다. R5는 독립적인 상태 관측 및 통지 기능만 담당한다.

---

## 5. 문제 정의와 형식적 모델

### 5.1 Workload

실시간 추론 Request `j`를 다음과 같이 표현한다.

```text
Request_j = {
  id,
  release_time_ns,
  relative_deadline_ns,
  absolute_deadline_ns = release + relative_deadline,
  priority_class,
  model_id,
  input_shape,
  selected_variant,
  remaining_slices,
  status
}
```

- `release_time`: 요청이 Scheduler/Runtime에 실제 도착한 시점(정의/기록 필수).
- `absolute_deadline`: 동일한 monotonic clock domain 기준.
- `priority_class`: high/medium/low. Deadline과 우선순위가 충돌할 때 정책을 명시해야 함.
- `model_id`: 초기에는 GEMM Job, 이후 MLP/Conv2D Graph.
- `selected_variant`: unsliced, 2, 4, 8, 16 slices 등 측정 기반 후보.

### 5.2 스케줄링 목적

1차 목적: **High-Priority 작업의 Deadline Miss Ratio / p99 Response Time 감소**.  
2차 목적: Low-priority Throughput 손실, Energy, Memory 증가 최소화.

후보 목적함수(아직 검증되지 않은 설계식):

\[
\min_{\{s_j\},\,\pi}
\left(
\alpha\, \mathrm{DMR}_{HP}
+\beta\,P99(R_{HP})
+\gamma\,\mathrm{Slowdown}_{LP}
\right)
\]

제약조건:

\[
M_{peak}\le M_{budget},\quad
\text{graph dependency and numerical correctness maintained}
\]

**실제 구현에서는 위 전역 최적화가 어렵다.** 초기에는 단일 Runtime 내 greedy/EDF 및 profiled cost를 사용하고, 이후 점진적으로 개선한다. 실시간 요청의 Drop/Admission/Timeout 정책을 명확히 정의해야 한다.

### 5.3 GPU Blocking Time 정의

- **Blocking**: 고우선순위 Request가 Ready 상태인데, 이미 진행 중인 낮은 우선순위 GPU 작업 때문에 Dispatch/실제 GPU 시작이 늦어지는 시간.
- 정확히 CUDA Runtime 큐/드라이버 내부 상태가 보이지 않을 수 있으므로, `request_ready`, `submit`, `gpu_start`(가능한 범위에서 Nsight), `complete` 이벤트를 구분한다.
- `wait_to_submit = t_submit - t_ready`와 `gpu_queue_delay = t_gpu_start - t_submit`는 별도 지표.
- 고정 Slice 1개를 제출한 뒤 다음 Submit 이전에 Scheduler가 반드시 선택권을 가져야 Software Blocking Bound를 논의할 수 있다. 고정 대기/폴링 오버헤드는 기록한다.

### 5.4 실시간성 주장의 한계

`observed max` / `p99`는 측정 결과이고 **formal WCET가 아니다**. Linux GPU 디바이스 드라이버와 하드웨어 간섭은 일반적으로 엄격한 Hard Real-Time 보장을 제공하지 않는다. 연구의 성과는 **실측 Tail Latency와 Deadline Miss의 개선**으로 표현한다.

### 5.5 문제 발견·정의·해결·개선 검증 절차

기능 구현 자체를 성과로 간주하지 않는다. GPU Compiler/Runtime, PREEMPT_RT, AUTOSAR Adaptive, SPE FreeRTOS의 각 주요 작업은 아래의 증거 루프를 거친다.

1. **문제 관측:** 어떤 요청/사용자/서비스 경로에서 어떤 증상이 재현되는지 기록한다.
2. **문제 정의:** workload, release/deadline/priority, 이벤트 경계, metric, baseline 및 실패 조건을 실험 전에 명시한다. “느리다/불안정하다”만으로 문제를 정의하지 않는다.
3. **Baseline 수집:** 동일한 고정 입력/arrival trace, 빌드/환경/부하에서 raw 결과를 저장한다. CPU/GPU/R5 Clock Domain을 구분한다.
4. **원인 분리:** Queueing, CPU wake-up, Runtime dispatch, CUDA submit/실행/completion, Middleware/IPC, Monitor를 가능한 범위에서 분리하고 경쟁 가설을 검증한다.
5. **개입 및 기준 사전 선언:** 해결 메커니즘, 부작용, 안전/rollback 조건, correctness, 주요 목표 metric 및 비회귀 metric을 변경 전에 정한다. 숫자 기준은 baseline과 응용 요구로 정당화하며 결과를 본 뒤 유리하게 선택하지 않는다.
6. **통제 비교:** 주요 변수 한 번에 하나씩 변경하고, 같은 workload/configuration/measurement path를 사용한다. 불리하거나 효과가 없는 결과도 보존한다.
7. **결론과 반복:** 문제를 solved / improved / unresolved / regressed로 분류하고 데이터와 한계를 명시한다. 원인이 밝혀지지 않으면 성공으로 선언하지 않는다.

최종적으로 의미 있는 성과는 **문제의 재현 → 원인 증거 → 타깃 개입 → 정확성/장애 검증 → 동일 조건 전후 비교 → trade-off 및 한계 보고**로 설명할 수 있어야 한다. 모든 지표를 개선할 필요는 없으나, 주장한 각 핵심 기여에 대해 재현 가능한 문제 해결 증거가 필요하다. 실제 수치가 나오기 전에는 threshold나 개선율을 꾸며 넣지 않는다. `docs/problem_discovery_and_improvement.md`의 문제 기록 Template을 사용한다.

---

## 6. GPU Kernel 직접 설계: 대상과 구현 원칙

### 6.1 Kernel 개발 순서

**K0:** Vector Add / Element-wise — CUDA API, indexing, validation smoke test.  
**K1:** Naive FP32 GEMM — `C[M,N] = A[M,K] @ B[K,N]`, 2D Thread mapping.  
**K2:** Shared-memory tiled GEMM — block tile, tile loop, coalescing, CUDA events.  
**K3:** Output-row sliced GEMM — `row_begin`, `row_end`; Slice마다 **전체 K reduction** 수행.  
**K4:** Multi-Variant GEMM — configurable slice rows, warps/blocks, dtype choices; correctness preserved.  
**K5(확장):** Conv2D with independent output-channel/spatial slicing and halo handling.  
**K6(확장):** Residual/MLP graph with intermediate lifetime constraints.

### 6.2 잘못된 Slicing 방식 피하기

올바른 Output-Row Slicing:

\[
C[i,j]=\sum_{k=0}^{K-1}A[i,k]B[k,j],\quad i\in[r_{start},r_{end})
\]

Slice들은 **출력 `C`의 서로 겹치지 않는 행 영역**을 쓰고, 서로 다른 Slice는 입력 A/B를 읽기만 한다. 이때 K reduction은 완전히 수행되므로 별도의 Partial Sum 병합이 없다.

반면 **K축을 나누는 Slicing**은 여러 Partial Sum을 만드는 것이므로 Reduction Buffer/병합/동기화/부동소수점 연산 순서가 필요하다. 초기에는 금지.

### 6.3 CUDA API 수준 Kernel 인터페이스 예시

```cpp
// 구현 목표 인터페이스 예시 (아직 컴파일/검증된 코드 아님).
// row_begin/end는 [0, M]이고 row_begin < row_end.
void launch_gemm_rows_fp32(
    const float* A,
    const float* B,
    float* C,
    int M, int N, int K,
    int row_begin, int row_end,
    cudaStream_t stream);
```

커널 인덱싱은 글로벌 출력 Row를 사용해야 한다. 경계 조건을 검사하고 1 이상의 유효 행을 쓰는지 검증한다. Unsliced 결과와 Sliced 결과는 허용 오차 내에서 일치해야 한다.

### 6.4 필수 정확성 테스트

- M,N,K가 Tile 크기의 배수가 아닌 경우.
- 1행 Slice, 작은 Shape, 매우 큰 Shape, 0/음수/범위 밖 Slice 요청의 에러 처리.
- 1,2,4,8,16 Slice 결과 비교.
- Tail Slice `(M % S != 0)`.
- NaN/Inf 정책 및 입력 유효성.
- FP32 참조 결과와 비교 (`max_abs_error`, `max_rel_error`; 예외적으로 near-zero 처리).
- `cuda-memcheck` 또는 설치된 버전의 Compute Sanitizer로 out-of-bounds/race 점검.
- 경합 테스트: 각 Slice가 서로 다른 C 영역만 쓰는지 확인.
- 허용 오차는 dtype, 행렬 크기 및 reduction 길이의 영향을 반영하여 문서화; 일률적 `1e-6` 강요 금지.

### 6.5 GPU 최적화 검사 항목

- Thread/Block/Warps 매핑, Occupancy, Register Count, Shared Memory.
- Tile Size와 Kernel Slicing은 별개 차원으로 실험.
- Global Memory Coalescing, Vectorized Load, Shared Memory Bank Conflict.
- Launch Overhead vs GPU Busy Time.
- `cudaGetLastError` 및 `cudaStream` 완료 후 에러 처리.
- 성능은 cuBLAS/cuBLASLt/TensorRT보다 느릴 수 있음. 성능 절대값보다 **Blocking-Throughput Trade-off** 연구가 핵심.
- `cudaGraph`를 사용할 경우 실행 전체가 한꺼번에 큐잉되어 Scheduler 개입 능력을 줄일 수 있으므로 초기 범위 제외. 후속 별도 실험.

---

## 7. MLIR Compiler: 구현 요건

### 7.1 왜 MLIR인가

MLIR은 모델 연산(IR), Loop/Tile 변환, GPU 프로그래밍, LLVM/NVVM Lowering을 위한 컴파일러 인프라를 제공한다. **MLIR 자체가 자동으로 GPU 연산을 최적화하거나 우선순위 스케줄링을 수행하는 것은 아니다.** 프로젝트의 차별점은 직접 구현할 Custom Pass와 Cost Model이다.

### 7.2 단계별 IR 파이프라인

```text
Input: linalg.matmul + shape/target metadata
   -> canonicalize / shape check
   -> rt-mlir-analyze-dependencies     (custom Analysis)
   -> rt-mlir-check-slice-legality    (custom Legality)
   -> rt-mlir-generate-variants       (custom Transform)
   -> rt-mlir-annotate-costs          (custom Analysis/Metadata)
   -> tiled/vector/scf/gpu lowering  (version-pinned MLIR infrastructure)
   -> GPU/NVVM dialect
   -> PTX / CUBIN (CUDA toolchain verified)
Output:
   kernel binary(ies)
   manifest: shapes, slice ranges, cost records, memory and dependencies
```

실제 Pass 순서/이름은 설치 버전의 `mlir-opt --help`, GPU/NVVM 타겟, Target Architecture, CUDA Toolchain 지원에 따라 확정한다. 문서에 적힌 이름은 **직접 구현할 Pass의 제안 이름**이다.

### 7.3 필수 Custom Pass 세트

**A. `rt-mlir-analyze-dependencies`:** Tensor Shape, Producer/Consumer, Side Effect, Buffer Alias, Broadcast, Reduction 인식. 최소 GEMM에서 분석 결과 출력.

**B. `rt-mlir-check-slice-legality`:** 독립 출력 영역/Write Conflict 여부 검증. Reduction/Atomic/Dynamic Shape 안전성 검사. 거부 사유를 로깅.

**C. `rt-mlir-generate-variants`:** Unsliced/Fixed Slicing/Multi-Version 계획을 IR로 표시 및 변환. 실제 분리된 Kernel Launch 경계를 생성해야 함.

**D. `rt-mlir-cost-annotate`:** `estimated_runtime_ns`, `max_slice_ns`, `launch_count`, `temporary_memory_bytes`, `confidence` 등 기록.

**E. `rt-mlir-emit-execution-plan`:** C++ Runtime이 로딩할 Manifest 생성. Manifest와 Binary의 Hash/Version/Shape/ABI 일치 검증.

### 7.4 Compiler 출력의 예시 Manifest

```json
{
  "schema_version": 1,
  "model_id": "gemm_fp32_m1024_n1024_k1024",
  "target": {"arch": "sm_87", "backend": "cuda"},
  "dtype": "fp32",
  "shape": {"M": 1024, "N": 1024, "K": 1024},
  "variants": [
    {
      "id": "unsliced",
      "slice_count": 1,
      "slices": [{"row_begin": 0, "row_end": 1024}],
      "profile_id": "pending"
    },
    {
      "id": "rows_4",
      "slice_count": 4,
      "slices": [
        {"row_begin": 0, "row_end": 256},
        {"row_begin": 256, "row_end": 512},
        {"row_begin": 512, "row_end": 768},
        {"row_begin": 768, "row_end": 1024}
      ],
      "profile_id": "pending"
    }
  ],
  "binary_sha256": "TO_BE_FILLED_BY_BUILD"
}
```

**주의:** 위 JSON은 샘플 명세이며 `estimated_*` 측정값을 꾸며 넣지 않는다. 결과에 재현 가능한 Profile ID와 메타데이터 출처를 연계한다. 실제 Manifest는 Index/Offset/Bounds, Alignment, Buffer 크기, Device Capability 및 Artifact Hash도 포함해야 한다.

### 7.5 Compiler 테스트

- `FileCheck`를 사용한 입력/출력 IR 구조 검증.
- 적법한 MatMul에 대한 1/2/4/8 Slice 생성 검증.
- 위험한 Reduction/Alias/Dynamic Shape에 대한 거부 검증.
- CUDA Binary 링크/로딩 테스트, `sm_87` 확인.
- CPU Reference 및 CUDA Unsliced/Sliced 결과 수치 검증.
- 불변 조건: 출력 영역 합집합 = 전체 출력, 교집합 = 공집합, K축 완전 Reduction, Buffer Lifetime 충족.
- Compiler Crash 및 잘못된 IR 방지: `mlir-opt` verifier, 디버그 빌드, Sanitizer 사용.

### 7.6 두 경로의 정직한 구분

**Track A (빠른 실행 증거):** 손으로 작성한 CUDA Kernel + C++ Scheduler로 Blocking 문제와 Slicing 가치를 재현.  
**Track B (핵심 컴파일러 기여):** MLIR Pass가 Track A에서 확인한 Kernel 구조/Variant를 **실제 IR 변환과 GPU Code Generation으로 자동 생성**.  

둘은 독립 실행 테스트를 유지하며 **Track B가 작동하기 전에는 '자체 MLIR GPU Compiler 완료'라고 기록하지 않는다.**

---

### 7.7 진짜 Compiler 개발의 필수 증거

**최소 인정 기준:**
- C++ Out-of-tree MLIR Pass가 `linalg.matmul` 또는 정규화된 compute region의 독립 가능한 출력 Slice를 분석한다.
- 기존 IR과 변환된 IR은 눈으로 비교 가능한 의미 있는 차이가 있다.
- Pass가 생성한 둘 이상의 독립 `gpu.launch_func` 실행 경계(또는 정당화된 동등 구조)를 관찰한다.
- host launch descriptor/manifest와 실제 GPU 바이너리를 생성한다.
- CUDA Driver/Runtime에서 해당 바이너리 또는 등록된 생성 모듈을 로딩하여 실행한다.
- `FileCheck` + numerical tests + Compute Sanitizer가 통과한다.

**실패 사례:** Python Script가 JSON에 `slice_count`만 작성하고 손으로 만든 CUDA kernel을 파라미터만 바꿔 실행. 이는 `runtime kernel dispatch`로서는 가치가 있으나, `MLIR GPU Compiler Pass 구현`이라고 강조하기에는 부족하다.

**GPU 실행 제어 계약:** 컴파일러가 독립적인 GPU 함수를 생성해도 모든 Slice를 한 번에 CUDA Queue에 제출하면 Runtime이 경계별 우선순위를 선택할 수 없다. **실행 가능한 별도 Kernel Variant + Slice Launch Descriptor를 생성하고, Host C++ Runtime이 실제 Launch 시점을 제어**해야 한다. 필요하면 `gpu.func`/`gpu.launch_func`는 GPU 코드생성 및 구조 검증에 사용하되, Host Launch Emission과 Scheduler Dispatch를 연결하는 ABI를 구현해야 한다. NVIDIA의 Runtime API로 직접 로딩/호출하는 경로와 MLIR 실행 엔진 경로의 차이를 문서화한다.

---

## 8. C++ Runtime 및 GPU Scheduler

### 8.1 핵심 모듈

- `RequestManager`: Request 입력, Timestamp, ID, Admission, Drop/Timeout 정책.
- `ReadyQueue`: 우선순위 및 Deadline 정렬.
- `DeadlineScheduler`: 다음 Slice 또는 다음 Request 선택.
- `VariantSelector`: 현재 Slack/Deadline/Memory와 Cost Model을 이용해 1/2/4/8... Variant 결정.
- `GpuDispatcher`: CUmodule/CUfunction 또는 CUDA Runtime Kernel Dispatch.
- `CompletionTracker`: CUDA Event, Stream Query, CPU Callback(제약 확인) 등 비차단 완료 감시.
- `MemoryArena`: 정적 GPU/Unified Memory Buffer 및 재사용.
- `TraceRecorder`: CPU 단조 시계, CUDA Event, 요청 상태 및 실패 원인 기록.
- `HealthMonitor`: Stale/Dropped/Timeout 대응(후속 SPE 연동 가능).

### 8.2 가장 먼저 구현할 정책

1. **FIFO unsliced**: 가장 단순한 기준.
2. **CUDA Priority Stream unsliced**: NVIDIA 제공 Priority 힌트 baseline.
3. **Fixed-Priority slice-level**: 높은 우선순위가 준비되면 다음 Dispatch에서 최우선.
4. **EDF slice-level**: 절대 Deadline 기준 선택(동일 우선순위 클래스 안에서 사용 가능).
5. **Fixed slicing**: 고정 2/4/8/16.
6. **Adaptive variant selection**: Deadline/Slice Cost 기반 후보 선택, 기존 정적 후보보다 나은지 검증.

### 8.3 동일한 GPU 실행 경로 정의

**MVP는 Scheduler가 GPU를 직렬적으로 소유하는 모델**로 만든다.

- Low-priority의 **Slice 하나만 제출**한다.
- 완료/이벤트 확인 후 다음 Slice를 제출하기 전 Ready Queue를 검사한다.
- High-priority 요청이 들어오면 **이미 실행 중인 Slice를 즉시 선점하지 않고** 다음 Slice 선택 시점에 배정한다.
- 전체 추론이 여러 Operator를 포함하면 Operator 간 Dependency 및 Activation Lifetime을 지킨다.
- 이 직렬 모델의 결과를 먼저 확정한 후, 별도의 실험으로 **Concurrent CUDA Streams**를 추가한다.

**왜 이렇게 하나?** CUDA Streams에 Low-priority Slice를 전부 미리 밀어 넣으면 소프트웨어 Scheduler가 Slice 경계에서 우선순위를 다시 결정하기 어려워지고 실험 해석이 복잡해진다.

### 8.4 Scheduler 의사코드 (정확한 구현 아님)

```cpp
while (running) {
    ingest_new_requests();
    update_completion_events_nonblocking();
    update_deadlines_and_metrics();

    if (gpu_dispatch_slot_available()) {
        auto next = select_next_ready_job(policy);
        if (next) {
            auto slice = next->next_ready_slice();
            if (slice && dependencies_satisfied(slice)) {
                dispatch(slice, selected_stream);
                register_completion_event(slice);
            }
        }
    }

    wait_for_event_or_short_timeout();
}
```

**구현 제약:**

- CUDA API 호출이 동기화/직렬화/잠금 지연을 일으키는지 측정.
- CUDA Callback 내부에서 부적절한 CUDA API 호출 금지. 안전한 Callback/Completion 관리.
- CPU Thread Scheduling과 GPU Scheduling 분리: 프로파일링과 제어 스레드를 가능하면 분리.
- `SCHED_FIFO`의 과도한 높은 우선순위/Busy Loop는 시스템 응답 불능을 만들 수 있음. 적절한 Block/Timeout, 소프트웨어 Watchdog 필수.
- 데이터 공유/동기화 시 Deadlock, Priority Inversion 점검.
- 커널 실패, OOM, Deadline Miss, Missing Event 등 예외 경로를 구현.

### 8.5 Cost Model 초안

\[
\widehat{T}_{job}(v)=\sum_{s \in v} \widehat{T}_{gpu}(s)
+N_{launch}(v)\widehat{T}_{launch}
+\widehat{T}_{sync}(v)+\widehat{T}_{memory}(v)
\]

\[
\widehat{B}(v) = \max_{s\in v} \widehat{T}_{slice}(s)
+\widehat{T}_{scheduler\_gap}
\]

- 실제 GPU Slice 시간에는 이미 Kernel 내부 메모리 비용이 들어가므로 **같은 비용을 중복 계상하지 않음**.
- Launch/Sync 비용도 Host Wall Time과 GPU Time 중 어떤 값에 들어갔는지 구분한다.
- 프로파일링은 Shape/Power Mode/Temperature/Build Hash에 연결한다.
- CPU Scheduling 지연, GPU Queueing, GPU 실행, 애플리케이션 총 Response를 각각 측정하고 Cost Model 보정.
- 하나의 `Blocking Bound`는 복잡한 동시 GPU 실행 환경에서 자동으로 성립하지 않는다. 초기 직렬 제출 정책에 한정한 경험적 상한으로 설명한다.

### 8.6 Variant 선택: 기본 정적 선택과 진짜 Run-Time Adaptive Slicing의 구분

**M3 기본(선행 필수):** 요청 Admission 시 Shape/ABI/Memory/Profiling 조건을 검증하고 미리 생성된 Variant 중 하나를 고른다. Request 도중 Variant는 고정되지만 **각 Slice 완료 때 우선순위/Deadline을 재평가하여 다음 Request를 선택**한다. 이 단계의 올바른 표현은 `profile-guided variant preselection + runtime scheduling`이다.

```text
1. 후보 variants 확인: unsliced / rows_2 / rows_4 / rows_8 / rows_16
2. legality, binary_hash, ABI, dtype, shape, memory budget 확인
3. calibrated p95 slice time 및 측정 오차/큐 지연 기반 feasibility 확인
4. HP Blocking Budget과 LP Throughput 제약을 충족하는 가장 저비용 선택
5. 모든 Slice를 미리 제출하지 않고 1개(또는 별도 실험의 제한 깊이)씩 제출
6. 완료 이벤트마다 새로운 HP 요청/Deadline을 보고 다음 실행 대상 선택
7. infeasible: 사전에 정의한 reject/degrade/fallback 정책, 이유 기록
```

**M3+ 심화(취업 경쟁력 강화):** LP 요청을 실행하는 중 HP Request가 도착하거나 도착이 임박하면, **아직 완료하지 않은 출력 영역의 다음 Slice 크기**를 선택해 조정한다. 실행 중인 Kernel을 중단하거나 CUDA Stream Priority가 강제 선점한다고 가정하지 않는다.

```text
LP GEMM output: [0, 1024)
  dispatch rows [0,256); complete; cursor=256
  HP next release imminent => smaller LP slice
  dispatch rows [256,320); complete; cursor=320
  HP released => dispatch HP, wait for completion
  resume LP from cursor 320; no overlap / no missing rows
```

**상태 및 정확성 불변 조건:** `0 <= cursor <= M`; 완료한 모든 Output Row 범위의 합집합은 정확히 `[0,cursor)`이며 교집합은 공집합; In-flight Slice는 완료 확인 전 Cursor를 확정하지 않음; 모든 Slice가 동일 Operation/ABI/Input Snapshot, Kernel Scratch 상태를 공유; Cancellation/Failure는 Result 유효성 표시; 위험한 Reduction/K-axis Partition은 거부. 형상/Alignment/Tile과 독립 출력 범위를 반드시 고려.

**이 기능을 구현하기 전에는 'Dynamic Kernel Resizing'이라고 발표하거나 이력서에 쓰지 않는다.**

---

### 8.7 GPU 직렬 실행/동시 실행 공정 비교 및 Inflight 제한

`one inflight slice + serialized dispatcher`는 인과관계 분석에 좋은 MVP이지만 자원을 놀릴 수 있고 성능이 낮은 Baseline에만 유리할 수 있다. **실제 GPU 경쟁 환경에서의 가치를 보려면 동시 실행 비교가 필수**다.

필수 구분:
- **Serial mode:** 1 in-flight, scheduling boundary 효과와 원인을 분석.
- **Controlled-concurrency mode:** bounded in-flight depth (1/2/4), 별도 Priority Streams, 정책 기반 LP admission.
- 동일한 request stream의 HP E2E response, LP throughput, GPU utilization, worst observed blocking을 공정하게 비교.
- CUDA Stream Priority는 실행 중인 work를 즉각 강제 선점하지 않는 **힌트**다.

### 8.8 런타임 예외 경로 및 Deadlines

- Request State를 `QUEUED → ADMITTED → RUNNING → COMPLETED/LATE/FAILED/DROPPED/CANCELLED`로 정의하되, **완료/Deadline 위반을 서로 독립 속성**으로 저장한다(늦게 완료한 정상 출력과 GPU 오류를 구분).
- GPU 작업이 이미 실행 중이면 Cancel 요청이 들어와도 **즉시 Kernel 중단을 보장하지 않음**. Slice 경계에서 잔여 분량을 폐기하고 결과를 `CANCELLED`로 보고한다.
- 입출력 Tensor 및 CUDA Event의 소유권/참조카운트 또는 상태 기반 Lifetime을 구현한다.
- Admission은 모델링된 실행 가능성에 근거한 경험적 정책이며 Hard RT 인증 보증이 아님.
- `SCHED_FIFO` 루프에서 polling/busy-spin 금지; eventfd/condition variable/timeout을 사용한다.

---

## 9. 메모리 관리 및 데이터 레이아웃

### 9.1 Memory Arena

- Request마다 `cudaMalloc/cudaFree`하지 않도록 초기 Buffer를 할당하고 재사용한다.
- Shape, dtype, alignment, lifetime, stream sync를 기록한다.
- 서로 다른 Request가 동시에 참조 중인 Input/Output Buffer를 재사용하지 않는다.
- Slice들은 C 출력의 비중첩 범위를 공유하며 A/B Read-only Pointer를 재사용한다.
- AGX Orin의 공유 메모리 구조여도 CUDA 메모리 접근 규약과 동기화는 필요하다.

### 9.2 Layout

초기에는 `row-major FP32`로 고정한다. NCHW/NHWC Reformat, FP16/Tensor Core를 첫 버전부터 넣지 않는다. 이유는 Scheduling의 효과와 Layout/Precision 효과가 섞이기 때문이다.

확장 순서: `FP32 GEMM` → `FP16 GEMM` → `Conv2D NCHW` → 선택적 Reformat/Tensor Core.

### 9.3 메모리 평가

- Peak Device Memory / Arena bytes / Temporary workspace / CUDA Context overhead 구분.
- Host pinned memory 사용 여부와 H2D/D2H 비용 구분.
- Slice 수가 늘어나도 출력 C를 각 Slice마다 별도로 할당하지 않는 설계를 우선.
- `cudaMallocAsync` 등 allocator는 선택 실험으로 분리.

---

## 10. 실시간 Linux 및 RTOS의 실제 역할

### 10.1 Linux + PREEMPT_RT

**기본 시스템:** 설치된 일반 Jetson Linux에서 P0 기능 구현.  
**추가 비교:** 동일한 하드웨어/전력 모드/Workload로 PREEMPT_RT Kernel에서 측정.

측정 항목:

- CPU `cyclictest` 스케줄링 지연 분포.
- `SCHED_OTHER` vs `SCHED_FIFO` / `SCHED_RR`.
- CPU Affinity, IRQ/Host Thread 간섭.
- GPU Submission 지연 및 End-to-End Response 차이.
- CPU Priority Inversion, Mutex/Lock 등.

**중요 제한:** PREEMPT_RT 설치/부트 전환은 기존 연구 장비를 중단시킬 수 있다. 재부팅/변경 전 사용자에게 영향 분석/복구 방안/안전 시점을 요청한다. 일반 Kernel과 RT Kernel은 반드시 같은 환경/조건에서 별도로 측정한다.

### 10.2 Cortex-R5 FreeRTOS (M6 최종 통합 목표)

NVIDIA SPE SDK/문서가 현재 설치된 L4T 버전에서 **AGX Orin을 지원하는지 확인**한다. SPE는 AON 클러스터의 별도 Cortex-R5 기반 펌웨어 실행 환경이다.

가능한 실험:

- Heartbeat: Linux Runtime → R5 FreeRTOS (시퀀스 번호/상태/시각).
- R5 Task: Periodic receive / watchdog check / timeout event.
- Deadline Miss / 과도한 지연 감지 시 Error Flag 전달.
- IVC round-trip latency 및 메시지 손실/재시도 테스트.
- Linux 측 비정상 종료/지연 시 R5가 무엇을 관측할 수 있는지 확인.

**주의:** 서로 다른 CPU의 Clock Domain 동기화 없이 Linux Timestamp와 R5 Timestamp를 직접 빼지 않는다. Round-trip 또는 clock-sync 보정, monotonic source 정의 필요. IVC channel을 활성화하거나 SPE Firmware를 반영하려면 Device Tree, Firmware Flash가 필요할 수 있다. 사용 허가 없이 시도하지 않는다.

### 10.3 Optional 안전성 용어

- Heartbeat Watchdog 구현은 오류 관측 프로토타입.
- 'ASIL 지원', '기능안전 검증 완료', '고장 감내 인증' 등의 표현 사용 금지.
- Deadline 감시가 실제 Safety Controller처럼 동작한다고 주장하지 않는다.

---

### 10.4 PREEMPT_RT 및 POSIX 실시간 시스템 심화

#### 10.4.1 세부 목표

CPU 스케줄링이 GPU 작업 제출 시점에 미치는 영향을 마이크로초 단위로 관측하고, 실제 GPU Job Response Time을 CPU Queueing / Submission / GPU Execution / Result Delivery로 분해한다.

정의 예시:

```text
end_to_end_response = t_client_receive - t_request_release
runtime_response    = t_result_ready - t_runtime_admission
CPU dispatch delay  = t_cpu_dispatch - t_cpu_wake
GPU submission delay= t_gpu_enqueue - t_runtime_pick
GPU wait/execute    = t_gpu_complete - t_gpu_enqueue
```

절대시각은 Linux 측 동일 `CLOCK_MONOTONIC` 또는 명시적으로 통일한 Clock Domain에서 기록한다. GPU CUDA Event는 GPU 완료 및 실행 측정에 쓰되 CPU Clock과 직접 빼기 전에 정합성/대응을 검증한다.

#### 10.4.2 구현 필수 사항

1. **C++ `RtThread` 모듈:** Thread Policy, priority, affinity, stack 및 주기적 wake 설정. 실패하면 권한 오류·스케줄러 미지원 등 이유 기록.
2. **POSIX Synchronization 실습:** Mutex/condition variable/eventfd, bounded queue, producer–consumer, priority inheritance (`PTHREAD_PRIO_INHERIT`) 유무 비교.
3. **Periodic Release Generator:** Fixed Period / Sporadic / Bursty arrivals, 오버런 및 누락된 주기 탐지.
4. **CPU Interference Injector:** 일반 부하와 RT 우선순위 부하를 CPU에 배치해 지연 재현. 전체 시스템의 GUI/SSH를 잠그는 무한 SCHED_FIFO 루프 절대 금지.
5. **Tracing:** `cyclictest`, `trace-cmd`/ftrace, `/proc/<pid>/sched`, Nsight Systems 등 사용. 실제 설치 가능 여부 확인.
6. **`mlockall`/미리 할당:** 필요시 및 적절한 권한 하에서 페이지 폴트 감소 실험. 메모리 전체 잠금으로 시스템 자원을 고갈시키지 않는다.
7. **Kernel A/B:** 동일 JetPack/L4T/하드웨어·클럭·전력 모드·Workload에서 일반 Linux와 PREEMPT_RT를 분리하여 비교.

#### 10.4.3 스케줄링 이론 검증

단일 코어, 독립적인 주기 Task, Fixed-Priority Preemptive Scheduling, 적절한 가정 아래의 고전적인 Response-Time Analysis (RTA)를 별도 CPU-only 테스트로 구현한다.

`R_i^(k+1) = C_i + B_i + Σ_{j∈hp(i)} ceil(R_i^(k)/T_j) C_j`

- `C_i`: 해당 Task의 CPU 실행시간 상한(실측 P99가 아님)
- `B_i`: 낮은 우선순위 작업 등으로 인한 분석 가능한 Blocking
- `T_j`: 높은 우선순위 Task의 최소 주기 또는 최소 도착 간격
- `hp(i)`: Task `i`보다 높은 우선순위 Task 집합

이 분석은 **처음에는 CPU-only로** 구현한다. GPU 장치 요청을 포함한 End-to-End WCET 보장으로 확장하지 않는다. GPU 간섭과 커널 실행에 대해 신뢰할 수 있는 Worst-case Bound를 확보하기 전에는 예측/실측 기반의 Soft Real-Time 분석으로 표현한다.

#### 10.4.4 `SCHED_DEADLINE` 고급 확장

Linux 커널이 지원하고 적법한 권한이 확보된 경우 `runtime/deadline/period` 예약을 활용해 EDF 기반 스케줄링 정책을 실험한다. Linux Admission Control의 성공/거절 결과, CPU 소비량 초과 시 throttling, Deadline Miss를 기록한다. **CPU 예약이 GPU 완료시간을 보장하는 것은 아니다.** 정책 변경은 고립된 테스트 프로세스에서만 수행한다.

#### 10.4.5 우선순위 역전(Priority Inversion) 실험

- Low priority가 Mutex를 보유
- High priority가 동일 Mutex를 기다림
- Medium priority가 CPU를 선점해 Low priority의 lock release 지연
- `PTHREAD_PRIO_INHERIT` 적용 전후 High priority의 Blocking Time 비교
- 실험 이외의 전역 라이브러리/스케줄러 설정 변경 없음

#### 10.4.6 장애 주입 및 시스템 생존성

- Periodic Task Overrun / Lost Wakeup
- Queue Saturation / Backpressure
- Deadline Infeasibility / Admission Rejection
- CPU Spike / Memory Pressure (bounded)
- Graceful Shutdown / Cancellation / Recovery

모든 Fault Injection은 **사용자 공간의 통제된 합성 부하**로 구현한다. 시스템 전체 GPU Hang을 의도적으로 유발하지 않는다.

#### 10.4.7 완료 게이트

- `SCHED_OTHER/FIFO/RR`에서 일관된 지연 측정 데이터 제공; `DEADLINE`은 장비 지원 시 추가
- CPU-only RTA 구현 + 분석 가정 명시 + 예측과 실측의 차이 보고
- Priority Inversion 재현 및 `PRIO_INHERIT` 효과 측정
- CPU/Runtime/GPU 단계별 타임라인 제공
- RT Kernel 적용 전 승인/복구안 확인 및 동일 조건 A/B 실험

### 10.5 SPE Cortex-R5 FreeRTOS 및 IVC 심화

#### 10.5.1 시작 조건

- 설치된 L4T 정확한 버전 확인 (`/etc/nv_tegra_release` 등)
- 해당 버전에 호환되는 NVIDIA SPE SDK 및 IVC 예제 확인
- 현재 Device Tree/IVC Channel 및 SPE 펌웨어 상태 판별
- 현 AGX Orin 연구 환경의 백업·복구 경로와 펌웨어 작업 승인 확보

NVIDIA Jetson SPE 공식 문서의 예제는 일부 환경에서 IVC Channel 활성화를 위해 Device Tree 변경/재플래시를 요구한다. 초기에는 **실물에 손대지 않는 Protocol Emulator**를 만든다.

#### 10.5.2 FreeRTOS에서 직접 구현할 Task

| Task | 기능 | 핵심 RTOS 기법 |
|---|---|---|
| `RxTask` | IVC Packet Receive/Validation | Queue, Task Notification |
| `DeadlineMonitorTask` | Heartbeat 주기·응답 Timeout 검사 | Periodic Timer, bounded critical section |
| `FaultStateTask` | HEALTHY/SUSPECT/FAILED/RECOVERING 전이 | FSM, Event Group |
| `TxTask` | R5 상태/오류 Notification 전송 | Message Queue, priority |
| `DiagnosticTask` | Queue High-water/CPU load/Task stack 수집 | Run-time stats, stack watermark |

이 중 일부는 실제 리소스에 따라 합치고 우선순위/최소 Stack 및 CPU Budget을 측정한다. 수동으로 설정한 수치는 실측 완료 전에는 임시값으로 표시한다.

#### 10.5.3 펌웨어 설계 심화

- `xTaskCreateStatic` 등 정적 Task/Queue 메모리 할당을 우선 고려
- Interrupt-safe API와 일반 Task API 구별
- Queue Full 정책: Drop-new, Drop-old, Backpressure 중 하나를 명시하고 단위 테스트
- Sequence Number, Payload Length, Version, CRC/Checksum, Session ID를 포함한 IVC Message 형식
- 재부팅/Session Restart에 따른 이전 Heartbeat 무효화
- Timer Wraparound, Duplicate, Reordering, Missing Packet 처리
- 정기적 상태 통지 주기에 따른 Detection Latency 및 False Alarm 측정
- Linux의 GPU Scheduler와 독립적인 Task; GPU 실행 코드를 R5에 직접 보내지 않음

#### 10.5.4 프로토콜 예시

```c
typedef struct {
    uint16_t version;
    uint16_t kind;             // HEARTBEAT / FAULT / ACK / STATUS
    uint32_t payload_bytes;
    uint64_t session_id;
    uint64_t sequence;
    uint32_t runtime_state;
    uint32_t health_flags;
    uint32_t checksum;
} RtMlirIvcHeader;
```

이는 프로젝트가 정의한 가상의 Wire Protocol이므로 실제 NVIDIA IVC Driver/API에 맞춰 패킹, 정렬, Endianness, 동시성 및 장치 접근 방법을 조정한다. Linux와 R5의 Clock Domain을 동기화하지 않고 원격 Timestamp끼리 직접 빼지 않는다.

#### 10.5.5 Fault State Machine

```text
 INIT → HEALTHY
 HEALTHY → SUSPECT    (Heartbeat missed once)
 SUSPECT → HEALTHY    (valid heartbeat + matching session)
 SUSPECT → FAILED     (deadline/sequence threshold exceeded)
 FAILED → RECOVERING  (authorized application-level restart request)
 RECOVERING → HEALTHY (new session + consecutive valid checks)
```

안전한 1차 실험은 **복구 요청을 Linux Runtime에 전달하고, CPU 애플리케이션 수준에서 Restart/Fallback하는 것**이다. GPU 강제 리셋, 시스템 Power Cycle, 외부 장치 구동은 이 프로젝트의 기본 범위에서 제외한다.

#### 10.5.6 완료 게이트

- SPE 실물에 FreeRTOS Task 실행 증거와 Firmware Build Hash
- IVC Round-trip/Timeout/Packet Loss/Recovery 테스트 결과
- Queue/Stack 사용량, R5 자체 Task Jitter 및 Detection Latency
- Protocol Emulator 대비 실물의 차이 분석
- 펌웨어 업데이트 전 승인/백업/복구 기록

### 10.6 RTOS와 AUTOSAR 표준의 경계 및 과장 금지

- Linux `PREEMPT_RT`는 CPU 커널 선점 특성을 바꾼다. GPU preemption이나 strict worst-case latency guarantee가 아니다.
- Jetson AGX Orin SPE Cortex-R5에서 `FreeRTOS` 펌웨어를 활용할 수 있지만, BSP/L4T 및 flashing/IVC 설정 확인과 승인 필요.
- AUTOSAR Adaptive는 POSIX 기반 플랫폼 표준이다. `vsomeip`만으로 Adaptive Platform 전체 통합을 주장하지 않는다.
- AUTOSAR CAPI 1.0은 2026-08-20 공개되었으나 사용권/빌드 대상/AGX Orin 실동작 여부는 별도 검증해야 한다.
- AUTOSAR/FreeRTOS는 중요한 최종 통합 성과지만, 그 자체가 **선행 연구 대비 Compiler 신규성의 대체물은 아니다**.

---

## 11. AUTOSAR Adaptive 통합 설계 (M5 최종 통합 목표)

### 11.1 왜 Adaptive인가

Jetson AGX Orin은 Linux/POSIX 기반 고성능 프로세서 플랫폼이므로 MCU 중심의 **AUTOSAR Classic**보다 프로세스/서비스 지향의 **AUTOSAR Adaptive**와 맞는다. Classic의 BSW/MCAL/RTE와 Adaptive의 `ara::com`/`ara::exec`를 혼동하지 않는다.

### 11.2 최소 서비스 구성

```text
PerceptionClient      ---- Request ---->   InferenceService
(sensor data / input)                     (Compiler Runtime)
        ^                                       |
        |                                   inference result
        +---------------- Result ---------------+

HealthMonitorService <-- status / miss / timeout --> InferenceService

Platform: [Execution Management] [Communication Management]
```

API 초안:

```text
InferenceRequest {
  request_id, model_id, absolute_deadline_ns,
  priority_class, input_metadata, payload_reference
}
InferenceResult {
  request_id, status, completion_time_ns,
  deadline_miss, output_metadata, payload_reference
}
RuntimeHealth {
  queue_depth, active_job, missed_deadlines_total,
  last_heartbeat_ns, gpu_error_code
}
```

초기에는 같은 프로세스 내 Local IPC 또는 Unix Socket으로 서비스 구현 후, Middleware 비용을 측정 가능한 형태로 바꾼다. SOME/IP에 대용량 이미지/텐서를 무조건 복사하지 않는다. IPC 메시지는 메타데이터/참조 중심으로 설계하고 Payload 비용을 별도 측정한다.

### 11.3 AUTOSAR 구현 경로

1. **공식 AUTOSAR Adaptive 사양:** `ara::com`, `ara::exec`, Application Manifest, Service Interface/Instance를 학습.
2. **AUTOSAR CAPI:** 실제 소스와 라이선스 확인, 현재 Jetson에서 재현 가능한 빌드 가능성 평가. CAPI는 community-source지만 상업적 이용/IP 조건 제한이 있다. 자동으로 permissive 오픈소스라고 가정하지 않는다.
3. CAPI 구현/호환성이 어렵다면 **COVESA vsomeip**로 SOME/IP 서비스 프로토타입을 만든다. **이 경우 'AUTOSAR Adaptive 규격과 연계 가능한 SOME/IP 서비스 실습'**으로 표기하고 `ara::com`이나 플랫폼 전체 구현 경험을 주장하지 않는다.
4. Manifest/설정/서비스 동작을 Git에 버전 관리한다.
5. Systemd 단순 프로세스 시작과 정식 `ara::exec` Execution Management 구현을 구분한다.

### 11.4 검증 항목

- Service start/stop, discovery, reconnect, timeout.
- Request/Response 기본 정합성 및 타입/버전 불일치.
- Request deadline 전달 및 경과 시간 정확성.
- IPC/Serialization Overhead가 Deadline에 미치는 영향.
- 실패 시 Runtime 상태가 Application에 전달되는지 확인.
- 통합 전후 High-Priority Response Time 비교.

---

### 11.5 AUTOSAR Adaptive의 실제 서비스/수명주기/PHM 심화 개발

#### 11.5.1 범위/버전

현재 공식 AUTOSAR 사이트에 R26-11 문서가 공개되었으나, **CAPI 코드가 R26-11 전체에 대응한다는 뜻은 아니다.** CAPI README는 R20-11 기반이며 일부 R23-11 API와의 향후 호환성을 설명한다(2026-12-03 확인). 실제 채택한 CAPI Tag/Commit, API, 실행 플랫폼을 `DEPENDENCIES.md`에 고정한다.

#### 11.5.2 서비스 구성을 최소 세 프로세스로 분리

1. `PerceptionClient`: 입력 생성/요청/Timeout 및 서비스 탐색
2. `InferenceService`: Compiler-generated 실행 계획 + GPU Scheduler 호출, 결과 게시
3. `HealthSupervisor` 또는 플랫폼 PHM 연계: 서비스 Alive/Deadline/Logical supervision, 장애 통지

**서비스는 최소한 다음 인터페이스를 제공:**

```text
Service: RTMLIR_InferenceService (conceptual IDL)
  Method SubmitInference(Request) -> Ack/RequestId
  Event InferenceCompleted(Result)
  Event RuntimeHealth(HealthSnapshot)
  Method QueryCapabilities() -> Variant/Deadline/Model metadata
  Method CancelRequest(RequestId) -> CancelStatus
```

AUTOSAR CAPI를 사용할 수 있으면 실제 표준 API로 맵핑하고 Manifest/ARXML을 생성·검증한다. CAPI가 작동하지 않는 경우 이 명세는 **SOME/IP 서비스 프로토타입**으로 구현하며 표준 `ara::com` 구현이라고 쓰지 않는다.

#### 11.5.3 Communication Management (`ara::com` 또는 명시된 대체 구현)

- Service Discovery: 서비스 등장/중단/재등장 및 Client 재연결
- Method vs Event semantics: ACK, 완료 이벤트, Health Event 분리
- Request ID, Session ID, Version, Payload Schema를 명시
- Serialization/Deserialization/Error Detection, 잘못된 Frame 거절
- Deadline Propagation: 요청 릴리스 기준 + 상대 Deadline; 동일 CPU Clock Domain에서 절대시각 계산
- 긴 이미지 Tensor 전체를 SOME/IP로 복사하지 않고 Metadata와 Payload Reference를 분리; GPU Buffer 직접 공유는 별도 권한/소유권/동기화 설계가 있는 경우만
- Request 취소/만료 시 GPU 작업을 이미 실행 중이었다면 '즉시 취소 불가능'을 보고하고 Slice 경계 취소를 시도

#### 11.5.4 Execution Management (`ara::exec`) 및 State Management

- 서비스 프로세스의 STARTING → RUNNING → STOPPING → TERMINATED 상태 추적
- 초기화가 완료되기 전에는 추론 요청 수락 금지
- Execution Manifest / Machine Manifest / 서비스 구성 파일의 역할을 확인하고 가능한 범위에서 실제 작성
- 주요 Function Group 상태를 `NORMAL`, `DEGRADED`, `MAINTENANCE` 등으로 **프로젝트 내부 가정**으로 정의하고 플랫폼 State Management와의 매핑을 기록
- `InferenceService` crash → 오류 관측 → Authorized Restart → Client Reconnect → 재수락 테스트
- 실제 `ara::exec`를 사용하지 못했다면 systemd를 이용한 단순 프로세스 감시와 명확히 구분
- Restart 반복 폭주 방지(Rate limit/Backoff), 버전/Session이 다른 Stale Result 무시

#### 11.5.5 Platform Health Management (PHM) 심화

AUTOSAR PHM의 세 주요 감독 개념을 실험 코드로 구분한다.

- **Alive Supervision:** 일정 시간 구간에서 예상 횟수의 Checkpoint 보고 여부
- **Deadline Supervision:** 시작/종료 Checkpoint 사이의 허용 시간 준수 여부
- **Logical Supervision:** 허용된 Checkpoint 순서로 실행되었는지 여부

```text
CP_BOOT
  -> CP_MODEL_LOADED
  -> CP_ACCEPT_REQUEST
  -> CP_DISPATCH_GPU
  -> CP_RESULT_READY
  -> CP_RESULT_PUBLISHED
```

오류 주입 테스트:

| Fault | 관측할 PHM 속성 | 회복 시나리오 |
|---|---|---|
| 추론 결과 미게시 | Deadline/Alive | Timeout → degraded result |
| GPU Dispatch 전후 순서 역전(합성) | Logical | 오류 상태 통지/거절 |
| 서비스 프로세스 종료 | Alive + EM/SM | Restart/재탐색 |
| 오래된 Model Manifest | 초기화 상태/구성 검증 | 서비스 비활성화 |
| 재시작 후 이전 Result 도착 | Session/Sequence 검사 | Stale 결과 폐기 |

`ara::phm` 실제 API는 사용한 CAPI 버전에서 제공되는지 확인하고, 미제공 시 **PHM-inspired supervisor prototype**이라고 기재한다. R5 Heartbeat는 동일 사건에 대한 별도 관측 경로일 뿐 PHM 표준의 대체물이 아니다.

#### 11.5.6 Diagnostics 및 Persistency (선택적인 고급 확장)

- Diagnostic Event: Deadline Miss 누적, GPU API 오류, 반복 Restart 기록
- Persistency: 최근 모델/Compiler Artifact Version과 Last Known Good Config 저장
- 형상/ABI 불일치, 손상된 Manifest, 오래된 설정 시 안전하게 기동 실패
- 안전한 설정 변경/롤백 실습; UCM/OTA/UDS/SOVD/ASIL 등 실제로 구현하지 않은 기능은 프로젝트 완료 내용으로 주장 금지

#### 11.5.7 AUTOSAR 실제 구현 경로와 실패 대안

**우선 경로 A:** AUTOSAR CAPI 1.0의 예제 빌드 → `com`, `exec`, `phm`, `sm`의 실제 빌드/실행 가능성과 라이선스 검토 → 서비스 통합. CAPI의 공개 버전은 실제 적용 최신 AUTOSAR 표준과 버전 차이가 있을 수 있다. 소스의 이용/상업적 사용 조건을 별도로 준수한다.

**대안 경로 B:** COVESA `vsomeip`로 SOME/IP service discovery 및 request/event 구현 → 별도의 C++ lifecycle/health manager 자체 구현. 결과 표현은 ‘Adaptive architecture-inspired / SOME-IP-based service prototype’으로 제한.

#### 11.5.8 완료 게이트

- 최소 3개 서비스 구성요소와 Service Discovery/재연결 기능
- Metadata Schema/ARXML 또는 구현체별 설정과 실제 Runtime 연결
- 시작·정지·비정상 종료·재시작 상태 추적 및 로그
- Alive/Deadline/Logical supervision 각각 독립 Fault Injection 결과
- Compiler Kernel의 Deadline Miss가 PHM/서비스 응답까지 일관되게 반영
- CAPI 표준 API를 사용한 범위 vs 직접 구현한 범위를 증거로 구분

---

## 12. Benchmark Workloads 및 데이터셋

### 12.1 정확성용 초기 모델

| Stage | Workload | 목표 |
|---|---|---|
| W0 | Vector Add | CUDA/MLIR Binary smoke test |
| W1 | FP32 GEMM (256/512/1024 등) | Kernel Slicing, Scheduling 비교 |
| W2 | GEMM + Bias + ReLU | Multi-Operator / Fusion |
| W3 | 간단한 MLP(Linear-ReLU-Linear) | Tensor Lifetime/실제 inference graph |
| W4 | Conv2D/Residual Block | Kernel Legality/Feature 확장 |
| W5 | Small public CNN | 실제 모델의 End-to-End 효과 |

**처음부터 VLA, 대형 Transformer, 유료/비공개 모델을 사용하지 않는다.** 목적은 일반화 가능한 Compiler/Runtime 기능이다.

### 12.2 실행 시나리오

- **S0 Isolated:** Low/High 각각 단독 실행. 기저 Kernel 시간 측정.
- **S1 Priority Inversion:** Low 긴 GEMM 시작 직후 High 작은 GEMM 도착. 간섭 및 대기 측정.
- **S2 Periodic HP:** 중요 Task 주기적 Release, LP 백그라운드 부하.
- **S3 Sporadic HP:** 고우선순위 도착 간격/지터 분포 변경.
- **S4 Burst:** 다수 High Request 동시 도착; Scheduler 안정성.
- **S5 Memory Pressure:** 메모리 사용률 상승, OOM 여부, Arena 복구.
- **S6 CPU Stress:** GPU Dispatcher에 CPU 부하, RT Linux 효과.
- **S7 Multi-Stream:** M0~M4 안정 후 별도 검증; GPU 동시 실행 간섭.

### 12.3 Load Generator

- 고정 Seed 및 사전 생성된 Arrival Schedule을 저장하여 모든 Baseline에 재사용.
- Shape, dtype, release time, relative deadline, priority, GPU load level을 CSV/JSON으로 고정.
- Deadline은 특정 방법에서만 편하게 충족하도록 사후 수정하지 않는다.
- Warm-up과 측정 구간 분리. 실험마다 자동으로 Queue를 Drain하고 GPU Synchronize.
- 모든 Job의 출력 Correctness와 요청/완료 ID를 검증.

---

### 12.4 단일 GEMM을 넘어선 실제 신경망 실험의 최소 기준

신입 지원자의 간단한 CUDA 데모와 구별하려면 End-to-End 유효성을 증명해야 한다.

**최소 Workload 세트:**
- W1: 1개의 GEMM (IR 변환 Correctness/기초 스케줄링)
- W2: GEMM+Bias+ReLU (Fusion vs Scheduling boundary의 trade-off)
- W3: 2~4 계층 MLP 또는 작은 공개 CNN의 일부 (실제 graph/activation lifetime)
- W4: 크기/도착 빈도 다른 최소 2개의 모델이 동시에 도착하는 부하

**가능하면:** Conv2D/Residual Block을 추가하고 중요도별 workload를 교차. 큐 정책이 결과를 쉽게 만들지 않도록 동일 arrival trace를 고정.

---

## 13. Baseline / Ablation Study (핵심)

| ID | Compiler/Slicing | Runtime Policy | Kernel/OS | 목적 |
|---|---|---|---|---|
| B0 | Unsliced handwritten CUDA | FIFO | 일반 Linux | 기초 기준 |
| B1 | Unsliced | CUDA stream priority | 일반 Linux | Priority 힌트 효과 |
| B2 | Unsliced | Fixed Priority host dispatch | 일반 Linux | Host Scheduling 효과 |
| B3 | Fixed Slice(2/4/8/16) | Fixed Priority | 일반 Linux | Slicing 자체 효과 |
| B4 | Fixed Slice(선택된 크기) | EDF | 일반 Linux | Scheduler 정책 효과 |
| P1 | Multi-Version + Cost Model | Adaptive Slice Selection | 일반 Linux | 핵심 제안 효과 |
| P2 | P1과 동일 Binary/Policy | 동일 | PREEMPT_RT | CPU RT OS 효과 |
| P3 | P2 + middleware | 동일 | PREEMPT_RT + AUTOSAR | 서비스 오버헤드 |
| P4 | P3 + SPE monitor | 동일 | R5 FreeRTOS 추가 | Heartbeat 관측 및 IPC 비용 |

**필수 공정성 원칙:** 같은 입력/Shape/Precision/수치 정확성 조건, 같은 Arrival Schedule, 같은 Power Mode, 같은 배경 부하, 같은 기록 도구. Kernel 자체가 손으로 작성된 baseline과 MLIR 생성 Kernel 사이에서 달라지면 성능 차이가 Compiler Pass 때문인지 Kernel 품질 때문인지 분리할 추가 Baseline을 둔다.

### 13.1 Ablation

- `no cost model` vs `cost model`
- `fixed slices` vs `adaptive slices`
- `FIFO` vs `Fixed Priority` vs `EDF`
- `no memory pool` vs `memory pool`
- `general Linux` vs `PREEMPT_RT`
- `No IPC` vs `IPC/SOME-IP` vs `AUTOSAR implementation`
- `No SPE` vs `SPE watchdog`
- `short kernel` vs `long kernel` (어떤 Workload에서 Slicing이 불리한지)
- GPU idle/loaded, CPU idle/loaded.

---

### 13.2 성능이 강한 외부 Kernel/모델 Baseline

손수 만든 느린 Naive FP32 GEMM만 상대한다면 무의미한 이점이 만들어질 수 있다.

- Naive CUDA: correctness/reference.
- Optimized CUDA tiled GEMM: 직접 만든 실험 베이스.
- cuBLAS/cuBLASLt: Kernel 성능의 업계 수준 기준(동일 shape/dtype 정확도).
- TensorRT 또는 ONNX Runtime: **동일한 전체 모델과 동일 입력 조건**에서 가능한 범위의 End-to-End 외부 기준. 실행 경계/큐 제어가 같지 않으면 비교 가능성과 한계 표시.

**핵심 주장:** 본 프로젝트의 목표는 반드시 cuBLAS/TensorRT보다 빠르다는 것이 아니라, **실시간 HP response와 LP throughput 손실 사이의 Pareto 개선 가능성을 검증하는 것**이다.

### 13.3 GPU Compiler/RTOS/AUTOSAR/R5 통합 비교 실험

#### 13.3.1 Workload

- `HP`: 예측 가능한 주기적 AI 요청, 작은 Slack 및 엄격한 상대 Deadline (프로젝트 실험값)
- `LP`: 긴 MatMul/Conv2D 연산, GPU를 일정 기간 점유
- `CPU`: 주기적 센서 시뮬레이터, CPU-Intensive 부하, Middleware 부하
- `FAULT`: 제한된 범위의 Worker Crash, 일부 Packet Drop, Event Delay, Heartbeat Missing

#### 13.3.2 실험군

| ID | GPU Compiler & Scheduler | CPU Scheduling | Middleware | R5 |
|---|---|---|---|---|
| B0 | Naive non-sliced | SCHED_OTHER | in-process | X |
| B1 | CUDA Priority Stream | SCHED_OTHER | in-process | X |
| B2 | Fixed Slice + FIFO | SCHED_OTHER | in-process | X |
| P1 | Adaptive Slice + Deadline Scheduler | SCHED_OTHER | in-process | X |
| P2 | P1 동일 | PREEMPT_RT / RT policies | in-process | X |
| P3 | P2 동일 | PREEMPT_RT | SOME/IP or actual CAPI | X |
| P4 | P3 동일 | PREEMPT_RT | PHM/Lifecycle | FreeRTOS IVC monitor |

상세한 GPU Baseline은 §13.2의 cuBLAS/기존 MLIR 비교를 **그대로 유지**한다. RTOS/AUTOSAR 실험에서 GPU 최적화 효과와 Middleware 추가 오버헤드를 혼동하지 않도록 한 변수씩 바꾼다.

#### 13.3.3 측정 지표

- GPU: HP p50/p95/p99, LP Throughput, GPU Blocking, GPU busy %, Slice Overhead
- RTOS CPU: Wake-up jitter, scheduling latency, priority inversion blocking, CPU utilization, task overrun, RTA vs empirical outcome
- AUTOSAR: Service Discovery/connection latency, roundtrip RPC latency, Method/Event integrity, start/restart time, PHM detection/recovery notification latency
- R5: IVC RTT, missed heartbeat detection latency, Task jitter, heap/static memory, stack watermark
- 통합: release-to-client-result response, Deadline Miss Ratio, overload/drop/reject, stale/misordered responses, fallback latency

#### 13.3.4 Fault Injection Matrix

| Injection | 예상 정상 동작 | 금지된 과장 |
|---|---|---|
| 서비스 미시작/지연 | Client timeout/Service unavailable | AUTOSAR 인증 주장 |
| 중복 Request ID | Idempotency/Duplicate detection | 네트워크 유실 완전 해결 주장 |
| Worker Crash | 감지 → 승인된 재시작 → Re-discovery | 기능안전 인증 주장 |
| 고부하 GPU | LP 희생을 측정하며 HP 보호 시도 | Hard real-time guarantees 주장 |
| IVC Message Drop | R5 SUSPECT/FAILED 전이 | R5가 GPU를 강제 선점한다는 주장 |
| 잘못된 Compiler Manifest | Artifact Reject + 오류 전파 | 악성 코드를 막는 완전 보안 주장 |

---

## 14. 정확한 성능 측정 프로토콜

### 14.1 타임스탬프 정의

**CPU clock**: `clock_gettime(CLOCK_MONOTONIC_RAW, ...)` 또는 동일한 monotonic clock으로 일관되게.  
**GPU kernel time**: CUDA Events 또는 Nsight GPU Kernel timeline.  
**중요:** 서로 다른 Clock Domain의 Timestamp를 직접 빼지 않는다. CUDA Event 시간과 CPU Clock은 같은 Epoch를 공유하지 않으므로 CPU 구간에 직접 합산하지 말 것.

```text
t_release             Request 생성/도착
t_admitted            Scheduler 큐 수락
t_submit              GPU Kernel 제출 API 호출
t_submit_return       API 호출 반환
t_gpu_start           가능한 Nsight 기반 GPU 시작 시각
t_gpu_end             Nsight/CUDA Event 기반 완료
t_result_ready        결과 읽기/의존 작업에 사용할 수 있는 시점
t_response_complete   서비스 응답 전송/완료 정의 시점
```

유도 지표:

- Queue Wait = `t_submit - t_release` (정확한 제출/수락 의미 명시).
- CPU Submission Overhead = `t_submit_return - t_submit`.
- End-to-End Job Response = `t_result_ready - t_release`.
- Middleware E2E Response = `t_response_complete - t_release`.
- Deadline Miss = `t_result_ready > absolute_deadline` 또는 앱 단위 마감 정의에 따른 비교.

### 14.2 필수 지표

| 범주 | 지표 |
|---|---|
| 실시간성 | Deadline Miss Count/Ratio, p50/p95/p99 Response, Max Observed Response |
| GPU | Slice GPU Time, GPU Queue Delay(가능한 범위), Blocking Proxy, Kernel Launch Count |
| 처리량 | HP/LP Requests per second, HP/LP Throughput Trade-off |
| 시스템 | CPU Load, Scheduling Delay, Context Switch, GPU Utilization, Temperature, Power Mode |
| 메모리 | Peak Allocated Bytes, Activation/Workspace/Arena, Allocator Calls |
| 컴파일러 | Compile Time, Generated Binary Size, Variant Count, Pass Time |
| 정확성 | Max Abs/Rel Error, Mismatch Count, Invalid/Timed Out Jobs |
| 통합 | SOME/IP Latency, SPE IVC Round Trip, Heartbeat Miss |

### 14.3 측정 방법

1. NVPMODE와 CPU/GPU/EMC 클록/온도 조건 기록. **사용자가 승인할 때만** Power Mode/Clock 변경.
2. 시스템 Idle 및 Background Load를 기록하고 동일 조건 반복.
3. Warm-up을 고정하고 실측 구간을 고정한다.
4. 각 Scenario에 대해 충분한 Request 수 및 독립 반복 측정. p99를 주장하려면 샘플 수와 신뢰구간을 적절히 확보.
5. 각 정책별 실행 순서는 교차/랜덤화하여 온도/시간 흐름 편향 축소.
6. `Nsight Systems`는 CPU/GPU Scheduling Trace 분석용, `Nsight Compute`는 Kernel-level 병목 분석용. 프로파일링 오버헤드가 있으므로 **메인 성능 측정과 상세 Profiling 세션을 분리**.
7. Raw CSV/JSON/NSYS/NCU 로그, 환경 스냅샷, Git SHA, Binary SHA, Seed, 날짜를 함께 저장.
8. 평균뿐 아니라 Tail/Deadline과 LP Throughput 악화도 보고.
9. 시간 단위(µs/ms/ns)와 Time Origin을 Metadata에 명확히 표시.
10. 측정 오류/Outlier 제거 기준을 사전에 정하고 제거 전 Raw Data를 보존.

### 14.4 주의할 비교 실수

- 단순 GPU 실행시간만 가지고 Real-time Response Time이라고 주장하지 않는다.
- CUDA Event로 측정한 `Kernel GPU Time`을 CPU Submission+Queue Wait까지 포함한 것처럼 해석하지 않는다.
- Nsight 자체 오버헤드와 CUDA Graph Warm-up 차이를 무시하지 않는다.
- GPU Busy/Overlap이 가능하면 각 Kernel의 GPU Runtime 합계가 전체 Elapsed Time과 일치하지 않을 수 있다.
- Kernel Slicing 후 각 Slice가 동일한 Memory/Compute 패턴을 갖는다고 가정하지 않는다.
- 비동기 실행의 결과를 `cudaDeviceSynchronize` 이전에 유효하다고 판단하지 않는다.
- PREEMPT_RT 사용 중 DMR=0이 관측돼도 Hard RT 보장이라고 주장하지 않는다.

---

## 15. 수학적 Cost Model 및 선택 알고리즘 상세

### 15.1 기본 추정 모델

실측 기반 단일 Slice 실행시간:

\[
\widehat T_{slice} = f(M,N,K,\text{tile},\text{slice rows},\text{dtype},\text{GPU clock})
\]

컴파일러/Runtime이 사용할 변형별 모델:

\[
\widehat T_{total}(v) =\sum_{i=1}^{N_v}\widehat T_{slice,i}
+\widehat T_{host\_submit,total}+\widehat T_{other\_overheads}
\]

단일-Slice Dispatcher의 근사적 Blocking Proxy:

\[
\widehat B_{HP}(v) \approx \max_{i\in v}\widehat T_{slice,i}
+\widehat T_{completion/dispatch\_gap}
\]

이는 **측정 기반 추정치**이고 Concurrent Streams/Driver queueing/간섭을 포함한 정식 Worst-case Bound는 아니다.

### 15.2 Kernel Choice 전략

- 후보군: `{unsliced, rows_2, rows_4, rows_8, rows_16}`. Shape 작은 경우 16 Slice가 오히려 비효율적인지 검증.
- Calibration: Independent Microbenchmark 데이터로 `runtime/params/cost_table.json` 생성.
- `blocking_budget` 조건을 만족하는 후보 중 예상 총 실행시간이 최소인 것을 선택.
- 프로파일링으로 한 모델이 반복적으로 실패하면 Runtime에서 해당 Candidate를 disable하는 정책은 **측정 재현성을 위해 버전 관리**.
- Online Learning 적용 전, 고정 Cost Table을 사용한 연구 결과를 먼저 확보.

### 15.3 추가 알고리즘(고급 확장)

- Slack-aware variant choice (deadline까지 남은 시간 vs 예상 작업/간섭 비용).
- Queue-aware admission (기한 내 완료 불가능할 것으로 추정되는 Job 처리 정책).
- Multi-objective scalarization / Pareto frontier.
- Profile-guided compiler optimization with hardware features.
- Scheduler stability under bursty arrivals.

### 15.4 신규성 검증

'Kernel Slicing + Runtime Scheduling' 자체는 기존 연구와 겹칠 수 있다. 정량적인 신규성은 정확히 다음에서 찾아야 한다.

- **MLIR IR 변환과 실시간 Runtime이 주고받는 실행 정보**의 설계.
- 런타임의 관측/기한 정보를 이용한 **최적 커널 분할 정책**.
- GPU Execution Latency와 Blocking/Deadline/Throughput 사이의 재현 가능한 모델.
- AGX Orin의 CPU RT Linux + GPU + Automotive Middleware 통합 실측.

상위 학회 논문으로 발전시키려면 같은 종류의 최신 연구(REEF/Orion 등)를 공식 논문 원문에서 재검토하고, 제안 기법과 다른 점 및 한계를 근거로 정리할 것. 포트폴리오 프로젝트 완료와 논문 신규성 확보는 다른 목표다.

---

### 15.5 예측 불확실성을 포함한 Robust Profile-Based Cost Model

메모리/연산량 기반 단일 Latency 예측뿐 아니라 `t_slice`의 상위 분위수와 예측 오차를 측정한다.

```text
features: shape, dtype, tile, slice_rows, GPU/EMC clock,
          competing_workload, outstanding_work_depth, temperature_band
outputs: predicted_median_gpu_time, predicted_p95_slice_time,
         predicted_total_job_time, prediction_error_stats
```

단, Profile 시간과 CUDA Event/CPU clock 간 시계 영역을 섞지 말 것. 실험에서 정량화한 `p95`/`p99`는 WCET나 Hard RT 보증이 아니다.

**비용 모델의 독립 검증**이 중요하다. 학습/튜닝에 사용하지 않은 입력 크기와 간섭 패턴에서 MAE/MAPE 및 constraint violation 빈도를 보고하라. Error bar 없는 임의의 Roofline 숫자를 비용 모델 완성이라 주장하지 말라.

### 15.6 측정 가능한 연구 목적함수와 Pareto Frontier

실현 가능한 실험적 최적화 형태:

\[
\min_{p,\pi} \; Q_{0.99}(R_{HP}(p,\pi))
\]
subject to
\[
\mathrm{DMR}_{HP}\le\epsilon,\quad
\mathrm{Throughput}_{LP}\ge(1-\delta)\,\mathrm{Throughput}_{LP,base},\quad
M_{peak}\le M_{budget}.
\]

- `p`: compiler-generated slice plan/variant
- `π`: scheduling/admission policy
- `Q0.99`: empirical response-time 99th percentile
- `ε, δ`: 실험 **전** 명시하는 요구값/허용 손실, 연구 시작 전에 타당성 검토

절대 성능보다 **high-priority tail vs low-priority throughput Pareto frontier**와 deadline misses를 명확하게 보여주라. 불가능한 Deadline을 유리하게 변경하거나 처음부터 Proposed만 좋아지는 workload를 만들지 마라.

### 15.7 선행연구 중복 위험 및 Related Work Matrix

본 문서 §24의 문헌 목록은 불충분하다. **REEF/Orion뿐 아니라 다음 논문을 조사하고 Related Work Matrix를 작성해야 한다.** 연도/접근법과 프로젝트 차이를 실제 원문에 근거해 기재하라.

| 논문 / 시스템 | 시점 / 장 | 현재 계획과 겹치는 부분 | 구별해야 할 지점 |
|---|---|---|---|
| REEF: Microsecond-scale Preemption for Concurrent GPU-accelerated DNN Inferences | OSDI 2022 | 다중 Kernel 구현, Compiler 연계, GPU 간섭/우선순위 | 리셋 기반 preemption, dynamic padding 등 메커니즘이 다르지만 compiler+runtime 결합이 이미 존재 |
| Orion: Interference-aware, Fine-grained GPU Sharing for ML Applications | EuroSys 2024 | GPU Kernel 단위 스케줄러, High priority 대비 Best-effort 간섭 | CUDA call interception/Kernel resource profiling, 단위별 제출 간섭을 이미 다룸 |
| Real-Time Multitasking of Deep Neural Networks With Nvidia TensorRT | RTSS 2025 | 신경망을 작은 Chunk로 분할하여 제한적 선점 및 실시간 스케줄링 | Model Chunk와 **단일 Operator 내부 Output-Slice**가 반드시 동일하진 않으므로 차이를 검증 |
| Quilt: Peak-memory-aware partitioning and scheduling for multi-tenant DNN model inference | Journal of Systems Architecture 2026 | **MLIR 기반** 컴파일러/Runtime, 모델 분할 및 Memory Pool, Edge GPU | 컴파일러-스케줄러-메모리 공동 설계 자체의 신규성은 부족 |
| RTInfer: Real-Time Inference of Multiple DNNs on Edge GPUs | ICML 2026 | 여러 DNN 실시간 스케줄링, 모델 변형, Memory Layout 관리 | 정확도/다중 동시 실행 등 다름. Edge GPU 실시간 inference의 연구 수준을 확인 |
| DySM: Dynamic Scaling of GPU Streaming Multiprocessor | ECRTS 2026 | GPU 자원 공유와 Deadline 대응, 동적 컨트롤 | SM 공간 분할/피드백 제어 위주; Slice 기반 공동 최적화와 대비 |

필독 공식/논문 URL:
- https://www.usenix.org/conference/osdi22/presentation/han
- https://anakli.inf.ethz.ch/papers/orion_eurosys24.pdf
- https://ieeexplore.ieee.org/abstract/document/11315110
- https://www.sciencedirect.com/science/article/abs/pii/S1383762126000147
- https://proceedings.mlr.press/v306/li26fq.html
- https://drops.dagstuhl.de/storage/00lipics/lipics-vol375-ecrts2026/html/LIPIcs.ECRTS.2026.16/LIPIcs.ECRTS.2026.16.html

**주의:** 문헌에서 서로 다른 분할 층위(model/layer/operator/kernal block)를 혼동하지 말 것. 프로젝트의 학술적 신규성은 문헌 조사와 실험 없이는 주장하지 못한다.

---

## 16. 권장 저장소 구조

```text
rt-mlir-agx-orin/
├── README.md
├── PROJECT_SPEC.md                    # 이 문서의 버전 관리 복사본
├── LICENSE                            # 직접 개발 코드만의 라이선스, 외부 라이선스 별도
├── DEPENDENCIES.md                    # Versions / licenses / compatibility / hashes
├── .gitignore
├── CMakeLists.txt
├── cmake/
│   └── FindOrinDependencies.cmake
├── toolchains/
│   └── versions.lock                  # LLVM SHA/CUDA/L4T 검증된 조합
├── compiler/
│   ├── include/RTMLIR/
│   │   ├── Analysis.h
│   │   ├── SlicingPass.h
│   │   ├── CostModel.h
│   │   └── ExecutionPlan.h
│   ├── lib/Analysis/
│   ├── lib/Transforms/
│   ├── lib/Codegen/
│   ├── tools/rt-mlir-opt/
│   └── test/                           # lit / FileCheck
├── kernels/
│   ├── reference/
│   │   ├── vector_add.cu
│   │   ├── gemm_naive.cu
│   │   ├── gemm_tiled.cu
│   │   └── gemm_rows_sliced.cu
│   ├── generated/                       # Build artifact; commit policy 명시
│   └── tests/
├── runtime/
│   ├── include/RTMLIR/
│   │   ├── Request.h
│   │   ├── Scheduler.h
│   │   ├── VariantSelector.h
│   │   ├── GpuDispatcher.h
│   │   ├── CompletionTracker.h
│   │   ├── MemoryArena.h
│   │   └── TraceRecorder.h
│   ├── src/
│   └── tests/
├── workloads/
│   ├── synthetic_gemm/
│   ├── mlp/
│   ├── conv2d/
│   ├── traces/
│   │   └── sample_arrivals.json
│   └── reference/
├── experiments/
│   ├── config/
│   ├── rt_kernel_ab/
│   ├── cpu_sched_analysis/
│   ├── middleware_overhead/
│   ├── fault_injection/
│   ├── end_to_end/
│   ├── scripts/
│   │   ├── inspect_env.sh
│   │   ├── build.sh
│   │   ├── test.sh
│   │   ├── run_baselines.sh
│   │   ├── run_ablation.sh
│   │   └── collect_metrics.py
│   └── notebooks/
├── realtime/
│   ├── linux/
│   │   ├── rt_thread/                 # policy / priority / affinity / permissions
│   │   ├── periodic_tasks/           # timers / overrun / release generator
│   │   ├── synchronization/          # PI inversion / mutex / eventfd
│   │   ├── analysis/                 # CPU-only RTA + schedulability experiments
│   │   └── tests/
│   └── spe_r5/
│       ├── firmware/                 # Static FreeRTOS tasks / FSM / IVC
│       ├── protocol/                 # Session / Seq / checksum contracts
│       ├── host_bridge/              # Linux IVC bridge
│       ├── emulator/                 # Mandatory pre-flashing protocol tests
│       └── tests/
├── automotive/
│   ├── service_interfaces/            # conceptual IDL / ABI / schema
│   ├── capi_integration/              # only if actual platform verified
│   ├── vsomeip_fallback/              # explicitly a SOME/IP prototype
│   ├── exec_management/               # lifecycle and state
│   ├── health_management/             # PHM / PHM-inspired supervisor
│   ├── manifests/                     # ARXML/config, pinned versions
│   └── tests/
├── docs/
│   ├── architecture.md
│   ├── implementation_decisions.md
│   ├── gpu_slicing_invariants.md
│   ├── metrics_definition.md
│   ├── security_and_changes.md
│   ├── results_and_claims.md
│   ├── agent_handoff_log.md
│   ├── related_work_matrix.md
│   ├── novelty_risk.md
│   ├── PLATFORM_COMPAT.md
│   ├── AUTOSAR_IMPLEMENTATION_CLAIMS.md
│   ├── TIMING_CLOCK_CONTRACT.md
│   ├── RESULTS_REPRO.md
│   └── ADR/
├── reports/
│   ├── environment_report.md
│   ├── feasibility.md
│   ├── milestone_checkpoints.md
│   └── final_report.md
└── results/                            # raw / processed / traces / artifacts
    ├── raw/
    ├── processed/
    └── profiling/
```

**저장소 정책:** `results/raw/`를 무조건 `.gitignore`하지 말고 데이터 용량과 프라이버시/공개 범위에 따라 DVC, Git LFS, 압축 Archive 또는 외부 스토리지 링크 정책을 정한다. `.plan`/GPU Binary/Container 이미지는 OS/Driver/Arch 호환성이 있으므로 Version/Hash를 저장한다.

---

## 17. 코드 및 데이터 인터페이스 초안

### 17.1 Request API

```cpp
struct Request {
    uint64_t request_id;
    uint32_t model_id;
    int64_t  release_time_ns;
    int64_t  absolute_deadline_ns;
    uint32_t priority_class;
    TensorView input;
    TensorView output;
};

enum class RequestStatus {
    Queued,
    Running,
    Completed,
    DeadlineMissed,
    Dropped,
    Failed
};
```

`TensorView`는 pointer, device/host memory type, dimensions, strides, dtype 및 ownership 정보를 포함해야 한다. Drop 정책과 Deadline Missed/Completed의 중복 관계는 구현 초기에 명시한다.

### 17.2 Execution Plan API

```cpp
struct KernelSlice {
    int row_begin;
    int row_end;
    int launch_index;
    // kernel_id, deps, buffers, launch config...
};

struct KernelVariant {
    std::string id;
    std::vector<KernelSlice> slices;
    int64_t predicted_total_ns;
    int64_t predicted_max_slice_ns;
    size_t temporary_bytes;
};
```

### 17.3 Trace Row (CSV/JSON Schema)

```text
run_id,git_sha,board_id,jetpack,l4t,kernel,cuda_version,
model_id,shape,variant,scheduler,priority,request_id,
release_ns,enqueue_ns,submit_ns,ready_ns,complete_ns,
relative_deadline_ns,deadline_miss,success,error_code,
workload_seed,power_mode,thermal_state
```

원본 JSON에서는 GPU Event 값/다른 Clock Domain을 별도 필드로 보관하고 CPU Timestamp와 잘못 섞지 않는다. `ready_ns`는 무엇에 대한 ready인지 정의를 고정한다. 모델/입력에 개인 또는 기밀 데이터를 사용하지 않는다.

### 17.4 Benchmark CLI (구현해야 할 사용성 요구사항)

```bash
# 아래 CLI는 구현 후 제공할 목표 인터페이스이며 지금 존재하는 명령은 아님.
./build/bin/rtbench \
  --workload workloads/traces/sample_arrivals.json \
  --scheduler fixed-priority \
  --variant rows_4 \
  --repetitions 10 \
  --out results/raw/baseline_fixed4.json

./build/bin/rtbench \
  --workload workloads/traces/sample_arrivals.json \
  --scheduler adaptive \
  --cost-table results/processed/cost_table.json \
  --out results/raw/proposed_adaptive.json
```

---

### 17.5 Compiler Execution Contract / 실시간 타임라인 / Health Contract

기술을 나열하는 것에서 끝나지 않으려면 **컴파일러가 제공하는 Timing Contract**와 **플랫폼의 Health Contract**를 연결해야 한다.

#### 17.5.1 Compiler Execution Contract 예시

```json
{
  "schema_version": 2,
  "model_id": "matmul_demo",
  "artifact_hash": "TO_BE_GENERATED",
  "variant_id": "slice_4",
  "target": "jetson_agx_orin",
  "input_shapes": [[1024, 1024], [1024, 1024]],
  "slice_count": 4,
  "scratch_bytes": 0,
  "measured_p99_gpu_us": null,
  "upper_bound_guaranteed": false,
  "profile_id": "TO_BE_PRODUCED",
  "compilation_version": "TO_BE_PINNED"
}
```

- `measured_p99_gpu_us`: 반복 프로파일링으로 생성하고 원시 데이터에 연결한다. 예측 수치는 `predicted_*`으로 분리한다.
- `upper_bound_guaranteed`은 formal WCET가 아니므로 기본 `false`.
- Slice 재선택은 **실행 경계에서만** 허용하고 이미 완료한 출력 영역을 중복 계산하거나 누락하지 않아야 한다.
- Runtime은 Manifest Hash, Binary Hash, ABI, Shape/Dtype/Stride 및 장비 아키텍처가 맞지 않으면 실행을 거절한다.

#### 17.5.2 End-to-end Timing Chain

```text
Client release
  ├─ Client serialization / transport
  ├─ Middleware dispatch / service queue
  ├─ Runtime admission / CPU dispatch
  ├─ GPU slice wait and execution
  ├─ Result collection / validation
  ├─ Middleware publication / client receive
  └─ PHM checkpoint / R5 status event
```

**일관된 Request ID / Session ID / Trace ID**로 모든 로그를 결합한다. CPU의 원격 프로세스들은 동일 커널 monotonic clock 기준으로 기록할 수 있지만 R5 별도 Clock은 동기화 또는 왕복시간 기반 보정이 필요하다.

#### 17.5.3 Admission 및 Degraded Mode

- 사전에 정한 Deadline이 비용 모델의 보수적 예측상 불가능하면 Admission Reject/Degraded Policy를 명시한다.
- Slack 부족 시 낮은 중요도 요청의 실행을 지연/폐기할 수 있으나, 정책과 공정성 비용을 모두 보고한다.
- 모델 결과가 늦었을 때는 Stale 결과를 조용히 정상 응답으로 사용하지 않고 `DEADLINE_MISSED`, `STALE`, `ERROR` 등으로 보고한다.
- AUTOSAR/FreeRTOS 연계는 GPU 스케줄러를 덮어쓰지 않고 **상태 감시 및 서비스 수준 대응** 역할을 가진다.

---

## 18. 사용자 장비 보호 및 안전한 작업 절차

### 18.1 승인 없이 할 수 있는 작업

- 시스템/패키지/디스크/메모리/프로세스/GPU 설정 정보 **조회**.
- 사용자 소유의 별도 작업 디렉터리에 Git Repository 생성.
- user-space 코드 작성/빌드/정상 수준의 실험 실행.
- 기존 시스템 라이브러리를 변경하지 않는 버전 고정 Local/Container 환경 설계.
- CPU/GPU 온도 모니터링, 로그 수집.

### 18.2 승인 필요한 작업

- OS/JetPack/CUDA/드라이버/컴파일러 시스템 설치/업그레이드.
- `sudo` 패키지 설치 및 서비스 변경.
- `nvpmodel`, `jetson_clocks`, fan mode, CPU governor, CPU core online/offline.
- RT Kernel 설치 및 GRUB/extlinux boot 변경, 재부팅.
- Device Tree, 펌웨어, SPE Boot Binary, IVC 관련 설정 변경/플래시.
- 기존 Docker 이미지/Volume 삭제, 디스크 파티션, SSH/네트워크 변경.
- GPU를 장시간 독점하는 고부하 측정 및 과열 가능 테스트는 사용 목적과 일정 확인.

### 18.3 기본 리스크 대응

- 현재 디스크 사용량/파티션 및 남은 공간 확인.
- 기존 사용자 연구 프로세스를 임의 종료하지 않음.
- 세션 끊김 시 자동 재시작 가능한 실험 스크립트와 로그 확보.
- Power/Thermal 보호를 우회하지 않음.
- 서비스 충돌/환경 오염은 별도 Container와 repo-local dependency로 분리.
- 개발용 정적 코드가 실제 자동차 제어장치에 연결되어 작동하는 구조는 만들지 않음(시뮬레이션/연구실 테스트 전용).

---

## 19. 첫 실행: 읽기 전용 환경 진단

**AGX Orin에서 AI Agent가 우선 실행할 수 있는 명령.** `sudo`와 패키지 변경을 요구하지 않는다.

```bash
set +e
printf '\n[BOARD]\n'; cat /proc/device-tree/model 2>/dev/null; echo
printf '\n[L4T]\n'; cat /etc/nv_tegra_release 2>/dev/null || true
printf '\n[OS]\n'; cat /etc/os-release 2>/dev/null
printf '\n[KERNEL]\n'; uname -a
printf '\n[ARCH]\n'; uname -m; lscpu | head -n 30
printf '\n[MEMORY]\n'; free -h
printf '\n[DISK]\n'; df -h . / 2>/dev/null
printf '\n[JETPACK PACKAGES]\n'; dpkg-query -W 'nvidia-jetpack*' 'nvidia-l4t-*' 2>/dev/null | head -n 60
printf '\n[CUDA]\n'; command -v nvcc; nvcc --version 2>/dev/null || true
printf '\n[CUDA INSTALL PATHS]\n'; ls -ld /usr/local/cuda* 2>/dev/null || true
printf '\n[COMPILERS]\n'; clang --version 2>/dev/null | head -n 2
printf '\n[LLVM]\n'; llvm-config --version 2>/dev/null
printf '\n[MLIR]\n'; command -v mlir-opt; mlir-opt --version 2>/dev/null
printf '\n[CMAKE]\n'; cmake --version 2>/dev/null | head -n 2
printf '\n[NINJA]\n'; ninja --version 2>/dev/null
printf '\n[PYTHON]\n'; python3 --version 2>/dev/null
printf '\n[DOCKER]\n'; docker --version 2>/dev/null
printf '\n[RT FLAG]\n'; cat /sys/kernel/realtime 2>/dev/null || echo 'RT flag not exposed'
printf '\n[POWER MODE - QUERY ONLY]\n'; command -v nvpmodel && nvpmodel -q 2>/dev/null
printf '\n[TEGRASTATS AVAILABLE]\n'; command -v tegrastats || true
printf '\n[NSYS/NCU]\n'; command -v nsys; command -v ncu
printf '\n[REPO/GIT]\n'; git --version 2>/dev/null
```

**추가 환경 진단:**

- CUDA Runtime API/`deviceQuery`로 GPU Compute Capability, SM 수, Stream Priority Range 확인. CUDA Samples 없는 경우 **새 user-space 테스트 바이너리**로 작성.
- CPU와 GPU GPU Load가 현재 연구 작업에서 사용 중인지 비간섭 방식으로 확인.
- 안전한 작업 디렉터리(예: `~/work/rt-mlir-agx-orin/`) 선택 및 기존 디렉터리 중복 여부 확인.
- 해당 L4T Release의 공식 PREEMPT_RT/SPE 문서 URL 확정.
- NVIDIA Nsight 설치/원격 Profiler 가능성 조사.
- MLIR 버전 및 CUDA/NVPTX compatibility matrix 작성.

**M0 산출물**: `reports/environment_report.md`, `reports/feasibility.md`, `docs/implementation_decisions.md`, `docs/related_work_matrix.md`, `docs/novelty_risk.md`, `docs/PLATFORM_COMPAT.md`.

---

## 20. 개발 및 마일스톤 계획

**프로젝트 기간:** 명목상 20~24주 이상의 연구용 계획. RTOS/AUTOSAR 심화 기능은 이 기간에 다 완료된다고 보장하지 않으며, Core 완료 후 독립 후속 스프린트로 나눌 수 있다. 작업 시간/환경에 따라 크게 변동 가능. 시간 약속보다 완료 기준을 우선.

### M0. Hardware & Software Feasibility — 착수 단계

**할 일**

1. 읽기 전용 환경 점검과 `sm_87` 검증.
2. 현재 JetPack/L4T 버전의 LLVM/MLIR/CUDA 사용 가능 조합 조사.
3. Docker 또는 repo-local CMake Toolchain 결정.
4. 프로젝트 구조와 Git 저장소 생성.
5. 위협/리스크/백업/복구 경로 작성.
6. 사용자 허가가 필요한 변경 리스트 제출.

**완료 기준**: 환경 보고서, Toolkit 의존성/버전표, 수정 없는 독립 Build 계획. **이 단계에서 재플래싱/RT Kernel 설치 금지.**

### M1. CUDA Kernel & Scheduling Problem Reproduction

**할 일**

1. K0 Vector Add, K1 Naive GEMM, K2 Tiled GEMM, K3 Row Slice GEMM 구현.
2. `CUDA Event` 및 CPU Stopwatch로 측정 루틴 완성.
3. 1/2/4/8/16 Slice Correctness.
4. High/Low 동시 Workload 재현, B0/B1/B2/B3 일부.
5. Nsight에서 실제 GPU Timeline 확인: High priority가 얼마나 기다리는지 **사실에 기반해** 기록.

**완료 기준**: 모든 수치 테스트 통과, Slice 경계에서 실행 선택권 증명, Raw Timeline, Baseline Chart/Report.

### M2. 실제 MLIR Compiler Pass / GPU Codegen

**할 일**

1. 특정 LLVM commit을 고정하고 out-of-tree Pass 프로젝트 실행.
2. GEMM 또는 GPU Dialect Input IR 준비.
3. `Analyze`, `Legality`, `GenerateVariants`, `EmitPlan` 구현.
4. IR Transform 테스트(`FileCheck`) 구축.
5. NVVM/LLVM GPU Code Generation 연결 및 GPU 실행.
6. K3 handwritten와 MLIR generated Kernel의 결과 비교.

**완료 기준**: `rt-mlir-opt` 실행, Before/After IR, 변환 과정 테스트, GPU Binary 실행, 수치 동등성. 실패 시 중간 단계가 무엇인지 정확하게 보고.

### M3. Cost-Aware C++ Scheduler & Runtime

**할 일**

1. Request Queue, Priority/Deadline, CompletionTracker 구현.
2. Cost Table 수집/고정, Variants 선택.
3. B0~B4/P1 비교.
4. Fixed vs Adaptive, FIFO vs EDF/Fixed Priority 실험.
5. Memory Arena, Error/Timeout/Recovery, Stress Test.

**완료 기준**: 하나의 `rtbench` CLI로 반복 실험 가능, Key Metrics 산출, Baseline/Ablation, Miss/Timeout 오류 처리, 최종 수치 동등성.

### M4. PREEMPT_RT Linux 통합 (환경 변경 승인 필요)

**할 일**

1. 기존 Kernel과 비교할 RT Kernel용 검증 계획/복구 방안 제출.
2. 사용자 승인 후 공식 릴리스 일치 절차로 설치/부트.
3. cyclictest, affinity, Scheduler Policy, CPU load 조건 측정.
4. B0~P2 동일 Workload 비교.

**완료 기준**: CPU Scheduling Latency와 GPU Response 측정 구분, RT Linux의 실측 영향/한계 분석, 복구 문서.

### M5. AUTOSAR Adaptive Integration (최종 주요 통합 목표; feasibility/license gate)

**할 일**

1. AUTOSAR Adaptive 공식 표준/버전/라이선스 재검토.
2. CAPI 개발 환경/라이선스/Jetson 빌드 feasibility 조사.
3. 가능 시 ara::com/ara::exec 기반 inference service.
4. 어렵다면 vsomeip/IPC 프로토타입을 별도 이름으로 수행.
5. IPC/Service overhead 및 실패 복구 실험.

**완료 기준**: 표준 구현 수준에 대한 정확한 명시, 서비스 테스트, Integration Overhead, 재현 명령.

### M6. SPE Cortex-R5 FreeRTOS (최종 주요 통합 목표; 펌웨어 변경 승인 필요)

**할 일**

1. 현재 L4T 문서에서 SPE/IVC 예제와 해당 보드 지원 확인.
2. Firmware/Device Tree 수정과 복구 경로 문서화.
3. 승인 후 FreeRTOS Periodic Task/Watchdog/IVC Echo 구축.
4. Linux Runtime↔R5 Heartbeat 및 Timeout 테스트.
5. IPC 비용 및 CPU/GPU 작업의 간섭 분석.

**완료 기준**: 실제 R5 task 동작 증명, IVC Trace, Recovery/Fallback, 독립 테스트.

### M7. 최종 결과물/취업 포트폴리오

**할 일**

- 각 Pass의 Before/After IR과 설계 이유.
- GPU Timeline 및 성능 분포 Chart.
- Baseline/Ablation/실패한 조건까지 포함한 Report.
- 재현 가능한 Build/Test/Benchmark One-command.
- 코드 구조, C++ API, Linux RT 및 AUTOSAR 통합 수준.
- GPU/OS/Service/SPE 주요 문제 각각의 정의, Root-cause evidence, 해결 개입, 전후 비교 및 남은 한계.
- GitHub 공개 가능 범위/라이선스 확인.

**완료 기준**: 타인이 README만 보고 동일 보드/SDK 환경에서 실험을 재현 가능. 실제 수치만 이력서에 기재.

---

## 21. 품질 게이트 / Definition of Done

### 21.1 Core Compiler 게이트

- [ ] C++ 기반 MLIR Custom Pass가 있으며, 단순 Shell/JSON 생성이 아님.
- [ ] `mlir-opt`/Custom Tool로 재현되는 Before/After IR 존재.
- [ ] `slice legality`에 대한 Positive/Negative Tests 존재.
- [ ] CUDA Kernel Binary를 실제 GPU에서 실행.
- [ ] 수치 정확성을 Reference와 검증.
- [ ] Slice마다 독립 출력/Buffer Write 영역을 만족.
- [ ] 최소 2개 이상 Variant가 자동 생성됨.
- [ ] Cost Table이 실제 AGX Orin 측정 데이터로 작성됨.
- [ ] Target `sm_87` 및 버전 호환성을 확인함.

### 21.2 Runtime 게이트

- [ ] FIFO/Fixed Priority/Adaptive 각각 독립 실행.
- [ ] Request deadline, priority, release time이 Trace에 저장.
- [ ] Low-priority slice 뒤에 High-priority를 선택할 수 있는 실행 구조.
- [ ] Async Completion 처리 및 오류 감지.
- [ ] OOM/Timeout/Invalid Input/Cancelled Request 처리.
- [ ] 서로 다른 Request의 Buffer Lifetime 안전.
- [ ] Warm-up, 반복 횟수, Seed, Power Mode 기록.

### 21.3 성능/연구 게이트

- [ ] 같은 Workload에 모든 Baseline/Proposed 방법 적용.
- [ ] Deadline Miss / p99 / LP Throughput / GPU Blocking 지표 제시.
- [ ] Ablation 수행.
- [ ] GPU Timeline과 GPU/CPU 시간 구분.
- [ ] 성능이 악화되는 조건을 숨기지 않음.
- [ ] 실험 반복과 신뢰구간 또는 분포 해석.
- [ ] 코드/설정/원본 데이터/보고서 연결.

### 21.4 Planned Real-Time/AUTOSAR/SPE Integration Gates

- [ ] PREEMPT_RT 설치 전 승인/백업/복구 확인.
- [ ] RT Linux가 GPU Hard RT를 보장하지 않는다고 명시.
- [ ] AUTOSAR 구현체와 SOME/IP만 사용한 데모를 구분.
- [ ] CAPI 라이선스 확인.
- [ ] R5 FreeRTOS는 실물 펌웨어 실행 증거 있음.
- [ ] SPE/IVC 변경 전 사용자 승인.
- [ ] 차량 기능안전 인증을 주장하지 않음.

**사용자 최종 방향:** M4 PREEMPT_RT, M5 AUTOSAR Adaptive, M6 SPE FreeRTOS는 최종 프로젝트에서 비중 있게 수행할 목표다. 단, §21.5의 Core Gate 통과와 각 단계의 안전/Feasibility 승인 이전에는 착수하지 않는다. 각 통합은 문제 재현·정의·개입·실측 검증을 포함한다.

---

### 21.5 단계별 심화 통과 게이트

**Gate Core (선행, 필수):** M0~M3와 §21.7의 실제 MLIR GPU Codegen 증거. Core 없이는 본 문서의 통합 단계 시작 금지.

**Gate RT-Linux:** CPU-only priority inversion/RTA + Linux scheduling traces + 일반/RT kernel A/B (권한/버전 확인 및 변경 승인).

**Gate Automotive Service:** 서비스 인터페이스, Request ID/Deadline propagating, reconnection, lifecycle/PHM fault tests. 실제 CAPI 사용 여부가 분명한 증거.

**Gate SPE:** 실물 장비에서 실행한 FreeRTOS 펌웨어의 버전, IVC 데이터, Task Jitter/Stack/Timeout 테스트. 사전 승인 및 복구 계획.

**Gate E2E:** 동일 Workload에서 Compiler-only, +RT-Linux, +Middleware, +SPE의 incremental effect를 각각 측정하고 정확성 및 Overhead까지 보고.

### 21.6 지원서 경쟁력에 따른 완성 수준 정의

| 수준 | 실체 | 이력서 경쟁력 판단 |
|---|---|---|
| Foundation | CUDA GEMM + Slicing + FIFO/EDF Scheduler / 기본 수치테스트 | GPU/시스템 기초 역량 입증. **Compiler 개발 성과로는 약함** |
| **Competitive Core** | **실제 MLIR IR 변환 → GPU Codegen**, Legality/Variants, C++ Scheduler, 강력한 Baseline, 2종 이상 그래프, 정확성·실측·재현성 | **잘 완성하면 신입 Compiler/System SW 지원에서 상당한 차별화 가능** |
| Research-grade Stretch | Runtime **progress-aware slice resizing**, robust cost model, bounded concurrent scheduling, 다양한 실제 모델, statistical evaluation, PREEMPT_RT 통합 | 상위 지원자 수준의 시스템 연구 포트폴리오 후보. 학술적 신규성은 별도 심사 대상 |
| Automotive Integration | PREEMPT_RT 비교, Adaptive AUTOSAR 호환 서비스/실제 CAPI, SPE FreeRTOS 및 IVC 통합과 계층별 문제 해결 증거 | 차량/임베디드 SW 직무의 **중요한 최종 통합 성과**. **Core 완료 후 진행** |

**중요:** AUTOSAR/FreeRTOS는 최종 프로젝트에서 비중 있게 다루되, 얕은 연결만으로 완료 처리하지 않는다. Competitive Core를 먼저 정확히 끝내고, 각 통합에서 발견·정의한 문제와 검증된 해결을 면접에서 설명할 수 있어야 한다.

### 21.7 선행연구/실험/지원서 증거를 위한 보강 게이트

#### Gate 0 — Claim & Novelty Audit (M0에 추가)
- [ ] 2025 RTSS TensorRT, 2026 Quilt, REEF, Orion, RTInfer 논문에서 **분할 단위**, 스케줄러, 메모리 관리, 실험 장치를 비교.
- [ ] `docs/related_work_matrix.md` 작성, Claim 충돌 여부 표시.
- [ ] 가장 강한 2개 Baseline 선정 및 실제 재현 가능성 판단.
- [ ] 회사/학회용 최종 한 문장 문제 정의 확정.

#### Gate 1 — GPU Behavior Evidence (M1)
- [ ] 독립 Warp/Block/Kernel을 구분한 GPU timeline.
- [ ] CUDA Priority Stream baseline에서 겹침/경쟁이 실제 발생함을 검증.
- [ ] Serialized vs Streams 조건과 불가시 큐/Driver 제한 명시.
- [ ] Naive/Tiled/cuBLAS 실행시간 비교. Slice correctness 완료.

#### Gate 2 — Real Compiler (M2)
- [ ] C++ MLIR Pass로 합법적인 IR rewrite.
- [ ] Output row/column coverage proof 또는 assert+tests.
- [ ] MLIR로부터 실행 가능한 GPU binary 생성.
- [ ] 독립적인 IR Test/Runtime Test/Compute Sanitizer.
- [ ] 하나의 kernel size 외에 비정형 shape 테스트.

#### Gate 3 — Scheduler & Robust Model (M3)
- [ ] 실제 AGX Orin 측정으로 비용 모델 작성.
- [ ] Calibration 데이터와 미사용 검증 데이터를 분리.
- [ ] HP p99 / DMR / LP Throughput / GPU Utilization / Launch Overhead를 같이 평가.
- [ ] Fixed vs Adaptive, serial vs bounded concurrency를 분리 비교.
- [ ] 적어도 2종 이상의 실제 Graph/서로 다른 모델을 실험.
- [ ] 실험에서 Proposed가 **지는 조건도** 공개.

#### Gate 4 — Integration (M4~M6)
- [ ] PREEMPT_RT 실제 커널 확인, 동일 조건 비교.
- [ ] AUTOSAR `ara::com` 구현 여부, SOME/IP-only 여부 명확하게 표기.
- [ ] R5 FreeRTOS는 실장 펌웨어/IVC 실제 구동 증거 첨부.
- [ ] End-to-End 통신 오버헤드를 별도 측정.

#### Gate 5 — Recruiter Proof (M7)
- [ ] 누구나 재현 가능한 Git repo, 버전 고정, one-command benchmark.
- [ ] 60~120초 데모 영상: LP 부하 → HP 요청 → GPU timeline → 결과.
- [ ] 2p 요약 포트폴리오 + 10~20p 기술 보고서 + Before/After IR.
- [ ] 핵심 코드와 수치가 일치하는 commit/trace 링크.
- [ ] 기술 면접 연습: GPU 동시 실행, CUDA priority, IR legality, numerical accuracy, Schedulability, RTA 한계 등에 답할 수 있음.

---

## 22. AI 에이전트의 실제 작업 지침 / 첫 요청문

다음 내용을 AGX Orin의 AI 에이전트에게 **첫 번째 명령으로 전달**할 것. 이 문서 자체를 읽도록 하고 각 단계의 증거를 남기도록 지시한다.

> ### AGENT EXECUTION REQUEST
>
> 당신은 Jetson AGX Orin에서 `RT-MLIR: Deadline-Aware AI Compiler & Runtime` 프로젝트를 구현하는 수석 Compiler/System SW 엔지니어 역할을 수행한다.
>
> **우선 전체 `PROJECT_SPEC.md`를 읽고 범위/제약/완료 기준을 파악하라.** 지금은 M0만 수행하라.
>
> 1. 기기를 변경하지 않는 읽기 전용 명령으로 board/SKU/JetPack/L4T/Ubuntu/Kernel/CUDA/GPU Compute Capability/RAM/디스크/컴파일러/LLVM/MLIR/전력 상태를 확인하라.
> 2. 기존 실행 중인 연구 작업/서비스와 충돌 가능성을 분석하라. 파일 삭제·시스템 패키지 변경·Kernel 변경·SPE Flash·재부팅·Power Mode 변경은 실행하지 마라.
> 3. user-space 독립 폴더에 Repository 설계를 준비하고, 실행 가능한 CUDA/MLIR 개발 환경의 Version Matrix를 만들라. 설치가 필요하면 **명령을 실행하지 말고 제안만** 하라.
> 4. `reports/environment_report.md`, `reports/feasibility.md`, `docs/implementation_decisions.md`를 만들고, 사실/추정/미확인 사항을 구분하라.
> 5. M1에서 구현할 CUDA MatMul/Row Slicing의 Kernel Contract, Test Matrix, Benchmark Scenarios, Risk List를 정리하라.
> 6. 보고 시 `현재 환경`, `확인된 제약`, `M1 구현 파일 계획`, `승인 필요한 변경`, `검증 명령`을 제시하라. **수치나 성공을 꾸며내지 마라.**
>
> M0가 끝나면 그 결과에 근거해 M1을 구현한다. 각 마일스톤마다 테스트 및 벤치마크 결과와 Git Commit을 제출한다. 막히면 어디까지 구현되었는지와 재현 가능한 오류를 남기고, 안전한 대안 경로를 제시한다.

### 22.1 에이전트의 매 단계 결과 보고 형식

```text
[Milestone]
[목표 / 이번에 구현한 내용]
[변경 파일 목록]
[사용한 시스템 환경 / 버전]
[실제 실행한 Build/Test 명령]
[Test Pass/Fail 증거]
[성능 측정 원본 및 요약]
[이전 단계 대비 차이]
[알려진 문제 / 실패한 실험]
[다음 단계의 목표]
[사용자 승인 필요한 시스템 변경]
[Git SHA]
```

### 22.2 실패 시 대체 경로

- MLIR NVVM Codegen이 부딪히면: CUDA Kernel로 M1~M3 Runtime 증거를 먼저 확보, MLIR Pass는 IR 변환/Plan 생성으로 분리해 실험 가능 상태 유지. 완전한 Compiler 달성이라고 말하지 말 것.
- PREEMPT_RT 설치가 불가능하면: 일반 Linux에서 `SCHED_FIFO` 권한/정책 비교를 수행하고 'RT Kernel 비교 미실시'로 기록.
- AUTOSAR CAPI가 빌드/라이선스 제한에 걸리면: vsomeip service prototype 또는 순수 IPC로 대체, 정식 AUTOSAR 구현 주장은 피함.
- SPE IVC 플래시가 불가능하면: user-space simulated watchdog로 시스템 UI와 Protocol 설계를 검증하되 `FreeRTOS on R5 구현`이라고 주장하지 않음.
- Slicing이 속도를 악화시키면: Blocking 감소/HP Tail 개선과 LP Throughput 손실을 함께 보고, Workload별 유리한 영역을 정의.
- CUDA Stream Priority가 이미 좋은 결과를 주면: 개선 가능 영역을 정확히 규명하고 부당한 Baseline 설정 금지.

---

### 22.3 AI 에이전트에 대한 RTOS/AUTOSAR 실행 범위 추가 지시

> `PROJECT_SPEC.md` 단일 파일을 읽은 다음 이 문서를 읽어라. CPU/RTOS/AUTOSAR 심화 기능을 별도 하위 모듈로 설계하되, Compiler P0와 기존 GPU 실험을 변경하지 마라. 현재 장비에 대한 시스템 변경 없이 먼저 다음 4가지를 수행하라: (1) JetPack/L4T/Kernel/GPU Driver/SPE/IVC 조건을 읽기 전용 명령으로 조사, (2) CAPI 1.0 및 vsomeip의 라이선스/버전/아키텍처 호환성 평가, (3) RTOS 및 AUTOSAR 상세 개발 계획과 테스트 매트릭스 생성, (4) CPU-only RT scheduling/RTA 및 서비스 프로토콜 Emulator 테스트부터 준비. Root 권한이 필요한 실험, RT Kernel 부트, Device Tree 변경, SPE Firmware Flash는 실행하지 말고 영향/복구 계획을 먼저 보고하라. API·장비 지원은 실제 Build와 Run 증거 없이 확정이라고 보고하지 마라. 각 단계는 소스, 빌드 로그, Test, Raw Trace, 실험 재현 명령을 제출해야 한다.

### 22.5 첫 실행 단계의 절대 범위 제한

이번에 문서를 전달받은 에이전트는 **M0만 수행**하고, 기존 프로젝트를 변경하지 않은 채 다음을 생성한다.

1. `reports/environment_report.md` — 실제 장비, 설치 버전, GPU 기능, 리소스, 기존 작업 충돌
2. `reports/feasibility.md` — NVVM Build/Run, RT Kernel, CAPI, SPE/IVC 등 근거가 있는 지원 가능성 판정
3. `docs/related_work_matrix.md` 및 `docs/novelty_risk.md` — 관련 연구별 분할 단위/스케줄링 기법 차이
4. `docs/implementation_decisions.md` 및 `docs/ADR/ADR-0001.md` — 구현 방식과 대안 비교
5. M1 파일/함수/테스트 목록 및 **승인 필요 작업 목록**

**M0 완료 전 OS/CUDA/JetPack 패키지 변경, RT Kernel 변경, SPE Flash, CAPI 시스템 설치는 금지한다.**


### 22.4 AI 에이전트에 대한 Compiler 검증/선행연구 지시

> 기존 `PROJECT_SPEC.md`를 읽고 **이 명세서의 §0.1 및 §21.7을 우선순위가 높은 검증 요구사항**로 반영하라. 아직 M0만 수행한다. 먼저 `docs/related_work_matrix.md`와 `docs/novelty_risk.md`를 만들고 REEF, Orion, RTSS 2025 TensorRT, Quilt 2026, RTInfer 2026과의 차이를 **정확한 기술 메커니즘별로** 정리하라. 그런 다음 CUDA Priority Stream만으로 GPU Kernel preemption이 보장되지 않는다는 사실을 기준으로 M1 microbenchmark를 설계하라. Core 개발은 '손으로 쓴 CUDA 단순 분할'이 아니라 'MLIR C++ Pass가 실제로 합법적인 Slice를 IR에 생성하고, GPU Codegen이 실행되는 것'까지 달성해야 한다. CUDA priority/serialized/controlled concurrency 및 cuBLAS baseline을 공정하게 검증하고, 실제 측정 전 성능 개선율이나 신규성을 주장하지 마라. RT Kernel 변경, R5 펌웨어, AUTOSAR 설치는 Core 완료 후 사용자 승인 시에만 진행한다. 이 명세서를 수정해야 한다면 diff 및 기술적 근거를 제출하고 버전 관리하라.

---

## 23. 포트폴리오 및 취업 연결

### 23.1 실제 구현 후 강조할 수 있는 기술

| 직무군 | 강조 모듈 | 과장 금지 조건 |
|---|---|---|
| AMD/Arm Compiler | MLIR Pass, LLVM/NVVM, Codegen, IR, test infrastructure | 기존 MLIR API 호출만으로 자체 컴파일러 완성 주장 금지 |
| 보스반도체 System SW/NPU SW | GPU Kernel, Dispatch, Memory Arena, Runtime, Profiling | GPU Runtime을 NPU Driver 개발로 오인하게 표현 금지 |
| 현대오토에버/모비스/HL클레무브 | C++/Linux RT/AUTOSAR Adaptive/SOME-IP | Classic BSW/MCAL 또는 AUTOSAR 인증 주장 금지 |
| 인피니언/임베디드 | ARM, RTOS, FreeRTOS Firmware, IPC | R5 미구현 상태에서 FW 경험 주장 금지 |
| KLA/영상 AI | CUDA Kernel, Memory, Performance Analysis | 자체 커널의 절대성능을 부풀리지 않음 |
| 네이버랩스/로봇 | Multi-request Runtime, GPU Resource Scheduling, Linux | 실제 실시간 제어 안전성을 보증한다고 주장하지 않음 |

### 23.2 이력서 문구(성과 달성 이후에만 사용)

**국문 예시 — 성과 수치 미기재 상태:**

```text
프로젝트: RT-MLIR — AGX Orin 기반 Deadline-Aware AI Compiler & Runtime
- LLVM/MLIR C++ Custom Pass로 GPU MatMul의 독립 Output Slice 및 Kernel Variant 생성
- CUDA/C++ 기반 우선순위/Deadline 인식형 Slice-Level Dispatcher와 Memory Arena 구현
- Jetson AGX Orin에서 CUDA Stream Priority/고정 Slicing/적응형 정책 비교 실험
- GPU Blocking, High-Priority p99 Response, Deadline Miss 및 Low-Priority Throughput 분석
- [실제로 완료한 경우에만] PREEMPT_RT/AUTOSAR Adaptive/SPE FreeRTOS 통합
```

**영문 예시:**

```text
RT-MLIR: Deadline-Aware AI Compiler and Runtime on NVIDIA Jetson AGX Orin
- Developed MLIR C++ passes for GPU kernel slicing, legality analysis, and multi-variant code generation.
- Built a CUDA/C++ runtime with slice-level priority scheduling and a hardware-profiled cost model.
- Evaluated tail latency, deadline misses, and throughput trade-offs under competing GPU inference workloads.
- [Only if verified] Integrated Linux PREEMPT_RT and an AUTOSAR Adaptive service prototype.
```

정량 수치(개선율/소요시간/성공률)는 **반드시 최종 Raw Experiment에서 계산한 실제 값으로만** 채운다.

### 23.3 최종 공개 결과물

1. GitHub Repository (README/Korean+English summary, Build, Tests, Reproduce).
2. Architecture Diagram, UML/Sequence Diagram, Pass Design.
3. MLIR Before/After IR, Runtime Code, CUDA Kernel Code.
4. NVTX/Nsight Timeline screenshots 및 원본 Trace.
5. Baseline/Ablation Graphs, Error Bars/CI, Negative Results.
6. 2~4페이지 Portfolio Summary와 10~20페이지 Technical Report.
7. 데모: LP GPU 작업 중 HP 요청 도착 → Queue/Kernel Timeline → Deadline 비교.

---

### 23.4 AI 에이전트 활용과 면접에서의 본인 설명 책임

AI Agent는 코드를 생성할 수 있지만, 기술 면접에서는 본인의 문제 정의와 검증을 확인한다.

필수 저자/검증 기록:
- 알고리즘의 선택 이유와 대안 비교를 `docs/ADR-*.md`로 남긴다.
- 핵심 Pass의 IR Before/After 3개를 본인이 구두/도식으로 설명할 수 있게 한다.
- `CUDA kernel index`, `buffer lifetimes`, `GPU submission queue`, `deadline miss`를 코드 수준으로 디버깅할 수 있어야 한다.
- 스스로 반례/테스트를 5개 이상 설계해 결과를 확인한다.
- 면접용 5분 Demo/10분 Deep Dive/5분 Whiteboard Explanation을 준비한다.
- 기여 범위를 과장하거나 AI 지원으로 작성한 코드를 본인이 전부 수작업으로 작성했다고 주장하지 않는다.

### 23.5 RTOS/AUTOSAR 심화 이력서 증거 요건

- **RTOS 실질 개발:** `C++ POSIX RT scheduling + Priority Inversion + Response-Time Analysis + FreeRTOS Cortex-R5 Tasks + IPC traces`가 코드/데이터로 확인되어야 함.
- **AUTOSAR 실질 개발:** `ara::com/ara::exec/ara::phm`를 실제로 사용한 범위와 직접 구현한 모듈을 분리하고, Manifest와 장애 시나리오 검증이 있어야 함.
- **컴파일러 실질 개발:** MLIR Pass의 Before/After IR와 GPU Binary 생성 경로, Variant 실측과 Reasoning을 증명해야 함.
- **통합 기술:** 하나의 Request가 Compiler Timing Metadata → GPU Runtime → Adaptive Service → PHM/R5 Notification으로 전파되는 Trace가 있어야 함.
- AI 에이전트가 코드를 작성하더라도 설계 선택, 코드 리뷰, 직접 실행/디버깅 및 실패 사례를 본인이 설명할 수 있어야 함.

### 23.6 회사·직무별 검증 가능한 기술 증거

| 직무군 | 핵심 증거 1 | 핵심 증거 2 | 과장하면 안 되는 부분 |
|---|---|---|---|
| AMD/Arm compiler | LLVM/MLIR C++ Pass 및 GPU Codegen | legality, FileCheck, nontrivial IR rewrite | runtime 스크립트만 만들고 Compiler 개발 주장 |
| BOS NPU/System SW | C++ GPU runtime, allocator, dispatch, profiler | CPU/GPU sync, memory and throughput trade-off | NVIDIA GPU Driver 경험을 NPU Kernel-Mode Driver 경험으로 바꾸기 |
| 현대오토에버/모비스/HL클레무브 | PREEMPT_RT Task 실험, request deadline, failure paths | AUTOSAR Adaptive 서비스, recovery, IPC | Classic BSW/MCAL, ASIL 인증까지 주장 |
| 인피니언/firmware | Cortex-R5 FreeRTOS Task 및 IVC 실험(실제 완료 시) | 디버깅/프로세서간 통신/메모리 리소스 제약 | 미구현 R5를 제품 수준 펌웨어 경험으로 주장 |
| KLA/고영/AI 시스템 | GPU kernel optimization & Nsight profiling | correctness/performance/real model evidence | 오래된 단순 GEMM 예제만으로 혁신적 AI 추론 가속 주장 |

공식/공개 JD 참고:
- AMD GPU Kernel Optimization: https://careers.amd.com/careers-home/jobs/93492
- BOS Core System SW: https://jobs.pathsdog.com/jobs/6568-%EB%B3%B4%EC%8A%A4%EB%B0%98%EB%8F%84%EC%B2%B4-2026-%ED%95%98%EB%B0%98%EA%B8%B0-%EC%8B%A0%EC%9E%85-%EC%97%94%EC%A7%80%EB%8B%88%EC%96%B4-core-system-sw
- BOS ML Systems Runtime: https://kr.linkedin.com/jobs/view/ml-systems-runtime-engineer-%EA%B2%BD%EB%A0%A5-%EC%A0%84%EB%AC%B8%EC%97%B0%EA%B5%AC%EC%9A%94%EC%9B%90-%EC%A7%80%EC%9B%90-%EA%B0%80%EB%8A%A5-at-bos-semiconductors-4376553394

---

## 24. 공식 자료 및 구현 참고 링크

> 아래 링크는 설계 작성 시 공개 문서로 확인한 출처이다. **실제 설치된 JetPack/L4T/MLIR 버전에 맞는 문서**를 사용하라. 문서에 예시로 나오는 최신 GPU 아키텍처(`sm_90` 등)를 AGX Orin(`sm_87`)에 그대로 대입하지 마라.

### NVIDIA / Jetson / CUDA

- [Jetson AGX Orin Developer Kit User Guide](https://docs.nvidia.com/jetson/agx-orin-devkit/user-guide/latest/)
- [NVIDIA GPU Compute Capability — AGX Orin 8.7](https://developer.nvidia.com/cuda/gpus)
- [NVIDIA Jetson Linux r36.4.4 — Real-Time Kernel](https://docs.nvidia.com/jetson/archives/r36.4.4/DeveloperGuide/SD/Kernel/RealTimeKernel.html)
- [NVIDIA Jetson Linux r36.4.4 — Power & Performance](https://docs.nvidia.com/jetson/archives/r36.4.4/DeveloperGuide/SD/PlatformPowerAndPerformance/JetsonOrinNanoSeriesJetsonOrinNxSeriesAndJetsonAgxOrinSeries.html)
- [NVIDIA Jetson SPE Developer Guide (r35.6)](https://docs.nvidia.com/jetson/archives/r35.6.0/spe/index.html)
- [NVIDIA Jetson SPE IVC Example (r36.4)](https://docs.nvidia.com/jetson/archives/r36.4/spe/md__home_jenkins_workspace_Utilities_rt_aux_cpu_demo_fsp_docs_work_rt_aux_cpu_demo_fsp_doc_ivc.html)
- [CUDA C++ Programming Guide: Stream Priorities / Synchronization](https://docs.nvidia.com/cuda/archive/12.9.2/cuda-c-programming-guide/index.html)
- [NVIDIA CUDA Samples — Device Query](https://github.com/NVIDIA/cuda-samples)
- [NVIDIA Nsight Systems](https://developer.nvidia.com/nsight-systems)
- [NVIDIA Nsight Compute](https://developer.nvidia.com/nsight-compute)

### Compiler

- [LLVM Project](https://github.com/llvm/llvm-project)
- [MLIR Getting Started](https://mlir.llvm.org/getting_started/)
- [MLIR GPU Dialect](https://mlir.llvm.org/docs/Dialects/GPU/)
- [MLIR NVVM Dialect](https://mlir.llvm.org/docs/Dialects/NVVMDialect/)
- [MLIR Pass Infrastructure](https://mlir.llvm.org/docs/PassManagement/)
- [MLIR Transform Dialect](https://mlir.llvm.org/docs/Dialects/Transform/)
- [MLIR Linalg Dialect](https://mlir.llvm.org/docs/Dialects/Linalg/)
- [MLIR Bufferization](https://mlir.llvm.org/docs/Bufferization/)
- [IREE (MLIR 기반 Compiler/Runtime 참고)](https://github.com/iree-org/iree)

### AUTOSAR / Service Middleware

- [AUTOSAR Adaptive Platform](https://www.autosar.org/standards/adaptive-platform/)
- [AUTOSAR CAPI GitHub — 공식 소스/라이선스 확인 필수](https://github.com/AUTOSAR/capi)
- [COVESA vsomeip GitHub](https://github.com/COVESA/vsomeip)

### 연구 배경 / 논문을 찾기 위한 키워드

- `GPU priority inversion inference real-time scheduling`
- `REEF microsecond-scale preemption concurrent GPU DNN inference OSDI 2022`
- `Orion interference-aware fine-grained GPU sharing EuroSys 2024`
- `GPU kernel slicing real-time deadline-aware execution`
- `MLIR GPU kernel outlining NVVM lowering`

문헌의 세부 신규성/성능 수치/접근 가능 여부는 **논문 원문 확인 후에만** 보고서에 인용한다.

---

### 24.1 핵심 공식 사실을 확인한 링크 및 버전 정책 (2026-12-03)

- **CUDA Stream Priority:** 우선순위는 Hint이고, 이미 실행 중인 작업 선점/특정 순서 보장은 없다. [NVIDIA CUDA Programming Guide](https://docs.nvidia.com/cuda/cuda-programming-guide/02-basics/asynchronous-execution.html). 따라서 `priority hint` 대 `slice boundary runtime choice`를 직접 비교할 것.
- **MLIR GPU/NVVM:** GPU Dialect의 `gpu.launch`, `gpu.launch_func`와 `gpu-kernel-outlining`, GPU-NVVM lowering 및 `gpu-module-to-binary`가 공식 문서에 소개되어 있다. [MLIR GPU Dialect](https://mlir.llvm.org/docs/Dialects/GPU/), [NVVM Dialect](https://mlir.llvm.org/docs/Dialects/NVVMDialect/). 예제 속 `sm_90`을 Orin에 그대로 적용하지 말고 실제 아키텍처로 지정할 것.
- **Jetson RT Kernel:** [r36.4.4 실시간 커널 절차](https://docs.nvidia.com/jetson/archives/r36.4.4/DeveloperGuide/SD/Kernel/RealTimeKernel.html)는 **이 릴리스의 참고 예시**다. AGX에 설치된 L4T를 확인하고 해당 버전 절차만 사용. 커널 변경/재부팅은 사전 승인.
- **SPE FreeRTOS:** [NVIDIA r36.4 SPE](https://docs.nvidia.com/jetson/archives/r36.4/spe/index.html)는 Cortex-R5 기반 AON SPE 및 FreeRTOS 펌웨어를 설명한다. [IVC Echo 예제](https://docs.nvidia.com/jetson/archives/r36.4/spe/md__home_jenkins_workspace_Utilities_rt_aux_cpu_demo_fsp_docs_work_rt_aux_cpu_demo_fsp_doc_ivc.html)는 Device Tree 변경/재플래시가 필요할 수 있음을 명시한다. **현 설치 버전에서 실물 확인 전 가능하다고 단정 금지.**
- **AUTOSAR CAPI:** [AUTOSAR CAPI Repository](https://github.com/AUTOSAR/capi/)는 community-source이며 R20-11 기반/일부 R23-11 API와 향후 호환을 언급한다. GitHub LICENSE/상업적 사용 조건 및 실제 CAPI 기능은 직접 확인. vsomeip 대체는 `ara::com` 구현이라고 주장 금지.
- **Linux SCHED_DEADLINE:** [Kernel Scheduler 문서](https://docs.kernel.org/scheduler/sched-deadline.html). CPU 예약 정책의 결과를 GPU Hard RT 보장으로 바꾸지 말 것.
- **AUTOSAR Platform Health Management:** [공식 AUTOSAR Adaptive 표준 페이지](https://www.autosar.org/standards/adaptive-platform/). 실제 `ara::phm` 구현 지원은 CAPI Tag/Build로 검증.

모든 공식 링크는 **확인용 참조**이며 특정 OS 설치 명령 실행 허가가 아니다. 리포지토리 내 별도 `DEPENDENCIES.md`에 실제 Checked At, URL, Commit SHA, License, Feature status를 기록한다.

---

## 25. 리스크 목록 / 설계 결정 기록

| 위험 | 원인 | 조기 징후 | 대응 |
|---|---|---|---|
| 커널 분할 후 전체 성능 악화 | Launch/Occupancy/Cache 손실 | Slice 수 증가 시 Total Latency 급증 | Cost Model로 Slicing 조건 제한; negative result 기록 |
| 실제 GPU에서 Priority Interference가 약함 | GPU 동시 실행/Workload 조건 | Unsliced에서도 HP 지연이 짧음 | Workload 길이/Occupancy/stream/queue 상태 분석, 인위적 왜곡 금지 |
| 컴파일러가 실제 Kernel 변환을 하지 못함 | MLIR Lowering 난이도 | Pass가 JSON만 출력 | Track A/B 분리; M2 완성 전 'Compiler' 주장 금지 |
| MLA/LLVM 버전 충돌 | GPU NVVM APIs 변경 | 빌드 실패/Unknown Pass | pinned commit; known-good examples; isolated environment |
| GPU 성능의 큰 분산 | DVFS/발열/백그라운드 | Run 별 Latency 변동 | 온도/Clock/Power 로깅, 실험 교차 반복 |
| CPU 실시간성 악화 | Busy Loop/SCHED_FIFO 오설정 | SSH/GUI 응답 지연 | 적절한 block/wait, thread priority 제한, 복구 루틴 |
| JetPack 훼손 | 커널/드라이버 변경 | 부팅 불가, CUDA 오류 | 사용자 승인, backup/rollback, 분리된 환경 |
| FreeRTOS 연동 실패 | SPE SDK/Device Tree/권한 | IVC channel 미노출 | M6 optional, Software Heartbeat 대체 |
| AUTOSAR 구현 불가 | 라이선스/툴체인/타깃 제한 | CAPI 빌드/실행 실패 | vsomeip 프로토타입 + 정직한 표기 |
| Deadline Miss 결과 과장 | 불충분한 반복/불공정 baseline | 일부 런에서만 개선 | 충분한 Samples, 동일 Workload/설정, Negative Results 공개 |
| 하드웨어 안전성 문제 | 고부하/발열/펌웨어 Flash | 스로틀링/온도 급증 | 정상 Thermal Protection 유지, 실험 중단 조건 정의 |

### 25.1 주요 Decision Log (초기안)

- **D001:** P0는 GPU MatMul 및 CUDA Kernel Slicing. 이유: correctness와 실험 통제가 비교적 쉬움.
- **D002:** GPU 스케줄러는 단일 디스패처/순차 Slice 제출부터. 이유: GPU queueing과 interference 분리.
- **D003:** MLIR out-of-tree C++ Pass 개발 필수. 이유: 컴파일러 개발 실적 명확화.
- **D004:** 처음에는 FP32/Row-major, 고정 Shape 중심. 이유: Layout/Precision 변수가 연구 문제를 가리지 않게 함.
- **D005:** PREEMPT_RT/AUTOSAR/R5는 P0 완료 후. 이유: 실험 장비 안정성과 기술 집중.
- **D006:** 성능 개선율 목표를 수치로 선포하지 않음. 이유: 실제 측정 전 기대값을 사실로 만들지 않음.

각 Decision은 `docs/implementation_decisions.md`에 Date/Option/Reason/Consequences/Reviewer/Test Evidence와 함께 기록한다.

---

## 26. 향후 확장 가능성

1. **Conv2D Graph:** Output Tile뿐 아니라 Halo/Input Reuse의 Slicing Cost 반영.
2. **GPU Kernel Auto-tuning:** Tile Size/Warps/Slice Size 공동 탐색.
3. **CPU+GPU Device Placement:** 일부 연산을 ARM CPU SIMD로 분배하고 이동/Queueing Cost 분석.
4. **DLA Offloading:** TensorRT/cuDLA 호환 경로를 사용하여 별도의 Execution Device Cost Model 확장. CUDA 커널과 DLA의 실행 모델은 다르므로 무리하게 하나의 공통 코드생성기로 통합하지 않는다.
5. **Cortex-R5 Health Monitoring:** IVC 기반 Heartbeat와 FPGA/MCU 연동을 통한 별도 시스템 실험.
6. **AUTOSAR Adaptive Application Manifest:** 실제 사용 가능한 구현체/라이선스 확보 후 정식 `ara::exec/ara::com` 연동.
7. **Energy/Performance:** Power Mode/Clock을 실험 변수로 추가하며 사용자 승인/열 관리 준수.
8. **Formal-ish schedulability analysis:** 실제 GPU 관측지연을 기반으로 Response-Time Analysis의 가정/한계를 문서화.
9. **Dynamic Shape:** Shape별 변형/Cost Table 및 Runtime Profile Selection.
10. **Real Models:** 공개 모델의 ONNX 기반 소형 그래프 연동. Unsupported operator/plugins 처리와 Numerical Correctness 분리.

---

## 27. 최종 확인 사항 및 AI 에이전트 인수인계

이 프로젝트에서 **직접 설계/구현해야 하는 핵심 세 가지**:

1. **CUDA GPU Kernel** — 기본 MatMul/Row-Sliced MatMul을 구현하고 수치 및 성능을 검증.
2. **MLIR Compiler Pass** — IR 분석, Slice Legality, Variant Generation, GPU Code Generation 및 실행 계획 출력을 자동화.
3. **C++ Real-Time GPU Scheduler/Runtime** — Deadline/우선순위/Cost Model을 이용해 Slice 경계에서 실행 대상을 선택.

그다음 **PREEMPT_RT Linux**로 CPU 스케줄링 영향 검증, **AUTOSAR Adaptive**로 차량용 서비스 통합, **SPE Cortex-R5 FreeRTOS**로 별도 실시간 모니터링까지 확장한다.

**성공의 기준은 기술 이름을 많이 사용하는 것이 아니라, 모든 핵심 기능이 실제 코드와 측정으로 재현되는 것**이다. 처음부터 모든 플랫폼을 설치하려 하지 말고 **M0 환경 진단 → M1 CUDA 재현 → M2 실제 MLIR Pass → M3 Scheduler/Cost Model** 순서로 수행한다.

---

**AI Agent 최종 명령:** 이 파일을 `PROJECT_SPEC.md`로 저장하고 §0, §0.1, §18, §19, §21, §22를 먼저 읽은 다음 **M0만** 시작하라. 불확실한 기능의 지원 여부는 추정하지 말고 보고하라. 구현 시작 시 Core를 선행하고, 실제 검사 가능한 증거를 각 Gate마다 남긴다. 이 파일 하나만으로 모든 핵심 요구사항을 확인할 수 있어야 한다.

*문서 끝. 이 통합본은 설계 명세이며 실측/구현 사실이 아니다. 개발 진행에 따라 각 변경은 Git Commit, Design Decision, Raw Trace로 추적한다.*
