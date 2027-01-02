# SDV 구조 연구계획: 결정 경계와 시간 유효영역

상태: **PROPOSED / 사용자 검토 전 / 신규 스케줄러 미구현**. 기존 PCAS, EDF, fixed-guard, release-EDF, cost-slack과 원래 실험은 독립 baseline이다. 이 문서의 보증은 명시한 가정 아래의 연구 명제일 뿐 AGX의 WCET·안전성·실시간 보증이 아니다.

## 1. 관측된 병목과 아직 모르는 것

DEV02 최적화 PCAS는 16/16회 참조 경로 latch, cache hit 0회였다. 합계 2,399 overrun과 14 jitter만으로는 어느 것이 최초였는지 알 수 없다. [DEV02 결과](PCAS-DEV02-RESULT-20270101.md).

별도로 사전등록한 계측 재현 네 조건에서는 최초 기록 latch가 모두 handler wall overrun이었다. low의 첫 항목은 `a:37`, 250,723 ns 대 설정 250,000 ns이고 나머지 세 조건은 `a:0`, 초과 682,969/661,657/1,006,907 ns였다. observer를 삽입한 **새 실행**이므로 역사적 16회의 최초 원인을 증명하지 않는다. wall 시간에는 선점과 스케줄링이 들어간다. 대표 네 실행의 incremental/reference query 수는 low 112/128, 나머지 각각 1/239였고, worker release부터 latch까지 232.294/11.073/11.044/11.386 ms였다. 시작 guard가 포함되어 최적화만의 유효시간이 아니다.

논리 시계 fixture에서 TTL 경과한 matching request는 forecast 제거와 cache 무효화를 발생시켰으나 latch는 하지 않았다. 이후 mismatch는 거절·latch·cache clear를 발생시켰고 stop/start 뒤에도 reference 경로가 유지됐다. 테스트 전용 내부 재초기화 후 incremental query가 다시 가능했으나 일반 public live recovery나 안전성을 입증하지 않는다. 동시 worker, blocking, freshness·모든 TTL 단계와 누락 forecast는 추가 검증이 필요하다. [현재 예외 계약](PCAS-ACCELERATION-EXCEPTIONS-20261231.md).

R19 normal-PCAS 56,160 결정 중 52,023은 EDF fast path, 4,132는 forced defer, 5는 fallback이었고 baseline simulation 완료는 2회였다. 두 기록에서 선택 baseline의 `cost+guard`가 deadline 잔여 slack보다 각각 1,249,313 ns, 690,846 ns 커 baseline-safe가 거짓이었다. 당시 전체 queue와 forecast state는 남지 않아 threat의 기여나 지연의 최초 원인을 복원할 수 없다. 별도 동일 설정 재현 두 번에서는 simulation이 없었으며 과거 상태 재현이 아니다. [R19 공개 결과](PCAS-R19-REVISED-RESULT-20261231.md).

새 순서 계측의 식별자는 `PCAS-ORDERED-SUCCESSOR-20270101`, 별도 재계산 감사는 `CONTROLLED-ORDERED-INDEPENDENT-AUDIT-20270101`이다. 원시 기록은 비공개이며 감사는 선택된 수치를 원시 파일에서 재계산했지만 실험·시험을 다시 실행하거나 모든 artifact를 검증하지 않았다. 비공개 자료에 접근할 수 없는 검토자는 세부 재현 근거를 직접 확인할 수 없다. 관측기의 clock 읽기와 기록이 실행을 교란할 수 있고 observer off도 원본 V8 바이너리가 아닌 수정된 빌드다.

## 2. 공통 기준과 우선순위

아래 E/C/F/D는 현재 증거, 검증 가능성, 구현 가능성, 독창성 검증 가능성을 각각 0–2로 평가한 **제안 점수**다. 기존 EDF·fixed-guard·PCAS, 단순 고정 임계치·TTL과 비교하고 미리 정한 동일 입력·벽 예산·CPU/메모리·최종 유효 결과 기준을 적용한다.

| 후보 | E/C/F/D | 판단 |
|---|---|---|
| A Decision Boundary Scheduling | 2/1/1/1 | 1순위: 불필요한 정밀 계산을 경계 근처로 제한 |
| B Temporal Validity Region | 2/1/1/1 | 2순위: 재사용 안전영역을 명시적으로 검증 |
| C Exception-Recoverable Scheduling | 2/0/1/1 | 후순위: 원인 범위와 안전 복구 미증명 |
| D 온라인 robust budget admission | 1/1/1/1 | 경계 계산과 다른 독립 대안; 기존 timeout과 비교 |
| E 관측가능성 우선 fault-containment | 1/1/1/1 | 분리된 failure domain과 격리 상태를 먼저 설계 |
| F 오프라인 유한 policy automaton | 1/1/0/1 | 상태 기계 컴파일; 상태 폭발 및 예외 fallback 위험 |

## 3. 1순위 A: Decision Boundary Scheduling

**가설.** 기존 fast path가 이미 빈번하므로 매번 더 복잡한 예측을 추가하지 않는다. 현재 행동의 선택 조건을 보수적인 경계식으로 표현하고 경계가 불확실할 때만 기존 full PCAS 평가를 수행한다. `g_a(x)`는 후보 a와 baseline 간 선택 margin이고, `g_a`가 음/양 어느 쪽인지 구간으로 증명되지 않으면 불확실하다. 동률·정수 overflow·queue 순서·TTL·예측 불확실성 및 실제 정책 tie-break가 조건에 포함되어야 한다.

```text
observe(queue, releases, ttl, forecast, version)
if any_required_input_unknown: return reference_policy()
intervals = conservative_action_margins(state)
if exactly_one_action_is_certified_with_existing_ties: return that_action
if budget_for_reference_and_return_is_reserved: return reference_policy()
return declared_safe_fallback_or_explicit_no_guarantee
```

**안전 조건.** 동일 input state에서 기존 reference 행동과 결과가 정확히 같다는 보수적 인증이 첫 실험의 목표다. fallback 실행비와 간섭에 관측 최대값만을 사용하여 hard bound라고 주장하지 않는다. `C_check + C_fallback + J <= D-now`는 각 항에 유효한 상한과 이미 안전한 진입 상태가 있을 때만 조건부다. 경계 계산 O(k) 또는 정렬 O(k log k), 저장 O(k), 전역 queue·다중 경계면에서는 O(reference)+검사비가 최악이다.

**반례.** 동일 잔여 deadline이라도 서로 다른 queue 구성, 작업별 비용의 결합 변화 또는 동일값 tie-break는 선택을 바꾼다. 한 작업만 독립적으로 변한다고 가정한 경계는 위험하다. deadline 전에 fallback을 끝낼 상한이 없거나 stale forecast가 들어오면 certificate를 사용하지 않는다.

**검증.** exact state replay와 작은 유한 상태 완전열거, 경계 equality±1ns, 비단조 loss, 다중 동시 cost 변화, TTL·queue 변경, missing forecast 및 tie를 differential 검사한다. A0 EDF, A1 fixed guard, A2 기존 PCAS, A3 간단 fixed threshold, A4 경계만, A5 경계+full reference fallback을 같은 입력에 비교한다. 결정 비용, 후보별 활성화, valid-result delivery, miss·drop·freshness, CPU와 메모리 및 invalid certificate를 모두 보고한다. 계산비가 줄어도 miss/freshness 악화 또는 불필요 defer가 증가하면 실패다.

**선행연구와 차이.** [Parametric Scheduler Characterization](https://doi.org/10.1145/3358226)은 affine branch를 통한 동일 결정 영역을 이미 연구한다. 본 제안은 PCAS의 구체 queue·forecast·TTL·fallback에 적용할 수 있는 보수적 온라인 검사를 검증하려는 것으로, 경계 개념 자체가 신규라는 뜻이 아니다. 비선형·비결정적 경로의 완전한 분할은 전제하지 않는다.

## 4. 2순위 B: Temporal Validity Region

기존 결정을 `a`, 실제 상태와 오차를 포함한 상태집합을 `X(t)`, 버전을 `v`, commitment horizon을 H라 하자. 참 유효영역 `R_a`의 **검증된 내부집합** `Rhat_a`를 사용해 `Reach(X(t),H) subset Rhat_a` 및 버전 일치일 때만 재사용한다. 현재 단일 점만 확인하는 것은 향후 H 동안의 유효성을 보장하지 않는다.

예시로 margin `g_i(x0)>=m_i`, 유효한 Lipschitz 상한 `L_i`, 상태 오차·변화 envelope `||x(t)-x0||<=eps+v*t`가 있으면 `g_i(x(t)) >= m_i-L_i(eps+v*t)`이다. 모든 필요한 i에 대해 양수인 시간의 최소값이 조건부 horizon이다. `L_i=0`, `v=0`, 마진 소진은 각각 별도로 처리한다. 이는 추정 p99을 상한으로 바꿔주는 공식이 아니다. route 교체·새 job·queue 변동·forecast mismatch 같은 불연속 사건은 별도 버전/무효화가 필요하다.

```text
if version_mismatch or discrete_exception: invalidate_and_reference()
if uncertainty_reach_set_fits_certified_region_for_commitment:
    reuse_decision()
else: recompute_with_reference()
```

q개 제약 인증 조회 O(q), 공간 O(q+상태); 구축비·reachable set의 근사 비용은 별도이며 일반 경우 조합 폭발 가능. 불확실성 집합이 지나치게 넓으면 유효시간 0으로 성능이 악화된다. 정확성은 state·시간·버전·공동 cost/jitter 변화에 대한 보수적 포함관계와 기존 정책 동등성 검증에 달렸다. 고정 TTL, event-only invalidation, A, B와 A+B를 비교하고 인증 실패·false invalidation·재사용 시간·메모리·miss를 측정한다. 영역 밖 정답이나 비활성 fallback은 성공으로 기록하지 않는다.

[Reactive scheduling using parametric programming](https://doi.org/10.1002/aic.11593)과 [adaptive robust parallel-machine scheduling](https://arxiv.org/abs/2102.08677)은 선행 대응·재조정을 다룬다. 유효영역·견고 최적화 자체는 신규가 아니다. 제안의 프로젝트 기여 가능성은 **현재 PCAS 상태와 불연속 예외에 맞는 검사 가능한 보수 인증 및 비용 검증**이며 학술적 신규성은 미확인이다.

## 5. 기타 구조적으로 다른 가설

| 후보 | 수식·의사코드 / 비용·반례 | 기준선·ablation / 선행연구 |
|---|---|---|
| C 선택적 복구 | `affected=closure(exception); if unknown: global_latch; else rebuild_and_differential_check()`; O(영향 그래프), 최악 전체. 공유 CPU starvation을 local handler fault로 오인하면 안전하지 않다. | latch-only, 모든 상태 재구축, 선택적 복구 비교; TTL/mismatch/overrun/jitter 복합 주입과 동시성 시험. [Recoverable robust scheduling](https://doi.org/10.1007/s10951-024-00828-7)은 제한된 복구의 선행연구다. |
| D robust budget admission | `if estimated_refinement_bound + fallback_bound + interference_bound <= slack: refine else fallback`; O(후보수), 상한이 틀리면 시간 보장 불가. 비선점 실행과 잦은 defer가 goodput을 해칠 수 있다. | EDF·고정 timeout·A와 시간예산 분해 비교; 관측값은 WCET가 아님. [adaptive robust scheduling](https://arxiv.org/abs/2102.08677)과 차이를 검토한다. |
| E 관측가능성 우선 격리 | `fault -> stop affected admission -> account all jobs -> reference`를 failure-domain별 별도 queue로 정의. O(queue+dependency edges), 메모리는 domain별 상태. 공유 worker·memory 병목은 논리 격리만으로 제거되지 않는다. | 단일 queue, 고정 partition, E 비교; 격리 실패율·starvation·throughput. [reactive scheduling](https://doi.org/10.1002/aic.11593)과 격리 계약을 분리한다. |
| F 오프라인 automaton | `table[version,ready_set,release_bucket] -> action; unknown -> reference`; lookup O(1) 가정, 상태수 O(2^n × 시간 bucket × 버전), 메모리 폭발·양자화 경계 오판 가능. | 동일 결정 상태 exhaustive differential, table miss·build cost·메모리와 reference 비교. [parametric scheduler](https://doi.org/10.1145/3358226)의 선행 경계 분할을 재발명하지 않도록 한다. |

이 계획은 open-loop 합성 CPU 작업에 국한된 현재 증거로부터 출발한다. GPU/물리 ECU·독립 장애영역·보안·WCET는 별도 측정 없이는 주장하지 않는다. 시나리오·seed·반복·분석과 실질 개선 임계값은 본격 평가 전 동결하며 실패·비활성·trace loss를 보존한다.
