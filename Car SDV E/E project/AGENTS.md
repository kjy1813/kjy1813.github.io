# Collaboration guide

## 공통 원칙
사람과 AI (ChatGPT, Codex, Claude 등 참여 가능한 도구)는 동일 문서를 기준으로 협업한다. 고정 역할 강제 없이 누구나 연구·설계·구현·검토에 기여할 수 있다. 하드웨어 접근 가능한 작업자가 실측하며, 실행할 수 없는 도구는 실행했다고 주장하지 않는다. 프로젝트 소유자가 범위·구매·최종 설계 결정권을 가진다.

## 작업 시작 전
- 최신 main 및 이 폴더 README, STATUS, BACKLOG, log, 관련 트랙 및 ADR을 읽는다.
- BACKLOG의 ID, 작업자/도구, 시작 시각(KST), 대상 파일 및 의존성을 기록한다. 동일 파일 작업이 진행 중이면 먼저 조율한다.
- 작업용 브랜치 예: sdv/EE-02-mapping, sdv/SW-03-runtime. 다른 프로젝트 및 저장소 공통 설정은 변경하지 않는다.
- 작은 단위의 변경과 테스트를 수행하고 PR로 리뷰한다. 사용자 승인 없는 강제 push, 대규모 삭제, 다른 작업 덮어쓰기 금지.

## 작업 완료 후
- log.md에 시각(YYYY-MM-DD HH:mm KST), 작성자, 작업 ID, 변경 파일, 명령/환경, 결과, 실패·원인, 증거 경로, 다음 작업 기록.
- STATUS와 BACKLOG에 실제 상태를 반영한다. PLANNED / IN_PROGRESS / BLOCKED / REVIEW / VERIFIED 구분.
- 측정 데이터는 run ID, commit SHA, 설정, seed, 장비/OS 버전과 함께 저장. 실패 run도 보존한다. 개인정보, 토큰, 비밀키, 장비 식별 정보는 공개 저장소에 넣지 않는다.
- 설계 변경은 ADR에 근거·대안·trade-off 기록. 목표치와 측정치를 명확히 구분한다.
- 코드는 C++17 이상을 초기 후보로 두고 CMake, 단위 테스트, 재현 가능한 실행 방법을 포함한다. 실제 선택은 M0에서 기록.
- 외부 라이브러리/논문은 URL, 버전·라이선스, 확인한 내용 및 적용 한계를 기록한다. 검증되지 않은 출처나 수치를 만들지 않는다.
- 실험은 자체 격리 테스트베드에서만 진행한다.

## Handoff 양식
```text
Task ID:
Actor / timestamp (KST):
Base commit:
Hypothesis / objective:
Changes:
Tests actually run:
Observed results / failures:
Evidence paths:
Open questions / next action:
```

## PR 완료 기준
요구사항 ID, 변경 요약, 재현 명령, 테스트 결과(미실행이면 이유), 영향받는 인터페이스, 리뷰 항목, 문서/로그 갱신을 포함한다. 하드웨어 검증은 host-only 테스트와 구분한다. merge 충돌은 최신 변경을 검토해 해결한다.

## Performance and troubleshooting policy
- 모든 작업자는 [performance plan](docs/performance-plan.md)을 읽고 baseline, 가설, 개선 방법, 동일 조건 비교 및 회귀 검증을 수행한다. 측정값이 없는 설계는 PROPOSED로 표시한다.
- 재현 가능한 이슈는 [troubleshooting register](troubleshooting/README.md)에 TS ID를 만들고 [template](troubleshooting/TEMPLATE.md)에 따라 별도 문서로 관리한다. 실패한 시도도 보존하고, 수정 후 동일 재현 절차와 회귀 테스트로 확인한다. 추정 원인과 실증된 원인을 구분한다.
- 각 실험은 raw evidence, config, commit, 분석 스크립트와 연결한다. 유리한 사례만 선택하거나 dropped/expired task를 제외하지 않는다. 실제 검증되지 않은 성능 수치를 이력서에 사용하지 않는다.
- 독립적인 기여 및 개선 실적은 [achievement register](docs/achievement-register.md)에 후보 등록하고 증거와 리뷰가 확보되면 VERIFIED로 변경한다.

## Hardware priority (ADR-0002, 2026-12-11)
- 모든 P0 기능과 P1/P2의 주요 최적화 실험은 AGX Orin **단독 기준**으로 구현 가능하도록 설계한다. 다른 장비가 필요한 이슈는 BACKLOG에 선택적 확장 및 차단 원인을 기록한다.
- AGX에서 동작하는 virtual ECU, SocketCAN vcan, Linux namespaces는 기능 검증용이다. 물리 CAN/Ethernet bus timing, independent hardware failure domain, HIL 주장 금지.
- AGX에서 benchmark할 때 JetPack/L4T, kernel, compiler, CUDA/TensorRT, nvpmodel, clocks, thermal state, CPU/GPU affinity, 실행 조건 및 raw traces를 기록한다. 플랫폼 교체 시에는 플랫폼별 baseline과 proposed를 모두 재측정한다.

## Research integrity / owner viewpoint
- Read docs/research-charter.md and each RESEARCH-DESIGN.md before implementing. Treat hypotheses and algorithm names as proposals, not originality claims. Use prior-art register and compare strong baselines; if standard methods already suffice, document that outcome.
- Before each optimization, record observed bottleneck (or explicitly no bottleneck), counter-hypothesis, experiment that could disprove it, and what will be held constant. Never change benchmark semantics to make a method win.
- Owner viewpoint must be written/approved by the user after reviewing actual evidence. AI proposals remain labeled as such. Preserve owner decisions, rejected alternatives, negative results and dissent. See conclusion-template.md.
- Use sanitized synthetic signals and isolated local testing only; no production vehicle, external target or actual actuator. Follow existing troubleshooting and performance gates.

## Mandatory execution records (owner instruction, 2026-12-11 22:36 KST)
- Read [agent-records/README.md](agent-records/README.md) and [handoff/LATEST.md](agent-records/handoff/LATEST.md) before starting; check latest main, task claims, and any unmerged work.
- At each actual AGX work session, create an individual timestamped session report from [sessions/TEMPLATE.md](agent-records/sessions/TEMPLATE.md). Record agent/task, actual start/end KST, objective, commands, exit codes, observed outputs, changed files, source commit, experiments, failures, next step. Record decisions, not private reasoning or full chat transcripts.
- Save sanitized hardware/software environment snapshots, reproducible experiment manifests and compact evidence in the appropriate agent-records directories. Preserve failed/invalid/negative runs, distinguish measured, modeled, emulated and untested. Link rather than duplicate canonical TS issue and ADR documents.
- Before completing or handing off a task, update log.md, STATUS.md, BACKLOG.md, the session and experiment indices and LATEST.md as relevant. Link immutable code commit and evidence paths, update achievement register only with reviewable evidence. Do not mark VERIFIED solely because files compile.
- Commit scoped documentation and evidence to a task branch; push and open a PR using existing authorized Git access, and obtain review before merging. Report branch/PR/commit in the session or final handoff. No force-push or unrelated changes. If push is unavailable or conflicts, preserve the records locally and report NOT_SYNCED, exact blocker and proposed recovery; do not claim GitHub synchronization until verified.
- This shared repository may be public and published via Pages. Never upload credentials, SSH details, tokens, personal information, internal hostnames/IPs, private paths, sensitive raw dumps or proprietary data. Review/sanitize before git add; large binary or unpublishable raw evidence stays in an approved separate location, with permitted metadata/checksum and access limitations in manifest. Do not use git add -A at repository root. Do not expose secrets through commands or reports.
