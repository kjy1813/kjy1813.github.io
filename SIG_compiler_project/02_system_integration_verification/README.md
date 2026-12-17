# E2 — Industrial System Integration & Verification Framework
**민간 제조 설비의 이기종 인터페이스 통합 및 요구사항 기반 검증 자동화**
**Status:** PLANNED | **Parent:** RT-MLIR | **작성 기준:** 2026-12-17 KST

## 1. 목적 및 직무 연결

시스템 SW 직무에서 구현 코드 외에 요구사항 추적, 인터페이스 정의, 장비 모의, 단위/통합시험, 회귀 테스트, 문제 재현, 설계·시험 문서 작성이 중요하다. E2는 민간 제조용 가상 품질 검사 스테이션의 **비작동(read-only) 데이터 통합**을 대상으로 이를 증명한다.

시나리오: 가상의 온도계, 검사 카메라 결과 파일, 생산 수량 카운터, 설비 상태 로그를 집계하여 오프라인 품질 대시보드와 검증 보고서를 생성한다. 실제 설비를 제어하지 않으며 로봇이나 무기, 군사 지상체계의 명령 및 센서 융합 기능을 구현하지 않는다.

E1이 데이터 전달 및 상태 보관을 다루는 것과 달리 E2는 **요구사항-인터페이스-테스트-증거의 일치**와 변경 영향 분석을 연구한다. 실시간 성능 최적화보다 검증의 정확성, 재현성, 검토 가능성을 우선한다.

## 2. 문제 정의

| ID | 관찰 가능한 후보 문제 | 실험 질문 |
|---|---|---|
| P1 | 여러 장비 fixture의 필드/단위/버전 불일치 | 정규화 계약이 오류의 발견 시점을 앞당기는가? |
| P2 | 요구사항은 수정됐는데 연관 테스트가 갱신되지 않음 | traceability graph가 누락을 발견하는가? |
| P3 | 수작업 경계 사례가 부족 | schema 기반 test generation이 알려진 결함을 더 잘 찾는가? |
| P4 | 실패 기록의 환경/입력 정보가 누락 | 결과 bundle을 독립적으로 재실행할 수 있는가? |

회사 내부에 위 문제가 실제 존재한다는 주장이 아니다. 공개된 일반 검증 방법론을 바탕으로 정의한 연구 가설이며, synthetic defects로 비교한다.

## 3. 구성

    Offline fixtures (JSON/CSV/mock quality results)
      -> Input adapters -> Canonical schema -> validation -> dashboard report

    Requirements (SRS) + Interface contracts (ICD)
      -> Traceability graph -> Test plan / generated test cases
      -> Local deterministic simulator -> implementation under test
      -> oracle / test result -> evidence report / change review

장비 simulator는 고정 seed에 따라 파일 또는 in-process fixture를 공급한다. 실제 산업 네트워크에는 연결하지 않는다. SIL과 mock-based integration을 구분하고, 추가 실제 하드웨어는 별도 승인 이전에는 대상이 아니다.

## 4. 문서 체계

- SRS: requirement ID, rationale, measurable acceptance, source, scope, revision.
- ICD: message/record schema, unit, type, allowed values, missing value policy, version compatibility.
- SDD: 모듈 책임, 예외, 자료구조, 설계 판단과 대안.
- STD: test ID, linked requirement, input fixture, expected output, preconditions, oracle, execution result.
- Verification report: 통과/실패/차단/미실행, 실패 재현 command, fixture hash, implementation SHA, 검토자 기록.
- 각 요구사항은 최소 하나의 검증 방법에 연결한다. 테스트가 있다는 것과 실제 통과했다는 것을 구분한다.

## 5. 핵심 자체 개발 알고리즘 후보

### E2-A — Contract Graph and Change Impact Analysis

노드는 requirement, interface field, module, test, evidence로 구성하고 관계에는 verifies/implements/depends_on/version_of 등을 명시한다. 변경된 schema 또는 requirement에서 그래프를 탐색해 영향을 받는 테스트와 문서를 제시한다.

입력: versioned SRS/ICD, 수동 검토한 mapping, 변경된 ID 목록.
출력: impacted nodes, missing links, orphan requirements, stale evidence, report.
규칙: 안정적 고유 ID, 존재하지 않는 endpoint 거부, 순환 의존성은 보고하고 탐색 방문 집합으로 중복 방지. 기본 탐색 BFS/DFS O(V+E). Incremental cache는 작은 baseline에서 병목이 확인될 때만 추가한다.

검증: 손으로 작성한 소규모 그래프 oracle과 전체 재검증 결과를 대조한다. 연결 자체가 누락되면 impact analysis가 놓칠 수 있다는 한계를 표시한다. 자동 결과는 담당자 리뷰 보조이지 테스트 생략의 단독 근거가 아니다.

### E2-B — Schema-Based Boundary Fixture Generator

민간 검사 결과 스키마의 허용값과 금지값을 대상으로 deterministic boundary fixtures를 생성한다.

- 필수 필드 누락, 잘못된 단위, enum 미지원 값, NaN/Inf, lower/upper bound 직전/직후.
- 서로 다른 지원 버전과 nullable 필드; 정상 최소/최대 크기 입력.
- 기본 one-factor-at-a-time test와 작은 pairwise coverage 비교; 조합 수에 상한을 둔다.
- 각 fixture의 expected verdict는 독립 명세에서 작성한 oracle이 산출하며 검증 대상 코드를 재사용하지 않는다.
- Known defects는 로컬 toy parser 또는 mock adapter에 의도적으로 넣은 unit/contract 결함으로 제한한다. 외부 시스템 탐색이나 보안 취약점 악용 도구를 만들지 않는다.

### E2-C — Evidence Bundle Validator

실험 ID, fixture hash, schema version, source/build hash, result, test tool version을 검증한다. 검증 결과가 다른 source/schema의 증거를 참조하지 않도록 체크한다. 기존 RT-MLIR manifest의 파일 무결성 검사에서 아이디어를 재사용하되, 실행 ABI loader를 다시 구현하지 않는다.

## 6. 예상 코드 및 데이터 구조

| 경로 | 역할 |
|---|---|
| specs/requirements.yaml | 요구사항 ID 및 revision |
| specs/interface.schema.json | canonical record 계약 |
| specs/traceability.yaml | 명시적 관계 |
| src/contract_graph.cpp | 그래프 검증/변경 영향 분석 |
| src/record_validator.cpp | 필드·단위·버전 검사 |
| src/adapters/ | 파일/fixture adapter |
| tools/generate_fixtures.py | deterministic test cases |
| tools/verify_bundle.py | evidence 검증 |
| tests/ | unit/contract/integration cases |
| fixtures/ | 공개 가능 합성 자료 |
| reports/ | SRS/ICD/SDD/STD 및 결과 |

## 7. 비교 실험

B0: 수동 체크리스트 및 고정 fixtures.
B1: schema validator + 기존 고정 fixtures.
P1: B1 + 자동 boundary fixtures.
P2: P1 + traceability graph/change impact.
P3: P2 + evidence bundle validation.

동일한 알려진 toy defect 목록에 대해 검출 수/미검출 수, false reject, 테스트 준비 작업량, test execution count/time, requirement coverage, trace link completeness, change impact recall/precision, 재현 성공 여부를 비교한다. Defect set 및 expected results는 구현 튜닝 전에 고정하고, 일부 cases는 독립 holdout으로 남긴다.

Mutation testing은 단위 변환, version comparison, enum 검사 등의 로컬 toy logic에 적용할 수 있다. Mutation score를 실제 오류 발견율로 일반화하지 않는다. 요구사항 coverage와 source line/branch coverage는 별도로 보고하며 높은 coverage가 완전한 검증을 뜻하지 않는다.

## 8. 단계별 Gate

| Gate | 완료 기준 |
|---|---|
| E2.0 | 데이터 계약, scope, known defect set, oracle 동결 |
| E2.1 | 순차 참조 validator와 adapters의 정상/경계 테스트 |
| E2.2 | graph schema 및 영향을 받는 ID 탐색 결과 oracle 일치 |
| E2.3 | fixture generator의 seed 재현, expected verdict 독립 검증 |
| E2.4 | baseline/제안군 동일 defect set 비교 및 누락 분석 |
| E2.5 | 요구사항-설계-테스트-결과 추적 가능, evidence 재현 및 독립 리뷰 |

수치 target은 pilot 이후 고정한다. 기본 필수: fixture hash와 oracle 동일, 미실행을 PASS로 세지 않기, 입력 오류가 정상 수치로 변환되지 않기, 그래프 orphan/invalid link 식별, 결과 bundle stale 여부 검출. 자동 선택만으로 테스트를 생략하지 않는다.

## 9. 포트폴리오

완료 후 C++/Python 시스템 통합, 요구사항 추적성, ICD/SRS/SDD/STD 작성, 자동 경계 테스트, defect reproduction/triage, CI 및 재현성 검증을 증거로 삼는다. 민간 설비 모의 테스트를 실물 HIL·군사 체계 통합·인증 경험으로 바꾸어 표현하지 않는다.

## 10. 참고 자료

- NASA Software Engineering Handbook verification planning: https://swehb.nasa.gov/spaces/7150/pages/16450576/SWE-028%2B-%2BVerification%2BPlanning — 검증 계획/추적성 방법론 참고용; 본 프로젝트에 NASA 규정 준수 주장을 하지 않는다.
- FMI: https://fmi-standard.org/ — 향후 민간 공정의 offline co-simulation이 실제 필요할 때만 검토; 초기 구현은 synthetic file fixture.
- JSON Schema: https://json-schema.org/ — 지원 draft와 validator version을 고정.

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
