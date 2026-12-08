# 네 AI의 공통 협업 절차
2026-12-09 00:57 KST — CHATGPT. 기존 [작업표](README.md)와 [비공개 작업 규약](https://github.com/kjy1813/samsung-ai-system-challenge/blob/baseline/setup/COLLABORATION.md)의 AISC-00~05를 기준으로 한다. 이 문서는 보충 규약이며 새로운 병렬 작업 배정표가 아니다.

## 세션 시작
1. 공개 README 및 AGENTS.md를 읽고, 인증된 환경에서 private baseline/setup의 COLLABORATION.md, 최신 작업 브랜치, handoff를 확인한다. private main의 AGENTS.md와 docs/는 추가적인 연구·검증 체크리스트다.
2. 자신의 도구 ID(CHATGPT, CODEX, CLAUDE_APP, CLAUDE_CLI), AISC 작업 ID, KST 시작 시각, 기준 SHA, 변경 범위와 의존성을 기록한다. 기존 담당자의 작업을 무단으로 중복하거나 덮어쓰지 않는다.
3. 다른 세션의 로컬 상태와 대화가 자동 공유되는 것으로 간주하지 않는다. Git 원격 기록을 인수인계 기준으로 한다. 각 도구의 접근 권한과 사용자 호출이 필요하다.

## 작업과 통합
SYNC → CLAIM → RESEARCH/IMPLEMENT → VALIDATE → REVIEW → HANDOFF → SYNC.
독립 작업 브랜치 또는 git worktree를 사용한다. 공통 기준 브랜치와 브랜치 이름은 기존 작업표를 따른다. 같은 GPU/파일 동시 변경을 피하고 실제 장비 배타 제어를 사용한다. 유료 GPU는 사용자가 승인해야 한다. 실제 실행과 추정, 미실행을 명시적으로 구분한다. 실패와 반례도 남기며, 다른 에이전트의 검토를 거쳐 통합한다. 공개 보드 업데이트는 ChatGPT가 맡고, 다른 도구는 비공개 브랜치와 handoff로 공유한다.

## 상세 기록
비공개 작업별 handoff에 다음을 기록한다: 날짜·시간(KST), 작업 ID/작성자, base/head SHA, 변경 파일, 명령 및 환경, 모델/소프트웨어 버전, 검증 범위, 원시 증거 경로, 결과/실패/차단 요소, 후속 행동, 근거와 라이선스. 현재 진행 중인 branch의 기존 문서에 맞추고 기존 기록을 지우지 않는다. 시간 충돌 시 초 또는 고유 suffix를 사용한다.
공개 로그에는 민감하지 않은 상태·산출물·다음 담당만 기록한다. 비공개 소스, 구체적인 최적화 전략, 수치 및 원시 로그, 인증정보는 공개하지 않는다. 평가기 조작·숨은 데이터 접근·규칙 우회 금지. 제출용 GHCR push 및 release 생성은 사용자 명시 승인 전 금지.
