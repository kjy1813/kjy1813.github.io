# E1 — Real-Time Embedded Middleware
**민간 산업용 설비 상태 표시용 임베디드 미들웨어 및 데이터 전달 품질 분석**
**Status:** PLANNED | **Parent:** RT-MLIR | **작성 기준:** 2026-12-17 KST

## 1. 목표 및 채용 연결

기존 RT-MLIR은 GPU 커널과 CPU/GPU 실행 경계를 중심으로 최적화한다. E1은 그 결과를 수정하지 않고 C++ 데이터 전달·객체 생명주기·리소스 관리 역량을 별도 검증한다. 민간 공장의 가상 온도, 습도, 진동 RMS, 설비 가동 상태를 모니터링하는 대시보드만 대상으로 한다. 제어 명령이나 실제 장비 구동 경로는 없다.

이 프로젝트는 C/C++ 시스템 프로그래밍, Embedded Linux, RTOS 기본 개념, DDS의 표준 QoS 이해, 멀티스레딩, 소프트웨어 신뢰성 시험이라는 일반 직무 역량을 보여주기 위한 것이다. 특정 군사 시스템에 대한 요구조건/메시지 규격/임무 성능을 모사하지 않는다. 앞서 논의한 채용 연결은 방향을 제시하는 것이며 개별 공고의 자격·우대 원문은 지원 시점에 공식 채용 페이지에서 별도 확인한다.

## 2. 연구 질문과 관찰할 문제

- RQ1: 생산자가 빠르고 소비자가 느릴 때, 대시보드 데이터의 누적과 중복 저장이 얼마나 발생하는가?
- RQ2: 표시 목적의 최신 상태와 기록 목적의 이벤트를 하나의 정책으로 처리하면 어떤 정보 손실 또는 메모리 사용량 변화가 나타나는가?
- RQ3: 미들웨어의 history/resource-limits 설정과 애플리케이션의 자료구조 선택이 별개로 어떤 영향을 주는가?
- RQ4: 재접속 시 이전 세션의 데이터가 표시될 가능성이 있는가? 재현 가능하고 이해하기 쉬운 상태 계약은 무엇인가?
- 모든 문제는 아직 가설이다. 먼저 baseline에서 관찰하고 없으면 제안 기능을 축소하거나 폐기한다.

## 3. 시스템 구조 및 범위

    Synthetic Sensor Publishers (temperature, humidity, RMS)
         -> DDS implementation (local sandbox, version pinned)
         -> Read-only display adapter
         -> Bounded sample store -> Console/CSV dashboard
         -> Offline analytics
    Fixture generator -> deterministic trace -> replay/test harness

초기에는 단일 프로세스 순차 구현과 CPU-only 테스트로 시작한다. 이후 로컬 DDS 예제를 별도 adapter로 연결한다. 실제 네트워크 장비·외부 호스트와 연결하지 않으며, 테스트 대상 데이터는 표시 전용이다. DDS는 직접 재구현하지 않고 표준 호환 구현체를 활용한다.

## 4. 데이터 계약 (초안)

| 필드 | 의미 | 검증 |
|---|---|---|
| sensor_id | 합성 센서 식별자 | 등록 목록에 존재 |
| schema_version | 메시지 스키마 | 지원 버전 명시 |
| sample_id | 샘플 식별자 | fixture 단위 유일 |
| session_id | 샘플 묶음 세션 | display adapter에서 구분 |
| generated_at | 생성 시간/clock id | 동일 clock에서만 차이 계산 |
| value | 스칼라 관측값 | finite, 명시 범위 |
| unit | C, %RH, mm/s 등 fixture의 단위 | 스키마 일치 |
| quality | GOOD/MISSING/INVALID | 표시 및 통계에 분리 |

메시지 상태: RECEIVED / ACCEPTED / REJECTED / DISPLAYED / SUPERSEDED. 각 transition의 이유를 기록한다. 필드가 없거나 버전/단위 불일치일 때는 invalid 표시, 수치로 대체하지 않는다. 시간 정보는 식별자와 별개이며 불일치 시 age 계산을 하지 않는다.

## 5. 직접 설계할 자료구조 및 정책 후보

### E1-A — 표시 목적의 Latest-State Store

기존 baseline은 모든 샘플을 vector에 추가하고 순서대로 처리하는 단순 구현. 관측 대상은 메모리 증가, 오래된 표시값, 불필요한 복사. 개선 후보는 sensor_id별 최신 값만 보관하는 bounded store와 읽기 시 일관된 snapshot을 제공하는 인터페이스다.

- 후보 자료구조: fixed-index array 또는 bounded map. 용량, 신규 sensor 처리 정책, 등록/해제 정책을 명시한다.
- 원소는 value, unit, quality 및 sample/session ID를 함께 보존한다. 최신 값 교체 수를 별도로 집계하여 조용한 손실로 숨기지 않는다.
- Snapshot은 복사 기반 구현을 첫 기준으로 삼는다. 실제 할당/복사 비용을 측정한 후에만 대안 자료구조를 검토한다.
- 기록용 이벤트는 최신값으로 덮어쓰지 않고 독립된 단순 로그에 보관한다. 표시용 cache를 신뢰성 있는 이벤트 기록으로 해석하지 않는다.
- 직접 구현할 산출물: Store 인터페이스, snapshot 계약, 등록 경계 검사, unit tests, 메모리 사용 및 샘플 accounting 분석기.

### E1-B — Data Quality Accounting

모든 fixture 샘플이 accepted/rejected/superseded/displayed 중 어디에 해당하는지 추적한다. 동일 sample_id가 여러 terminal bucket에 중복 집계되지 않아야 하며, 폐기 이유와 버전 불일치는 결과 파일에 남긴다. CPU-only reference oracle은 전체 입력 trace를 순차 처리하여 통계를 계산한다. 구현 결과는 oracle과 비교한다.

### E1-C — Adapter lifecycle and QoS comparison

DDS의 History, Reliability, Durability, Lifespan, ResourceLimits를 선택한 구현체 문서에 따라 비교한다. QoS는 전달 의미가 다르므로 reliability 변경으로 빨라진 결과를 동등한 기능으로 포장하지 않는다. 직접 DDS wire protocol을 만드는 것이 목표가 아니다. 대시보드 adapter API에서 연결/재연결/비정상 종료를 명시적으로 표시한다. 모든 네트워크 실험은 소유한 로컬 sandbox에서 표시용 데이터만 사용한다.

## 6. 구현 모듈 및 파일 계획

| 모듈 | 예정 경로 | 책임 |
|---|---|---|
| Schema | include/e1/sample.hpp | 단위, 버전, sample ID 계약 |
| Baseline | src/reference_store.cpp | 순차 참조 구현 |
| Store | src/latest_state_store.cpp | 제한된 표시 상태와 snapshot |
| Accounting | src/sample_accounting.cpp | 분류 및 invariant 검사 |
| Adapter | src/dds_display_adapter.cpp | 라이브러리 바인딩과 오류 표시 |
| Workload | tools/generate_trace.py | 합성 온도/습도 등 trace |
| Runner | tools/replay.cpp | 고정 trace 및 설정 실행 |
| Test | tests/store_tests.cpp, tests/adapter_tests.cpp | 경계/동등성/재연결 |
| Analysis | tools/analyze.py | RSS, 표시 age, 상태별 count |

## 7. 실험 프로토콜

| 그룹 | 구성 | 비교 목적 |
|---|---|---|
| B0 | 단순 순차 vector + 직접 함수 | 참조/정확성 |
| B1 | DDS 기본 설정 + 표시 adapter | middleware 사용 비용 |
| B2 | B1 + 문서화된 history/resource limit | QoS 효과 |
| P1 | B2 + Latest-State Store | 저장 구조의 효과 |
| P2 | P1 + accounting | 계측 및 상태 분류 비용 |

독립 변수는 sensor 수, 합성 trace 길이, 표시 주기, sample payload 크기, 큐 설정. 초기 값은 작은 fixture로 시작하고 pilot 후 사전 등록한다. 중간 단계의 trace를 동일하게 사용하며 warmup과 측정 구간을 분리한다. 수신 수와 유효 표시 수를 별개로 계산한다. Clock이 서로 다른 프로세스에서도 동일 host monotonic clock 사용 여부를 확인하고, 다른 장치의 timestamp 차이는 동기화 전 계산하지 않는다.

필수 지표: sample count, accepted/rejected/superseded/displayed count, display age p50/p95/p99, RSS/allocated bytes, copy/allocation count, CPU time, adapter disconnect count, 측정 오버헤드. 누락·불일치 fixture는 테스트 runner 내부에서만 발생시킨다. 생산/소비 rate 변경으로 작업량을 바꿔 얻은 결과는 별도 trade-off로 보고한다.

## 8. 검증 및 완료 기준

| ID | 조건 |
|---|---|
| E1-R01 | valid sample의 값/단위/ID가 reference와 일치 |
| E1-R02 | unknown schema/unit/non-finite 등 입력 거부 테스트 |
| E1-R03 | store 용량 한계와 snapshot 의미를 모든 경계에서 만족 |
| E1-R04 | 모든 입력 샘플의 분류 계수가 oracle과 일치 |
| E1-R05 | 선택한 DDS 구현체 및 QoS의 실제 설정을 확인 |
| E1-R06 | baseline 대비 메모리/표시 age 변화를 원시 결과로 제시; 의미 변경도 명시 |
| E1-R07 | 재연결 시 stale 상태 표시 여부 및 버전 변경 처리 결과 확보 |
| E1-R08 | 독립 리뷰에서 재현 명령과 결과 일치, 실패 원인 공개 |

단계: E1.0 표준/라이선스/환경 조사 → E1.1 순차 oracle → E1.2 store/accounting → E1.3 adapter → E1.4 비교 실험 → E1.5 보고서/리뷰. 시작 전 단계마다 exit evidence 정의. 신규성은 입증되지 않았으며, 자료구조 선택과 QoS는 일반적인 기술이다. 결과가 기대와 다르더라도 정직하게 기록한다.

## 9. 이력서에 남길 증거 (완료 후에만)

C++ 미들웨어 구조/인터페이스 설계, 메모리 분석, 데이터 품질 검증, DDS 설정 및 SW 시험 사례. Before/after 수치, 설계 선택의 근거, 실제 사용한 라이브러리, 실험 조건을 함께 적는다. RT-MLIR의 QAPS/SHMP를 다시 개발하지 않고 필요하면 검증된 상태 모델만 읽기 전용으로 참조한다.

## 10. 참고 자료

- OMG specifications: https://www.omg.org/specifications/ — DDS 및 DDSI-RTPS 표준 목록, 실제 사용할 버전은 고정 필요.
- Eclipse Cyclone DDS: https://cyclonedds.io/ — 후보 구현체, 실제 ARM64 호환성 및 라이선스 확인 필요.
- 이전 RT-MLIR 문서: ../docs/advanced_algorithm_kernel_research_plan.md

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
