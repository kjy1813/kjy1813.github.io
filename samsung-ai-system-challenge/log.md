# 공개 개발 로그 (KST, append only)

## 2026-12-09 00:54 KST — CHATGPT — INIT-001
- 사용자 요청에 따라 현재 대화, PC Codex, Claude Code 앱, Claude Code CLI의 협업 체계를 설계했다.
- 이 공개 저장소와 비공개 대회 저장소의 접근 상태를 확인했고, 비공개 main에 공통 규약, 상태 문서, 연구·검증 체크리스트 및 초기 인수인계를 추가했다.
- 제출 workflow는 읽기만 했다. 이 세션에서는 코드 실행, GPU 실측, 패키지 업로드, 공식 제출을 하지 않았다.

## 2026-12-09 00:57 KST — CHATGPT — INIT-002
- 협업 문서 작성 중 기존 공개 보드와 비공개 baseline/setup의 AISC-00~05 협업 계획을 발견했다. 기존 문서와 작업 배정을 보존한다.
- 기준: CODEX AISC-01, CLAUDE_APP AISC-02, CLAUDE_CLI AISC-03, CHATGPT AISC-04, 사용자 승인 AISC-05. 비공개 main의 추가 체크리스트는 작업 중복 없이 참고용으로 사용한다.
- [공통 보충 규약](COLLABORATION_PROTOCOL.md)과 [공개용 인수인계 양식](HANDOFF_TEMPLATE.md)을 추가했다.
- 다음: 세 PC 도구의 접근 확인과 작업별 인수인계 확인. 상세 진행 내용은 비공개 baseline/setup 및 각 작업 브랜치가 기준이다.

## 2026-12-09 01:03 KST — CHATGPT — COLLAB-003
- 사용자 결정에 따라 AI별 고정 역할을 폐지했다. 모든 AI가 가능한 가장 가치 있는 업무를 수행하고 기존 작업 ID는 유지한다.
- 공식 제출은 사용자 승인 후 CODEX 또는 CLAUDE_CLI 중 한 세션으로 제한했다. 나머지 AI는 후보 준비, 검증 및 제안에 참여한다.
- 공개 협업 규약 및 private main/baseline/setup 문서를 일치시켰다. 공식 제출 및 GPU 실험은 수행하지 않았다. 이전 고정 배정 기록은 역사적 기록이며 현재 규칙이 아니다.

## 2026-12-09 01:07 KST — CHATGPT — COLLAB-004
- 사용자 결정: ChatGPT/Claude App은 성능 개선 연구와 코드 제안, Codex/Claude CLI는 실제 출전용 코드 제작·실험·제출에 집중한다. 이전 COLLAB-003 운영 원칙 대체.
- 이 폴더에 Lab Notebook 인덱스를 두고 성공·실패·차단 사례를 모두 연결한다. Public 저장소이므로 세부 기술과 원시 증거는 private lab/ 및 작업 브랜치에 기록한다.
- 검증된 후보만 승인된 통합 브랜치로 승격하고 사용자 승인 후 지정된 실행 세션 하나가 공식 제출한다. 결과는 다시 연구 그룹에 환류한다.
- 협업 문서만 변경. 이 세션에서 GPU 실험·코드 제작·공식 제출은 수행하지 않았다.
