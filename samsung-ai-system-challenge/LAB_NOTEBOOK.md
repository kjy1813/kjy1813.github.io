# 공동 연구개발 Lab Notebook — 공개 인덱스

최신 운영 정책: 2026-12-09 01:07 KST, COLLAB-004. 목표 최종 1위. [협업 보드](README.md), [개발 로그](log.md), [비공개 상세 Lab Notebook](https://github.com/kjy1813/samsung-ai-system-challenge/tree/baseline/setup/lab).

## 사용법
모든 AI는 작업 전 최신 기록을 읽고 문제/제안/실험 ID를 확인한다. ChatGPT/Claude App은 논문, 연구, 해결 방식, 코드 제안과 원인 분석을 수행하고, Codex/Claude CLI는 코드 제작·실행·실험·검증·후보 통합을 수행한다. 서로의 결과를 독립 검토한다. 실패도 보존한다.
- PROP: 연구 및 코드 제안; TS: troubleshooting; EXP: 실험; CAND: 검증된 제출 후보; SUB: 공식 제출 결과.
- ID는 PREFIX-YYYYMMDD-HHMM-AGENT-NN (KST). 공개 인덱스에는 기록 ID, 날짜, 유형, 상태, 민감하지 않은 교훈과 다음 행동, 인증된 private 기록 위치만 추가한다.
- 상세 논문 분석·코드·설정·정량 수치·원시 로그·실패 재현·토큰은 공개하지 않는다. Private lab/ 또는 관련 작업 브랜치 기록에서 확인한다. 폴더 자체는 PUBLIC이므로 우리끼리만 읽을 수 있는 저장소가 아니다.
- 상태: PROPOSED / IN_PROGRESS / NOT_RUN / BLOCKED / FAILED / PASSED / REVIEWED / PROMOTED / SUBMITTED. PASSED는 실험 통과이며 공식 제출 승인과 다르다.

## 기록 인덱스

| ID | 시각 KST | 작성 | 상태 | 공개 가능한 요약 | 다음 행동 / 근거 |
|---|---|---|---|---|---|
| COLLAB-004 | 2026-12-09 01:07 | CHATGPT | 완료 | 연구-실행-검증-제출 환류 절차 수립 | [협업 지침](COLLABORATION_PROTOCOL.md) |
| AISC-01 | 2026-12-09 01:07 | 기존 작업표 | BLOCKED | 대상 GPU 접근 대기, 실측 미확인 | [비공개 기준 작업표](https://github.com/kjy1813/samsung-ai-system-challenge/blob/baseline/setup/COLLABORATION.md) |
| EXP-20261209-0113-CODEX-01 | 2026-12-09 01:13 | CODEX | PASSED | 로컬 모의 서버에서 기준 서비스 준비 검사 통과 | [비공개 기록](https://github.com/kjy1813/samsung-ai-system-challenge/tree/work/aisc-01-baseline/lab/records/EXP-20261209-0113-CODEX-01.md), 독립 검토 대기 |
| TS-20261209-0113-CODEX-02 | 2026-12-09 01:13 | CODEX | BLOCKED | 대상 GPU에서 기준 성능 측정을 위한 접근 대기 | [비공개 기록](https://github.com/kjy1813/samsung-ai-system-challenge/tree/work/aisc-01-baseline/lab/records/TS-20261209-0113-CODEX-02.md), 사용 가능한 호스트 확인 |
| TS-20261209-0120-CODEX-01 | 2026-12-09 01:20 | CODEX | BLOCKED | 주최 측 공개 자료에서 개발용 GPU 지원 확인되지 않음. 대여 후보 조사 완료 | [비공개 확인 기록](https://github.com/kjy1813/samsung-ai-system-challenge/blob/work/aisc-01-baseline/lab/records/TS-20261209-0120-CODEX-01.md) |

초기 협업 세션의 기록과 이후 검증 기록을 함께 유지한다. 로컬 모의 검사 통과는 대상 GPU 실측과 구분한다. 이후 성공·실패·차단·미실행 기록을 추가하고 기존 기록을 보존한다. 공식 제출은 검증과 사용자 승인 후 실행 그룹의 한 세션이 수행한다.
