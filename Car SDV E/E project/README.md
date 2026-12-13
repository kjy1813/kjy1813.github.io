# Car SDV E/E project — ZonalSDV

> 2026-12-11 KST | v0.2 | Planning / M0 | 2027년 상반기 공채 대비 개인 엔지니어링 프로젝트

## 목표
실험용 차량 테스트베드 하나를 구축하고 서로 다른 두 연구 문제를 해결한다. 현대자동차 SDV 플랫폼·통합검증·차량 SW/HW 아키텍처, 현대모비스 자율주행 통합제어기·SW 프레임워크·BCU 등 학사 신입 직무를 목표로 한다. 기업의 실제 내부 설계나 양산 인증을 재현한다고 주장하지 않는다.

| Track | 독립 연구 기여 | 대표 산출물 |
|---|---|---|
| P1 E/E Architecture | 제약조건 기반 ECU 기능 배치 및 Zonal topology 최적화 | E/E 사양, mapping optimizer, 통신·장애 영향 비교 |
| P2 SDV Integration | Mixed-criticality 서비스 실행 최적화 및 자동 통합검증 | 서비스 프레임워크, runtime, 성능 및 검증 보고서 |
| Common | 공통 AP/MCU/가상 ECU·실험망·계측 환경 | 인터페이스, reproducible baseline |

```mermaid
flowchart TD
  C[Core testbed: AGX Orin only; virtual ECUs]
  C --> E[P1: E/E architecture and mapping]
  C --> S[P2: SDV service runtime and validation]
  E --> R1[Architecture trade-off report]
  S --> R2[Runtime and regression report]
  E -->|Versioned topology and interfaces| S
```

## 읽는 순서
1. [AGENTS.md](AGENTS.md): 사람 및 AI 협업 규칙
2. [STATUS.md](STATUS.md): 현재 진행 상황과 다음 작업
3. [ROADMAP.md](ROADMAP.md): 14주 계획 및 완료 기준
4. [Common platform](common-platform/README.md): 장비, 인터페이스, 환경
5. [P1 E/E architecture](ee-architecture/README.md)
6. [P2 SDV integration](sdv-integration/README.md)
7. [Requirements](docs/requirements.md), [Validation plan](docs/validation-plan.md)
8. [Safety plan](docs/safety-plan.md), [References](docs/references.md), [Career mapping](docs/career-mapping.md)
9. [Backlog](BACKLOG.md), [log.md](log.md), [ADR](docs/adr/0001-shared-testbed.md)

## 성공 기준
각 트랙에서 가설 → baseline → 개선 설계 → 통제된 반복 실험 → 한계 분석 → 재현 가능한 코드·데이터를 확보한다. 미리 정한 KPI는 목표이며 실측 결과가 아니다. 같은 산출물을 두 프로젝트의 독립 실적으로 중복 계산하지 않는다.

## 범위 제한
격리된 저전압 벤치 및 가상 차량만 사용. 실제 차량·공용 네트워크·실차 액추에이터 연결 금지. AUTOSAR-like 계층은 인증 구현체가 아니며 ISO 26262 방법론 참고는 인증/ASIL 충족 주장이 아니다. QNX, Automotive Ethernet PHY, 완전한 OTA 및 복수 middleware 비교는 필수 범위에서 제외한다.

현재는 초기 구현 단계다. 승인된 CP-02 방향을 반영한 기존 C++17 R-01 release/accounting core를 재사용 중이며, PR #3에서 검토 중이다. 기존 26개 회귀 체크와 추가 contract-negative tests는 CMake/CTest에서 통과했다. PR #5의 별도 `sdv/SW-03-runtime` 브랜치에는 bounded worker/service runtime과 signal validation이 있으며, lifecycle/restart, duplicate identity, per-job terminal outcomes, source/frame/validity checks가 추가됐다. 최신 local CMake/CTest 9/9가 통과했지만 PR #5는 아직 리뷰 중이다. AGX의 첫 4-arm synthetic CPU run은 200/200 jobs가 1 ms deadline을 놓쳤고 worker count 기록도 없어 multi-worker 실행을 입증하지 못한다. 이는 calibrated application baseline이나 성능 개선 근거가 아니다. EE-02 v0.1 mapping feasibility validator는 별도 branch의 owner-approved `common-platform/` source location에 있으며 AI-proposed model이다. 상세한 상태와 한계는 [STATUS](STATUS.md) 및 [run evidence](agent-records/experiments/README.md)를 참조한다.

## Performance-first completion policy (2026-12-11)
각 프로젝트는 적어도 하나의 주요 성능 병목을 실측하여 원인을 규명하고, 신뢰할 수 있는 baseline 대비 실질적 개선을 독립적으로 검증하는 것을 목표로 한다. 구현 완료만으로 최적화 성공을 주장하지 않는다. [Performance plan](docs/performance-plan.md), [Troubleshooting register](troubleshooting/README.md), [Achievement register](docs/achievement-register.md)를 반드시 유지한다. 목표 미달 또는 회귀가 있으면 원인과 결과를 남기며, 수치 달성을 위해 workload나 baseline을 임의로 변경하지 않는다.

## 하드웨어 실행 전략 — AGX Orin First (ADR-0002)
- **필수 개발·실측 플랫폼: Jetson AGX Orin 1대.** P1의 가상 ECU/논리적 토폴로지 및 최적화, P2의 서비스·런타임·제어/AI 부하 경합, 재현 가능한 벤치마크는 AGX 단독으로 우선 완성한다.
- **선택적 확장:** (1) MCU+RTOS/CAN, (2) Orin Nano를 물리적 Zone Gateway로 추가, (3) PC/기타 장비를 시뮬레이션 및 CI에 추가. 모두 핵심 실적 검증 뒤 필요성과 장비 준비 상태를 판단한다. 확장 미진행도 프로젝트 실패가 아니다.
- AGX 단독의 Virtual ECU·vcan·network namespace 결과는 **논리/소프트웨어 시뮬레이션**이다. 실제 다중 노드, 물리 CAN/이더넷 간 지연·고장 격리·HIL 실적으로 표시하지 않는다.
- 장비를 바꿀 때 개선 전·후를 **해당 장비에서 각각 측정**하고 플랫폼 간 절대 성능 차이를 알고리즘 개선으로 계산하지 않는다.
- 자세한 단계별 아키텍처 및 기준: [Common platform](common-platform/README.md), [ADR-0002](docs/adr/0002-agx-orin-first.md).

## Research-driven detailed design v0.2
**Thesis (working hypothesis, not a result):** SDV centralization should be justified by measured communication cost, timing robustness and availability, not by the number of consolidated ECUs. P1 optimizes spatial allocation, P2 optimizes temporal resource use; both use the same AGX-first testbed. Avoid forcing an expected conclusion.
- [Research charter and owner decision journal](docs/research-charter.md)
- [P1 detailed algorithm and experiments](ee-architecture/RESEARCH-DESIGN.md)
- [P2 detailed algorithm and experiments](sdv-integration/RESEARCH-DESIGN.md)
- [Common system and implementation specification](common-platform/SYSTEM-DESIGN.md)
- [CP-02 workload, signal and clock contract](common-platform/CP-02-CONTRACT-PROPOSAL.md) (initial directions owner-approved; configurable experiment values remain unmeasured)
- [Experiment protocol and cross-track study](docs/experiment-matrix.md)
- [14-week implementation work packages](docs/implementation-plan.md)
- [Prior art and differentiation](docs/prior-art.md)
- [Evidence-based report / conclusion template](docs/conclusion-template.md)
- [ADR-0003](docs/adr/0003-research-first.md)
Technical hypotheses and scientific novelty remain unverified. Approved CP-02 contract directions may guide R-01 implementation; synthetic values and performance conclusions still require experiment configuration and evidence.

## AGX Orin execution records and agent handoff
[agent-records/README.md](agent-records/README.md) is the entry point for actual development sessions, environment snapshots, experiment evidence, analysis and handoff. All agents must record work performed, including failures and blocked tasks, before ending a session. Keep issue diagnoses in [troubleshooting/](troubleshooting/README.md), design decisions in docs/adr/, verified claims in docs/achievement-register.md, and a short chronological pointer in log.md. Initial clock diagnostics, a single-thread CPU baseline and a multi-worker synthetic runtime diagnostic are recorded; no calibrated application-level runtime result or performance improvement claim exists.
