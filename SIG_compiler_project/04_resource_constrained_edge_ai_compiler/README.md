# E4 — Resource-Constrained Edge AI Compiler
**민간 제조 외관 검사 모델을 위한 메모리·정밀도 인식형 AI Compiler 연구**
**Status:** PLANNED | **Parent:** RT-MLIR | **작성 기준:** 2026-12-17 KST

## 1. 목표

RT-MLIR이 GPU Kernel scheduling boundary와 Deadline에 초점을 맞춘다면 E4는 민간 생산품 표면 외관 검사 모델에서 **메모리 사용량, 정밀도, 계산 비용**을 중심으로 compiler optimization을 연구한다. 목표는 모델을 새로 학습하는 것이 아니라 작은 공개 또는 자체 합성 검사 모델의 연산 그래프를 분석하고 최적화하는 것이다.

대상 영상은 산업용 제품 표면/결함의 offline 이미지이며 사람, 차량 추적, 군사적 목표 탐지, 무기 탑재·제어에는 사용하지 않는다. 실물 산업 장비는 제어하지 않는다. 일반적인 AI compiler, C++/CUDA/LLVM/MLIR, hardware cost model 및 모델 검증 역량을 포트폴리오로 증명한다.

## 2. 기술적 문제 및 가설

- RQ1: 여러 연산의 tensor lifetime이 겹치지 않아도 별도 buffer를 유지하면 peak activation memory가 커지는가?
- RQ2: 단순한 lifetime-based allocation과 alignment-aware reuse 사이에 어떤 차이가 있는가?
- RQ3: 개별 operator의 실행시간 감소가 layout conversion 및 tensor copy를 포함한 전체 model latency 감소로 이어지는가?
- RQ4: 검사 모델에서 FP32/FP16/INT8가 정확도와 메모리 사용량에 주는 영향은 무엇인가? 정밀도 변경과 kernel 최적화는 분리하여 평가한다.
- RQ5: 기존 MLIR bufferization/최적화 또는 TensorRT 등 외부 baseline 대비 직접 개발한 정책의 효용이 실제로 있는가?

## 3. Workload 및 입력 계약

첫 대상: 고정 입력 shape의 toy CNN 또는 소형 공개 검사 classifier/feature extractor. 자체 합성 부품 표면 fixture와 공개 사용 허가된 산업 검사 데이터만 활용. 공개 모델 및 데이터 license와 redistribution 조건을 기록한다.

MVTec AD는 비상업 연구용 CC BY-NC-SA 4.0 데이터이다. 사용 시 공식 조건과 귀속 요건을 확인하고 원본 데이터를 GitHub에 재게시하지 않는다. 소스 공개 범위 및 데이터 생성 절차를 명시한다.

모델에 대해 graph hash, weights hash, input shape/dtype/layout, preprocessing, calibration split, validation/test split, output semantics를 고정한다. 테스트 set을 calibration이나 policy tuning에 사용하지 않는다. 모델 정확도 개선을 compiler optimization으로 주장하지 않는다.

## 4. 아키텍처

    Frozen model / synthetic inspection fixtures
      -> supported graph import or explicit MLIR fixture
      -> IR analysis (shape, dtype, use-def, tensor lifetime)
      -> custom memory planning / cost-based transform
      -> existing MLIR lowering and backend
      -> verified CPU/GPU code or call to reference kernels
      -> output comparison and memory/time measurement

RT-MLIR에서 실제 검증된 compiler/backend/manifest의 버전을 재사용한다. 실행 ABI와 numerical correctness 검증을 다시 거치며 같은 코드를 새 알고리즘으로 포장하지 않는다. 기존 DATS, K4 slicing을 중심 기능으로 중복 구현하지 않는다.

## 5. 직접 개발할 핵심 후보

### E4-A — Alignment-Aware Static Arena Planning

Tensor use-def/liveness를 정적 schedule에서 분석한다. 각 tensor의 byte size, alignment, lifetime interval을 기록한다. 동시 live tensor의 buffer 영역은 겹치면 안 되며 alias/in-place는 명시적인 legality analysis가 있을 때만 허용한다.

비교할 방식:
- B0: tensor별 개별 allocation (참조).
- B1: 기존 MLIR bufferization/ownership 관련 변환.
- B2: 단순 lifetime reuse allocator.
- P1: alignment-aware free-block reuse + fragmentation accounting.

직접 구현: lifetime 추출, byte-size overflow 검증, alignment validation, offset assignment 및 arena verifier. 정적 shape 및 명시적 sequential schedule로 범위를 좁힌다. dynamic shape, asynchronous GPU use, multi-stream lifetimes는 첫 대상에서 제외하고 필요할 때만 확장한다.

목적: 정적 계획의 arena bytes와 실제 측정한 peak memory를 줄일 수 있는지 평가한다. Arena의 이론 크기를 GPU 전체 RSS 또는 실제 device peak와 동일시하지 않는다. 기존 MLIR 버퍼화가 수행하는 기능과 직접 개발하는 할당 정책을 구분한다.

### E4-B — Cost-Aware Layout/Transform Selection

지원하는 small subgraph(Conv/MatMul + activation 등)에서 layout 또는 tiling 후보의 변환 가능성과 비용을 분석한다. 기존 MLIR transform API를 활용할 수 있지만 후보 선택 기준과 비용 비교는 직접 구현한다.

비용 항: operator latency, reformat/copy cost, peak live buffer estimate, compile-time search budget. 각 항의 단위를 명시하고 profiling 값과 계산 추정 값을 분리한다. 정확한 cost가 없다면 기존 변환 또는 보수적인 기본 경로를 유지한다.

Baseline: 기존 표준 MLIR pass, 항상 동일 layout, 후보별 실제 측정값을 활용한 offline oracle, cost model 선택. Held-out shapes에서 prediction error와 실제 선택의 regret을 검증한다. 정밀도, kernel family, 타이밍 환경을 비교군 간 통제한다.

### E4-C — Quantization Validation (선택)

우선 FP32 정확성을 확립한다. 이후 지원되는 FP16 또는 INT8 경로가 실제 검사 모델에서 필요한 경우, 기존 MLIR quant dialect나 ONNX Q/DQ 기반 경로의 scale/zero-point/rounding/saturation 및 accumulator 의미를 검증한다.

단순 dtype cast를 양자화로 부르지 않는다. 실제 INT8 연산 지원과 dequantization overhead를 구분하고, backend가 내부적으로 어떤 dtype을 실행했는지 확인한다. Accuracy/latency/memory trade-off를 제시하며 동일한 정확도라고 가정하지 않는다. 이 단계는 무기/표적 모델을 위한 가속이 아니라 offline 민간 제품 검사에 한정한다.

### E4-D — Optional Fused Inspection Operator

프로파일에서 별도 elementwise epilogue 또는 layout conversion이 실제 병목인 경우에만, 제품 검사 모델의 작은 연산에 대한 fused variant를 검토한다. 기존 RT-MLIR의 K4/K5와 중복되면 재사용하거나 연구 범위에서 제외한다. correctness, tail handling, memory traffic, latency, baseline과의 공정한 비교를 필수로 한다. 무조건 새 kernel을 추가하지 않는다.

## 6. 파일/테스트 계획

| 파일 | 책임 |
|---|---|
| models/README.md | 모델 출처/라이선스, weight hash, 입력 계약 |
| compiler/analysis/liveness.cpp | tensor lifetime 분석 |
| compiler/passes/arena_planning.cpp | alignment-aware allocation policy |
| compiler/passes/layout_cost.cpp | 변환 비용 분석/선택 |
| compiler/tests/ | IR before/after, FileCheck, legality/negative cases |
| runtime/arena_verifier.cpp | plan 범위/중첩/ABI 검사 |
| tests/reference_compare.cpp | CPU reference 및 backend 비교 |
| tools/measure_memory.py | 추정/실측 memory 구분 |
| tools/evaluate_inspection.py | fixed dataset split 및 지표 |
| reports/ | compiler IR, binary, 수치/성능/정확도 |

## 7. 실험 계획

| 그룹 | 비교 목적 |
|---|---|
| B0 | unoptimized supported reference |
| B1 | 기존 MLIR 기본 최적화 |
| B2 | 단순 static arena reuse |
| P1 | alignment-aware arena policy |
| P2 | P1 + cost-aware layout selection |
| P3 | P2 + optional precision variant, 정확도와 별도 비교 |
| EXT | 같은 모델/장치/정밀도의 가능한 외부 reference (TensorRT 등) |

한 번에 한 최적화를 켠다. 다른 backend를 사용하면 실행 설정/graph partition/precision 차이의 confounding을 기록한다. CPU/GPU timing clock domain을 구분하고 warmup/반복 횟수/trace overhead를 명시한다. Hardware 측정은 안전한 승인 창이 있을 때 수행한다.

필수 지표: static arena bytes, allocation count, 실제 측정 peak memory(방법 명시), model latency p50/p95/p99, throughput, copy/reformat count, compile time, cost prediction error, max absolute error 및 scale-aware numerical tolerance, 검사 정확도 또는 공개 평가 지표(모델에 적합한 AUROC/F1 등). Accuracy threshold는 baseline 확인 후 사전 등록한다. 과도한 정밀도 손실을 성능 개선으로 숨기지 않는다.

## 8. 완료 기준

E4.0: RT-MLIR compiler/backend 증거와 모델/데이터/라이선스/도구 revision 확정.
E4.1: frozen graph import 및 CPU reference, supported shape 범위 명시.
E4.2: memory planner의 legality/overflow/alignment/live overlap unit/property tests, IR 기록.
E4.3: cost-aware transform 선택과 held-out shape 평가; unsupported op/shape 오류 처리.
E4.4: 실제 backend 생성/실행, 수치 동등성 및 sanitizer(해당 시).
E4.5: baseline/ablation 성능 및 검사 정확도 trade-off, negative results, 재현 및 독립 리뷰.

GPU를 사용하지 못하면 host/IR 검증까지만 기록하고 device 성능을 주장하지 않는다. 비교 대상보다 개선이 없어도 원인과 한계를 설명하고 최종 성과의 표현을 조정한다.

## 9. 포트폴리오

완료된 부분에 한하여 MLIR C++ custom analysis/pass, memory planning, layout 비용 분석, code generation, quantized inference 검증을 기술한다. 실제 달성한 수치와 조건, 외부 라이브러리 및 직접 개발 범위를 구분한다. 특정 NPU driver 개발이나 실제 양산 장비 적용을 주장하지 않는다.

## 10. 참고 자료

- MLIR Bufferization: https://mlir.llvm.org/docs/Bufferization/
- MLIR Transform Dialect: https://mlir.llvm.org/docs/Dialects/Transform/
- MLIR Quantization: https://mlir.llvm.org/docs/Quantization/
- MLIR Quant Dialect: https://mlir.llvm.org/docs/Dialects/QuantDialect/
- MVTec AD 공식 설명/라이선스: https://www.mvtec.com/research-teaching/datasets/mvtec-ad
- RT-MLIR 계획: ../RT_MLIR_AGX_Orin_Unified_Project_Spec_v3.md

## 공통 개발 및 승인 규칙

- 상태: PLANNED / NOT STARTED. 본 문서는 구현 또는 성능 개선 완료를 의미하지 않는다.
- 선행 조건: RT-MLIR M0~M7의 실제 완료 증거와 사용자의 검토를 먼저 확보한다. 현재 M2 GPU-free 개발 및 M1의 제한된 실측 기록은 전체 완료 증거가 아니다. 최신 로컬 소스와 원격 SHA를 대조한다.
- 대상: Jetson AGX Orin의 민간 차량/산업용 비작동 시험 환경. 실제 차량 제어, 운용 중인 장비, 무기체계 또는 군사 임무용 시스템과 연결하지 않는다. 모든 데이터는 공개 허가 자료 또는 합성 데이터로 제한한다.
- 기존 RT-MLIR과 별개 CMake project, 독립 build directory, 별도 실행 설정 및 실험 결과 디렉터리를 사용한다. 부모 CMake에 자동 추가하지 않는다.
- 기존 AISA 연구 컨테이너, GPU 및 호스트 상태를 보호한다. CPU 부하 시험도 동시 연구에 영향이 없는 승인된 범위에서 수행한다. GPU query/launch/profile, OS/driver/RT kernel/power/Device Tree/firmware 변경 등은 부모 AGENTS.md 승인 조건을 따른다. 장비 재부팅·플래싱·privileged mode 금지(별도 승인 및 복구 계획 없이는 진행하지 않는다).
- 시작 전 환경, dependency tag/commit/license, Git SHA, 모델/fixture hash, CPU/GPU 설정, 반복 횟수, clock domain, seed, warm-up, measurement window를 기록한다.
- 문제 발견 → 재현 → baseline → 경쟁 가설 → 원인 분석 → 제한된 개선 → ablation → 정확성/성능/회귀 검증 순서로 진행한다. 기대 효과는 가설로 표기하고 실패 및 음성 결과도 보존한다.
- 테스트 결과는 host-only, simulation, actual device, GPU, actual bus 등으로 구분한다. p99/max observed는 WCET가 아니며, SIL은 HIL이 아니다. 표준의 일부 사용은 인증/적합성 보장이 아니다.
- 숫자로 된 성능 목표는 baseline pilot 이후 고정하는 실험 목표이지 현재 성과가 아니다. 비교군의 설정과 입력은 동일하게 유지한다. 평균뿐 아니라 분포, 표본 수, 신뢰구간, 실패 및 미완료 요청을 보고한다.
- 공개 저장소에 사내 코드, 채용공고 원문 대량 복제, 실제 차량 데이터, 계정 정보, 라이선스 제한 자료, 비공개 연구 정보를 넣지 않는다. 채용 연결은 일반적인 역량에 한정하며 기업 내부 결함을 확인했다고 주장하지 않는다.
- 새로운 이름을 부여했다고 신규성이 입증되는 것은 아니다. 관련 기술과 공개 문헌을 비교하고 자체 설계와 외부 라이브러리 사용을 구분한다.
- 로그 변경은 사용자가 명시적으로 요청할 때만 수행한다. 기록 시 YYYY-MM-DD HH:mm KST, 소스/증거 SHA, 변경 사항과 미검증 범위를 포함한다.

## 공통 산출물 구조 (아래는 앞으로 생성할 예정 경로)

    README.md                  # 본 계획서
    CMakeLists.txt              # 독립 build
    docs/
      requirements.md           # 요구사항 ID 및 acceptance criteria
      architecture.md           # 모듈, 책임, 데이터 계약
      adr/                      # 설계 선택/대안/근거
      related_work.md           # 관련 기술과 차별성 한계
      traceability.csv          # requirement -> source -> test -> evidence
    src/ include/ tests/ tools/ configs/
    workloads/                  # 공개 허가 또는 합성 fixture, seed
    experiments/                # run config, raw, analysis, summary
    reports/                    # 실험 결과, 실패, 한계 및 포트폴리오 증거

실험별 manifest에는 run_id, source_commit, build_hash, config_hash, seed, repeat, OS/compiler/library version, device, resource settings, timestamps/units, status, error reason을 포함한다. 원시 결과는 덮어쓰지 않는다. Test failure도 결과로 보존한다. 계획서에서 정의한 인터페이스는 제안이며 실제 소스 검토 후 ADR을 통해 확정한다.

## Agent 착수 보고 계약

이 폴더를 활성화하라는 사용자의 요청을 받은 후에만 다음을 보고하고 착수한다: (1) 선행 프로젝트 완료 증거와 최신 SHA, (2) 이전 결과의 재사용 여부와 버전, (3) 재현할 문제와 대조 가설, (4) 파일 단위 설계 및 unit/integration test 목록, (5) 실험 규모/자원 제한/승인 필요 사항, (6) 일정 대신 각 단계의 완료 기준, (7) 관련 연구 및 표준 버전·라이선스 확인. 설계 변경은 ADR로 남긴다.
