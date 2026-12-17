# E3 — Mixed-Criticality SDV Platform
**차량용 비안전 기능의 통합 컴퓨팅 자원 간섭 분석 및 격리 정책 개발**
**Status:** PLANNED | **Parent:** RT-MLIR | **작성 기준:** 2026-12-17 KST

## 1. 실제 산업 방향과 문제 선택

현대모비스는 2026-05-28 Eclipse SDV/S-CORE 참여 및 Linux에서 SW 간 간섭을 줄이는 컨테이너 기술 공개 계획을 발표했다. 이는 소프트웨어 통합과 자원 간섭을 연구할 공개 산업적 근거다. 2026-12-15 Eclipse Foundation은 S-CORE 1.0 공개를 발표했다. 이 자료는 플랫폼의 방향을 확인한 것이며 현대모비스의 비공개 성능 문제나 결함을 확인한 것이 아니다.

본 연구는 AGX Orin에서 **인포테인먼트 UI mock, 실내 편의 상태 표시, 오프라인 이미지 처리, 진단 로그 재생**과 같은 민간 차량 비안전 기능을 합성 workload로 실행한다. 브레이크·조향·동력계·ADAS 제어에는 연결하지 않고 제어 신호를 송신하지 않는다. Mixed-criticality는 실험용 서비스 중요도 구분이며 ASIL/기능안전 수준을 뜻하지 않는다.

현대차그룹의 SDV 통합 검증·임베디드 플랫폼·AUTOSAR 관련 직무에 필요한 시스템 소프트웨어 역량을 증명한다. 기존 Car SDV/E/E 프로젝트와는 별개로, 검증된 데이터 계약을 참조할 수 있으나 E/E mapping validator나 주기 scheduler를 그대로 중복 구현하지 않는다.

## 2. 연구 질문

- RQ1: 단일 SoC에서 CPU 또는 메모리/IO 부하가 실내 상태 표시와 UI 지연에 어떤 영향을 미치는가?
- RQ2: 정적 자원 분리와 제한된 적응형 정책이 동일한 비안전 workload에서 tail latency 및 처리량을 어떻게 변화시키는가?
- RQ3: CPU 사용량이 높지 않아도 메모리/IO pressure가 증가하는가? 관측 가능한 지표로 원인을 구분할 수 있는가?
- RQ4: 과도한 자원 조절로 오히려 지연 변동이 증가하는가? 정책 변경의 비용과 안정성을 측정한다.
- RQ5: Classic의 SWC/RTE/BSW 개념과 Adaptive 서비스 인터페이스의 차이를 비작동 모형에서 설명하고 검증할 수 있는가?

## 3. 아키텍처

    Synthetic Cabin Data -> Read-only Service Adapter -> UI Mock
                           -> Logs / Offline Reports
    Image Processing Mock -> Background Workload
    Diagnostic Log Replay -> Background Workload

    Metrics collector (process/CPU/memory/IO/pressure)
       -> interference analysis
       -> bounded user-space resource policy (project processes only)
       -> experiment recorder

초기 CPU-only. GPU 실험은 실제 필요가 입증되고 안전한 창이 승인된 경우에만 추가한다. RT-MLIR의 CUDA scheduler와 SA-LLF는 재구현하지 않으며 선택적으로 versioned interface로 사용한다.

## 4. 자체 설계 후보

### E3-A — Interference Characterization Matrix

각 서비스 단독 latency/throughput/RSS/CPU/pressure를 기준으로, project-owned synthetic load를 한 종류씩 추가한다. 측정한 baseline과 혼합 실행의 차이를 행렬화한다. CPU, memory, IO 효과를 각각 분리하고 두 종류 이상 간섭은 후속 실험으로 분리한다.

지표 예시: slowdown ratio = mixed p95 / isolated p95. p95 표본 수가 부족하면 quantile 결과를 유보한다. 단순 상관관계를 원인이라고 결론 내리지 않으며 부하 하나만 바꾸는 통제 실험으로 원인을 확인한다.

### E3-B — Bounded Resource Profile Selector

프로젝트 서비스에 한정해 미리 검증한 소수 profile을 비교한다. 예: baseline, background workload 수 제한, 표시/로그 작업의 주기 분리, 승인된 자원 제한 설정. 각 profile의 입력·출력과 서비스 기능 차이를 기록한다.

제안 policy는 관측 window의 UI 응답시간, backlog, resource pressure를 보고 profile 유지/전환 후보를 추천하는 user-space 정책이다. 첫 단계는 offline replay에서만 평가한다. 전환 횟수와 최소 유지 기간을 기록하고 자원 프로파일이 동일한 기능을 유지하는지 검증한다. 성능 및 처리량 하한을 함께 제시한다. 승인된 sandbox에서만 실제 적용을 검토하며 호스트 전역 cgroup/IRQ/커널 변경 또는 real-time thread 제어는 하지 않는다.

### E3-C — Non-actuating Service Contract Mapping

실내 온도 표시용 synthetic SWC 및 RTE-like interface, Adaptive-style read-only service 사이의 mapping을 문서화한다. Interface version, unit, update rate, invalid sample 표시 정책을 검증한다. ARXML은 공개 스키마·라이선스 조건을 먼저 확인하고 필요한 최소 범위에서 검토한다. AGX Orin의 POSIX Linux에서 작성한 mock을 실제 Classic AUTOSAR OS/RTE/MCAL로 표현하지 않는다.

실제 AUTOSAR 또는 S-CORE 구성 요소를 가져올 경우 version/tag, build 가능성, license, 제공 API와 직접 구현한 코드를 분리한다. S-CORE와 AUTOSAR를 동일한 표준이라고 주장하지 않는다.

## 5. 구현 파일 계획

| 파일 | 책임 |
|---|---|
| configs/services.yaml | workload와 중요도/자원 profile 정의 |
| src/workloads/ui_mock.cpp | 비안전 표시 작업 |
| src/workloads/log_replay.cpp | 합성 진단 로그 읽기 |
| src/metrics/process_metrics.cpp | 관측 및 sampling |
| src/analysis/interference_matrix.cpp | 단독/혼합 비교 |
| src/policy/profile_selector.cpp | 제한된 profile 선택/추천 |
| src/adapter/cabin_state_adapter.cpp | read-only 데이터 표시 |
| docs/interface_mapping.md | Classic/Adaptive/S-CORE 차이 및 적용 범위 |
| tests/policy_replay_tests.cpp | 정책/경계/불변조건 |
| tools/run_experiment.py | 환경·실행 설정·결과 관리 |

## 6. Baseline 및 실험 설계

| 그룹 | 조건 |
|---|---|
| S0 | 각 앱 단독 실행 |
| S1 | 동일 설정의 혼합 workload |
| S2 | 정적 background workload cap |
| S3 | 미리 정의한 정적 분리 profile |
| S4 | offline replay 기반 profile selector |
| S5 | 승인된 프로젝트 sandbox에서 정책 적용 및 비교 (가능할 경우) |

고정 합성 trace와 동일 기능, 동일 실행 환경을 사용한다. 로그 축약/표시 갱신률 변경은 기능 저하 trade-off로 별도 기록한다. 부하 강도는 baseline pilot 후 고정하고 사용 중인 연구 장비의 리소스 한도를 준수한다. 한 번에 한 변수를 변경하며, 온도/전력 등 confounder를 읽기 전용으로 기록한다. OS 전역 설정 변경을 실험의 기본 요건으로 삼지 않는다.

측정: UI latency p50/p95/p99, 지연 초과 건수(실험용 objective), background throughput, backlog, CPU time/usage, RSS, memory/IO pressure(지원 시), policy switch count, policy overhead, 부하 전후 정합성. cgroup v2/PSI는 실제 커널 지원과 위임된 권한을 검증하고 제한을 명시한다. CPU 자원 분리가 GPU/메모리 대역폭 격리를 자동 보장하지 않는다.

## 7. 완료 Gate

E3.0: Car SDV/E/E 및 RT-MLIR 재사용/중복 검토, 공개 사업 근거 및 실제 platform API 확인.
E3.1: 단독/혼합 workload의 기능 및 동일 trace 검증.
E3.2: 한 가지 이상의 간섭 패턴을 통제 실험으로 확인하거나 재현 실패 기록.
E3.3: static profile 및 offline policy comparison; 잘못된 profile, 부족한 sample, oscillation test.
E3.4: 허용된 환경에서 before/after 결과 및 기능/처리량 trade-off 분석.
E3.5: 서비스 interface mapping, 실제 표준 사용 수준, 재현 실험, 독립 리뷰.

실험 acceptance: 정상 synthetic 상태가 정확히 표시, invalid 상태가 정상으로 처리되지 않음, 동일 trace의 모든 처리 결과 accounting, 독립 baseline과 정책 비교, regression/negative result 보존. 수치 성능 목표는 pilot 전에는 확정하지 않는다.

## 8. 취업/포트폴리오

차량용 통합 컴퓨팅 플랫폼의 자원 간섭 분석, Embedded Linux 계측, 서비스 인터페이스 계약, 통합 테스트 및 정책 설계를 증명한다. AUTOSAR Classic 실제 stack/MCAL을 사용하지 않았다면 mock이라고 표현한다. ISO 26262/ASIL, 생산차량 적용, hard-real-time 보장 등은 주장하지 않는다.

## 9. 참고 자료

- Hyundai Motor Group / 현대모비스 2026-05-28 발표: https://www.hyundaimotorgroup.com/ko/news/hyundai-mobis-open-source-mobility-sw-platform
- Eclipse S-CORE 1.0 발표 (2026-12-15): https://newsroom.eclipse.org/news/announcements/automotive-industry-delivers-landmark-open-source-software-platform-eclipse-s
- S-CORE 문서: https://eclipse-score.github.io/score/main/introduction/index.html
- Linux cgroup v2: https://docs.kernel.org/admin-guide/cgroup-v2.html
- Linux PSI: https://docs.kernel.org/next/accounting/psi.html — 실제 장비 kernel version 문서를 별도로 선택.
- AUTOSAR Classic Platform: https://www.autosar.org/standards/classic-platform
- Eclipse SSAM 후보: https://projects.eclipse.org/proposals/eclipse-ssam — 실제 활용은 공개 버전/라이선스 검증 후 결정.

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
