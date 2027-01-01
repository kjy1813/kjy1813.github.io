# CFGR 연구 제안: Constraint-Feedback Guided Reallocation

상태: `PROPOSED`, 2026-12-29. 이 문서는 연구 설계 제안이며 소유자 승인,
측정된 개선, 알고리즘 독창성 또는 배포 적합성을 주장하지 않는다.

## 1. 연구 질문과 범위

CFGR(Constraint-Feedback Guided Reallocation)은 현재 배치가 유발하는 위반의 종류와
자원/경로의 공동 발생을 이용해 제한된 `k`-function 재배치 탐색의 순서를
정하는 제안이다. 목표는 같은 후보 평가 예산과 같은 의미론에서 **더 빨리
실행 가능한 개선 후보를 찾거나**, 예산 안에서 더 나은 objective를 찾는지
검증하는 것이다. 런타임 속도 향상, 전역 최적성, 또는 검증기 대체는 범위가
아니다.

핵심 가설은 다음과 같다.

> H-CFGR: 위반 incidence(어떤 함수·노드·링크·경로 제약이 반복되는가)와
> route dependency(변경 함수가 연결된 edge의 후보 경로 의존성)를 함께 사용한
> bounded repair 순서가 같은 `k`와 후보 평가 예산에서 local 또는 무작위
> 순서보다 feasible incumbent 발견률/시간 및 objective에 유리하다.

반증 조건은 다음 중 하나다.

- local 또는 `four_incremental`이 matched budget에서 일관되게 우세하다.
- violation incidence가 균일하거나 설명이 부정확한 경우 CFGR의 overhead만
  늘고 feasible 발견률과 objective가 개선되지 않는다.
- route dependency를 추가해도 conflict-only와 차이가 없거나 더 나쁘다.
- 작은 finite oracle에서 CFGR이 더 높은 feasible 비율을 보이지 않거나
  full-validation 결과가 동일하지 않다.
- 후보 평가 수가 같아도 wall time, p95/p99 또는 timeout/overflow 비율이
  유의하게 악화되어 실용적 trade-off가 성립하지 않는다.

이름과 조합은 기존 conflict-directed repair, explanation-based LNS 및 LNS의
아이디어를 기반으로 한 **연구용 명칭**이다. 이 문서만으로 새 알고리즘이나
새로운 이론을 주장하지 않는다.

## 2. 현재 증거와 아직 모르는 것

### 확인된 증거

- `common-platform/EE-R05-FRESH-DEV-CYCLE2-V7-PERF-TRANSFER-20261229-RESULT.md`의
  V7은 frozen `four_incremental` assignment와 paired frozen local assignment를
  fresh 5개 블록에서 재생했다. 10/10 replay가 evaluable/feasible했고 exact
  median objective reduction은 `27721/1429031 = 1.9398459515%`였다.
- 블록별 reduction은 `+1.93985%, -2.31543%, +1.92629%, +3.65895%,
  +2.64625%`였다. 이는 finite synthetic transfer의 objective 결과이며,
  runtime speedup, algorithm-speed comparison, broad quality improvement,
  host-wise generalization 또는 global optimum의 증거가 아니다.
- 동일 V7 보고서는 5개 paired block의 작은 표본, synthetic 조건, operator-trusted
  single-worktree record라는 한계를 명시한다. seed, private path와 private raw
  contents는 이 문서에 재현하지 않는다. 기존 final holdout, 실패 run 및 raw
  history는 보존 대상이다.
- `common-platform/SEARCH-PROFILE-DIAGNOSTIC-20261226.md`는 primary artifact를
  만들지 않은 별도 profile-on replay다. 5개 train case에서 local/balanced/adaptive가
  각각 case당 24/33/42 candidate evaluations를 수행했고, 25개 start 모두
  initial/final objective가 같았으며 accepted move, swap, three-function move는
  0이었다.
- 그 diagnostic의 profile-on elapsed median(ms)은 local
  `initialization 1.558639, improvement 0.729031, move 0.724615`, balanced
  `1.677584, 1.452590, 1.447534`, adaptive `1.800625, 2.191061, 2.184405`다.
  adaptive는 balanced보다 reinitialization 1회와 candidate evaluation 9회를
  더 사용했다. 그러나 move/swap는 improvement 안에, validator/objective는
  candidate evaluation 안에 들어가는 **중첩 시간**이므로 열을 합산하면 안 된다.
  profile clock 자체가 실행을 교란할 수 있고 이 수치는 timing superiority나
  generalization을 입증하지 않는다.
- `mapping_solver_search_evaluation.cpp`는 compatible route를 열거하고,
  route candidate가 없는 assignment, candidate evaluation, infeasible candidate,
  invalid input/index, unsupported numeric range, candidate/search/wall-time limit을
  구분한다. 특히 `evaluate_search_assignment`의 source lines 91-147은
  `candidate_evaluations`를 route combination마다 증가시키고 route-less assignment는
  별도 counter로 기록한다. 따라서 CFGR의 순위 신호는 이 평가 결과의 분류를
  재사용하되, 반환된 상태를 임의로 feasible로 바꾸지 않아야 한다.
- `mapping_solver_exact_reassignment.cpp`는 변경 함수 조합과 각 함수의 허용
  노드 대안을 bounded enumeration하고, 각 neighbor를 기존 search evaluation으로
  full validate한다. incumbent보다 objective가 개선된 경우에만 best로 보존한다.
  incremental objective는 objective optimization을 위한 경로일 뿐 독립 validator가
  아니다.

### 아직 알 수 없는 것

- violation incidence와 route dependency가 실제로 원인에 가까운 신호인지,
  단순히 candidate 수와 상관된 proxy인지 알 수 없다.
- 위 수치에는 CFGR의 `k`-repair, 같은 예산의 random 순서, conflict-only,
  정확한 small oracle 비교가 없다. CFGR의 성능·우위·일반화는 모두 미측정이다.
- 현재 profile은 selected method의 전체 후보 비용, cache hit/miss, invalid class별
  비용, profiling overhead를 제공하지 않는다. 그러므로 CFGR의 계산비용은
  설계상 상한으로만 말할 수 있다.

## 3. 제안하는 순위 신호

아래 순위는 결과가 아니라 후보 설계의 우선순위다. 점수의 가중치와 tie-break는
baseline 측정 전에 freeze해야 하며 holdout을 보고 바꾸지 않는다.

1. **Violation incidence**: 최근 full validation에서 관찰된 위반 클래스의
   횟수와 심각도. 예시는 node CPU/RAM capacity, link traffic/capacity,
   route missing, incompatible endpoint, invalid/unsupported numeric range다.
   위반을 만들 수 없는 상태 또는 관찰되지 않은 상태는 0이 아니라 `UNKNOWN`으로
   기록한다.
2. **Resource incidence**: 같은 위반에 관여한 node/link/resource의 누적 초과량,
   headroom, 그리고 여러 위반이 공유하는 자원. 절대 초과량과 정규화 값을
   함께 보존하고, objective를 바꾸는 임의의 hidden weight는 두지 않는다.
3. **Route dependency**: 변경 함수가 incident인 edge 수, endpoint pair가 공유하는
   route candidate 수, route가 공유하는 directed link 수, missing-route 발생
   여부를 이용한다. route가 없다는 사실은 repair 순서를 정하는 신호이지,
   후보를 안전하게 제거하는 prune 조건이 아니다.
4. **Deterministic tie-break**: 위 점수가 같으면 function index, node index,
   route candidate index의 고정 순서를 사용한다. random arm은 별도 baseline으로
   seed와 순서를 기록한다.

점수는 다음처럼 제안한다. `I(f)`는 function `f`가 관여한 violation incidence,
`R(f)`는 자원 incidence, `D(f)`는 route dependency다.

```text
score(f) = rank(I(f)) + rank(R(f)) + rank(D(f))
```

`rank`의 단위·정규화·동점 규칙은 실험 설정으로 공개한다. 이 점수로 위반을
만든 function을 먼저 `k`-set에 포함시키고, 선택된 set 내부 node assignment와
route candidate의 순서를 정한다. score가 비어 있거나 overflow/unknown이면
고정 fallback으로 전환한다.

## 4. 안전한 탐색 절차

CFGR은 절대 unsound prune을 하지 않는다. 어떤 후보도 incidence 점수가 낮다는
이유만으로 제거하지 않으며, 후보 생성 후 기존 full validator와 objective
계산을 통과한 결과만 incumbent가 될 수 있다. 기존 incumbent와 full validation
경로는 항상 보존한다.

### 현재 evaluator 경계

현재 `mapping_solver_search_evaluation.cpp`는 route combination을 선택한 뒤
`candidate_evaluations`를 증가시키고 candidate를 평가한다. 그 뒤 infeasible 또는
feasible 결과를 처리하고 deadline을 관찰한다. 따라서 wall limit 관찰 전에
완료된 candidate는 evaluation counter와 feasible incumbent에 포함될 수 있다.
이 문서는 "timeout 시 in-progress candidate가 어떻게 처리되는가"를 측정했다고
주장하지 않는다. 계측 시에는 `candidate_started`, `candidate_completed_before_deadline_check`,
`deadline_observed_after_candidate`를 분리해 실제 호출 순서를 기록한다.

현재 evaluator는 `InvalidInput`/`InvalidIndices` 또는 `UnsupportedNumericRange`를
발견하면 즉시 해당 `evaluate_search_assignment`를 반환하고, exact reassignment도
그 상태를 즉시 전파한다. 현재 API가 invalid/unsupported를 feedback으로 수집해
다음 neighbor를 계속 탐색한다고 해석하면 안 된다. 아래 pseudocode의 short-circuit는
이 현재 경계를 보존한다.

`UNKNOWN`은 현재 status enum에 있는 값이 아니다. 아래에서 쓰는 `UNKNOWN` 또는
`CFGRDiagnosticStatus::Unknown`은 overflow, 관측 누락, 계측 분류 불능을 구분하기
위한 **새 진단 enum 제안**이다. 기존 evaluator status를 소급해 UNKNOWN으로
재명명하지 않는다.

### 의사코드

```text
CFGR(input, optional_incumbent, k, function_set_cap,
     function_combination_cap, route_candidate_cap, wall_cap,
     pending_set_cap):
    counters = zero counters
    deadline = start_monotonic(wall_cap)

    # resolve_seed_assignment is a model-specific provider contract, not a claim
    # that the current MappingSolverInput has an `initial_assignment` field.
    if k == 0 or function_set_cap == 0 or function_combination_cap == 0 or
       route_candidate_cap == 0 or pending_set_cap == 0 or wall_cap == 0:
        return ZERO_BUDGET_OR_WALL_LIMIT without evaluating a new candidate
        # An optional incumbent may be returned only if already independently
        # validated under the identical input; otherwise return no incumbent.
    search_seed = optional_incumbent if present else resolve_seed_assignment(input)
    incumbent = none
    feedback = empty_feedback()
    if search_seed is absent:
        return status with no seed and no invented feasible result
    # Always validate the seed, including the no-optional-incumbent path.
    seed_evaluation = full_validate(input, search_seed)
    record(seed_evaluation, counters)
    if seed_evaluation.status is INVALID or UNSUPPORTED:
        return status with raw seed failure and no invented feasible result
    feedback += observed_violations(seed_evaluation)
    if seed_evaluation is FEASIBLE:
        incumbent = seed_evaluation
    # With no feasible seed, do not invent feasibility. Rejected neighbors below
    # add only infeasible/missing-route observations.

    dependency = collect_route_dependency(input, search_seed)
    incidence = feedback.violation_and_resource_incidence()
    if any required signal is UNKNOWN or arithmetic overflow occurs:
        order = fixed_fallback_order(input, search_seed)
        counters.fallback_unknown_or_overflow += 1
    else:
        order = stable_rank(functions, incidence, dependency)

    pending = deterministic_pending_set()
    generated_keys = empty set of canonical sorted function-set keys
    enqueue_ranked_unseen(pending, generated_keys, order, k,
                          function_set_cap, pending_set_cap)

    while pending is not empty:
        if deadline.reached() or counters.function_sets_examined >= function_set_cap:
            return status with incumbent and explicit LIMIT
        function_set = pending.pop_min_by_current_rank_then_canonical_key()
        counters.function_sets_examined += 1
        alternatives = allowed_nodes_except_current(input, search_seed, function_set)
        if alternatives has empty choice:
            counters.no_alternative += 1
            enqueue_ranked_unseen(pending, generated_keys, order, k,
                                  function_set_cap, pending_set_cap)
            continue

        for neighbor in deterministic_product(alternatives):
            if deadline.reached() or
               counters.function_combinations_examined >= function_combination_cap:
                return status with incumbent and explicit LIMIT
            if route_candidate_cap == 0:
                return status with incumbent and explicit ZERO_BUDGET
            evaluation = existing_full_search_evaluation(
                input, neighbor, shared_route_counter,
                remaining_route_candidate_cap, deadline)
            # The existing evaluator increments its route-candidate counter before
            # each route combination and observes the deadline after that candidate.
            record_status(evaluation, counters)
            counters.neighbors_examined += 1
            counters.function_combinations_examined += 1
            if evaluation.status is INVALID or UNSUPPORTED:
                return status with incumbent and immediate evaluation status
            if evaluation.best exists and evaluation.best is fully validated FEASIBLE:
                if incumbent is none or
                   objective(evaluation.best) < objective(incumbent):
                    incumbent = evaluation.best
                    record_incumbent_update(counters)
            if evaluation.status is LIMIT or WALL_LIMIT:
                # A completed candidate may already be counted/retained before the
                # evaluator reports WALL_LIMIT. Merge evaluation.best above before
                # returning. Never accept a partially checked candidate.
                return status with incumbent and explicit evaluation limit
            if evaluation is INFEASIBLE or ROUTE_MISSING:
                feedback += observed_violations(evaluation)
                counters.rejected_neighbors += 1
            if evaluation is FEASIBLE and evaluation.best exists:
                # Complete evaluations are already merged through evaluation.best.
                pass
            if counters.route_candidate_evaluations >= route_candidate_cap:
                return status with incumbent and explicit ROUTE_LIMIT
            # Only infeasible/missing-route feedback changes the proposed order.
            order = stable_rank(functions, feedback, dependency)
            enqueue_ranked_unseen(pending, generated_keys, order, k,
                                  function_set_cap, pending_set_cap)

    if incumbent is none:
        return no_feasible_incumbent with COMPLETE, or explicit limit status
    return incumbent with COMPLETE or explicit limit status
```

`resolve_seed_assignment(input)`은 이 문서가 제안하는 model-specific provider
계약이다. 현재 `MappingSolverInput`에 `initial_assignment`가 존재한다고
가정하거나 새 field가 이미 있다고 기록하지 않는다. provider가 manual,
constructive 또는 caller-supplied seed를 선택하는지는 해당 모델의 기존 계약과
owner 결정에 따른다. 선택된 seed는 optional incumbent 유무와 무관하게 같은
full evaluator로 먼저 검증한다.

`existing_full_search_evaluation`은 `mapping_solver_search_evaluation.cpp`의
route enumeration과 validator/objective 호출을 의미한다. 이 함수의
`candidate_evaluations`는 route combination 단위이며 바깥
`neighbors_examined`/`function_sets_examined`와 별개다. `function_set_cap`은
unique function-subset 수의 cap이고, `function_combination_cap`은 exact
function-combination/neighbor space의 cap이며, `route_candidate_cap`은 route
combination evaluation의 cap이다. 두 evaluation cap은 독립적으로 enforcement하며
어느 하나가 먼저 도달했는지 기록한다. `assignments_without_route_candidates`는
route가 없는 assignment 수다. incremental objective가 사용되더라도 최종
candidate는 독립 full validation으로 확인한다. `k=0` 또는 세 cap 중 하나가
0이면 오류로 숨기지 않고 명시적 zero-budget 결과로 기록한다.

위 limit 직전 `evaluation.best` 병합은 **CFGR 구현 시 필요한 제안 변경**이다.
현재 exact-reassignment 호출자는 evaluator가 완료 외 상태를 반환하면 곧바로
전파하므로, 기존 코드가 그 부분 결과를 incumbent로 보존한다고 가정하지 않는다.
zero-budget에서 반환하는 이전 incumbent도 같은 입력에 대한 사전 검증이 확인된
경우로 한정하며, 새 평가를 예산 밖에서 실행하지 않는다.

`pending`은 canonical sorted function IDs를 key로 하는 unique set이다. 이미
`generated_keys`에 있는 subset은 reranking 때 다시 넣지 않으며, pop한 subset도
key를 유지해 재방문하지 않는다. `pending_set_cap`을 넘으면 새 subset을
생성하지 않고 `PENDING_SET_LIMIT`을 반환한다. 따라서 동적 ranking은 deterministic
pending-set의 순서만 바꾸며 unsound prune이 아니다.

현재 `SearchEvaluationStatus::LimitReached`는 route-candidate evaluation limit과
exact reassignment combination limit을 구별하지 않는 generic status다. CFGR이
제안하는 diagnostic cause는 별도 표현이며 기존 API에 이미 있다고 주장하지
않는다.

| current status/result | proposed CFGR diagnostic cause | crosswalk rule |
|---|---|---|
| `Complete` | `Complete` | evaluator가 complete를 반환하고 별도 cap/벽시계 원인이 없을 때 |
| `LimitReached` | `RouteCandidateLimit` 또는 `FunctionCombinationLimit` | 어느 counter가 먼저 도달했는지로 사후 분류; current status 자체는 generic |
| `WallTimeLimitReached` | `WallLimit` | current wall status를 유지하고 completed `evaluation.best`를 먼저 병합 |
| `InvalidInput`/`InvalidIndices` | `Invalid` | 즉시 반환, feedback/partial candidate 수용 금지 |
| `UnsupportedNumericRange` | `Unsupported` 또는 proposed `Unknown` diagnostic | current numeric status를 보존; 새 Unknown은 API 변경 제안 |
| no search because `k`/cap is zero | proposed `ZeroBudget` | current `SearchEvaluationStatus`에 없는 cause |
| pending memory/set cap | proposed `PendingSetLimit` | current generic limit과 구별하는 proposed cause |

`ZeroBudget`는 `k == 0`, `function_set_cap == 0`,
`function_combination_cap == 0`, `route_candidate_cap == 0`, 또는
`pending_set_cap == 0` 각각의 원인을 함께 기록한다. `wall_cap == 0`은 새
seed validation을 실행하지 않는 `WallLimit` cause로 기록한다. 동일 입력에
대한 사전 검증이 확인된 incumbent만 보존할 수 있고, 그렇지 않으면 incumbent는
없다. 어떤 경우에도 zero-cap 결과를 `Complete` 또는 global no-feasible로
부르지 않는다.

### 실패와 불확실성 처리

- `UNKNOWN`, unsupported numeric range, 정수/크기 overflow, invalid input은
  feasible로 간주하지 않는다. 해당 이유와 발생 지점을 counter로 남긴다.
- wall timeout, function-combination cap, route-candidate cap은 서로 다른
  proposed diagnostic cause로
  기록한다. 현재 evaluator에서는 wall check 전에 완료·계수된 candidate가 있을 수
  있으므로 그 candidate와 incumbent는 보존한다. 현재 코드만으로 검증 중인
  candidate의 미완료 계수 규칙을 주장하지 않으며, proposed diagnostic counter로
  실제 순서를 확인한다.
- invalid/unsupported status는 현재 evaluator와 exact reassignment의 즉시 반환
  경계를 따라 해당 search를 short-circuit한다. 다음 neighbor로 계속 진행하거나
  해당 status를 feedback으로 누적하는 것은 **제안 API 변경 없이는 하지 않는다**.
- `UNKNOWN`은 현재 status가 아니며, 새 `CFGRDiagnosticStatus::Unknown`을
  추가하는 경우에만 관측 누락/overflow/분류 불능을 별도 기록한다.
- route candidate가 하나라도 없으면 해당 assignment를 route-less assignment로
  기록하되 전체 instance가 infeasible이라고 주장하지 않는다.
- feasible incumbent가 하나도 없으면 `NO_FEASIBLE_FOUND`와 탐색 완전성 여부를
  함께 기록한다. finite oracle도 후보 공간을 cap 또는 다른 limit로 잘랐다면
  global no-feasible를 주장할 수 없다. feedback에는 infeasible 또는 route-missing
  neighbor에서 관찰한 신호만 포함한다. invalid/unsupported는 즉시 반환하며,
  proposed UNKNOWN도 API가 명시적으로 허용한 경우에만 별도 진단으로 기록한다.
  어떤 feedback으로도 feasible를 발명하거나 다른 후보를 score-based로 제거하지
  않는다.
- objective 계산 overflow는 현재 API의 `UnsupportedNumericRange` 또는 proposed
  `CFGRDiagnosticStatus::Unknown`으로 명시하고 즉시 반환 여부를 API 단계에서
  freeze한다. fallback은 고정 순서의 bounded exploration이지 검증 생략이 아니다.
  fallback은 cap 또는 wall limit 아래에서 일부 assignment를 방문하지 않고 끝날
  수 있다. 이는 score-based pruning이 아니며, order가 limit에서 방문하는
  subset을 바꿀 수 있다는 뜻이다. 따라서 limit이 적용된 run에서는 fallback이나
  CFGR 어느 쪽도 completeness를 보장하지 않는다.

## 5. 복잡도, 현실적 합과 cap

함수 수를 `F`, 변경 크기를 `k`, 함수 `f`의 허용 대안 수를 `a_f`라 하자.
생성되어 key로 deduplicate된 function-subset 집합을 `mathcal S`라 하고
`N_set = |mathcal S| <= function_set_cap`라 하자. subset `S`의 assignment
neighbor 수를 `q(S) = product_{f in S}(a_f - 1)_+`로 두고, 실제 방문된
neighbor 수를 `N_comb`라 하자.

중복이 없는 전체 function-subset 공간의 상한은

```text
N_set_full(k) = binomial(F, k)
```

이며 unique pending-set의 실제 assignment-combination 수는

```text
N_comb_full = sum_{S in mathcal S} q(S)
N_comb <= min(function_combination_cap, N_comb_full)
```

이다. `pending_set_cap`은 동시에 저장되는 pending key 수를 제한하고,
`generated_keys`는 이미 생성된 key를 보존하므로 reranking이 같은 subset을
재방문하지 않는다. key 저장 메모리는 `O((N_set + pending_set_cap) * k)`이며,
reranking 비용은 `C_rank`에 포함한다.

각 assignment의 route candidate 조합 총수는

```text
N_route_full = sum_{A in generated_assignments} product_{e in E(A)} r_e(A)
N_route <= min(route_candidate_cap, N_route_full)
```

이다. `N_comb_full`은 route가 0인 assignment도 포함한다. 그러므로 candidate
assignment 생성/호환성 열거 비용을 `N_comb * C_compat`로 별도 포함해야 하며,
assignment와 독립인 `r_e`를 곱하면 안 된다. `r_e(A)=0`인 assignment는 route
product가 0이고 `assignments_without_route_candidates`만 증가한다.
`evaluate_search_assignment`는 route 조합마다 `candidate_evaluations`를
증가시키므로 assignment counter를 candidate counter에 다시 더하지 않는다.
`route_candidate_cap`은 현재 evaluator의 `maximum_candidate_evaluations`에
대응하고, `function_combination_cap`은 exact reassignment의
`maximum_combinations`에 대응한다. 두 API limit을 하나의 budget으로 합치지
않는다.

incidence 수집은 full validation 및 rejected-neighbor 관찰 결과를 재사용한다면
대략 `O(F + E + L)`이며, 매 route candidate마다 다시 계산하지 않는다. ranking
비용을 `C_rank`로, 후보 `A`의 full validation 비용을 `V(A)`로, objective 및
기타 후보별 비용을 `K(A)`로 쓰자. `C_r`를 route candidate cap, `C_f`를
function-combination cap이라 하면 deterministic 순서에서 실제 방문된 route
candidate를 `A_1, ..., A_m`으로 두고 `m <= min(C_r, N_route_full)`이며
`N_comb <= C_f`이다. 보수적인 총 비용 상한은

```text
O(
    C_rank
  + N_comb * C_compat
  + sum_{A in generated_assignments} C_route(A)
  + sum_{j=1..m} (C_route(A_j) + V(A_j) + K(A_j))
),   m <= min(C_r, N_route_full), N_comb <= C_f
```

이다. 여기서 `C_rank`는 초기 ranking 및 feedback 재-ranking 비용을 포함하고,
`C_route(A_j)`는 assignment-specific route matching 비용을 보수적으로 각 방문
후보에 귀속한다. 실제 wall time은 route candidate 수, validator의 infeasible
조기 종료, objective arithmetic, cache 및 profiling overhead로 달라진다.
`N_set_full`, `N_comb_full`, `N_route_full`는 측정값이 아닌 설계 상한 표현이다.
`k`, `function_set_cap`, `function_combination_cap`, `route_candidate_cap`,
`pending_set_cap`, wall cap은 모든 비교 arm에서 동일하게 고정한다. 이들
candidate/combination cap은 CPU-normalized budget이 아니다. CPU process/thread
time은 같은 cap에서 별도 실제 측정치로 보고하며, wall cap을 CPU 시간으로
대체하지 않는다.

## 6. 비교군과 공정성

동일 input, frozen mapping semantics, 동일 `k`, 동일 unique-function-set cap,
동일 exact-function-combination cap, 동일 route-candidate cap, 동일 pending-set
cap, 동일 wall budget, 동일 function/node/route candidate 공간, 동일 validator와 objective를
사용한다. CPU와 wall 공정성은 섞지 않고 별도 분석한다.

1. `local`: 기존 local 순서.
2. `four_incremental`: 기존 frozen method. 기존 V7 결과를 CFGR 속도 결과로
   재해석하지 않고, 동일한 objective transfer reference로만 사용한다.
3. `random-same-k-budget`: 동일 `k`, function-combination cap, route-candidate cap,
   pending-set cap과 wall budget의 seeded random
   function-set 및 alternative 순서. seed는 공개 문서에 노출하지 않고 manifest에
   고정한다.
4. `conflict-only`: violation incidence만 사용하고 resource/route dependency는
   사용하지 않는다.
5. `exact-finite-oracle-small`: 작은 finite route space에서 complete enumeration을
   수행하는 correctness oracle. finite oracle도 탐색이 잘리면 global
   optimum/no-feasible를 주장하지 않는다.
6. **equivalent-model strong solver**: 현재 finite route 후보, hard constraint,
   objective semantics를 그대로 표현할 수 있는 경우에만 현재 MILP/CP-SAT
   baseline을 비교한다. 외부 solver가 모든 입력에 적용 가능하거나 설치/실행이
   보장된다고 가정하지 않는다. 모델이 route space, exact arithmetic, objective
   tie/order 또는 validation semantics를 동일하게 표현하지 못하면 해당 arm은
   `NOT_COMPARABLE`로 기록한다.

exact finite oracle은 **completed search**에서만 correctness/quality reference로
사용한다. oracle이 cap, timeout, UNKNOWN 또는 solver `UNKNOWN`으로 끝나면
optimal/no-feasible 판정에 사용하지 않는다. strong solver와 oracle 모두 CFGR과
동일한 input scope, hard constraints, objective, output validation과 comparable
time limit를 사용한다. 비교표에는 quality-vs-time, feasible rate, incumbent,
solver setup/translation/validation overhead, status와 bound/gap(제공되는 경우)을
분리해 기록한다. solver가 더 강하거나 단순하면 CFGR을 채택하지 않고 그 결과를
그대로 보고한다.

각 arm은 동일한 function-combination/route-candidate cap 결과와 같은
`wall_cap` 결과를 따로 표로 낸다. cap은 CPU-normalized budget이 아니다. 각 run의
실제 CPU process/thread time과 wall time을 모두 측정해 별도 표로 낸다. thread 수, compiler/build,
AGX JetPack/L4T, kernel, power mode, clocks, thermal state, CPU/GPU affinity,
warm-up, 실행 순서와 환경을 기록한다. AGX가 primary evidence이며, single-host
virtual network는 알고리즘/기능 검증이지 physical cross-node timing이나 HIL
증거가 아니다.

## 7. 계측 계획: 새 tool frame 없이

새로운 solver/tool frame을 만들지 않고 현재 search evaluation과 exact reassignment
호출 경계에 계측 필드를 추가하는 staged instrumentation을 제안한다. 계측이
selection semantics를 바꾸지 않도록 profile-off 실행에서는 기존 결과와
byte-for-byte에 가까운 candidate/status/objective identity를 확인한다.

### Stage 0: 의미와 비용 경계

- run id, arm, `k`, function-set/function-combination/route-candidate/pending-set
  cap, status, feasible count, incumbent update, candidate evaluation 수를 기록한다.
- `assignments_without_route_candidates`, infeasible, invalid input/index,
  unsupported numeric range, proposed unknown, function-set/function-combination
  limit, route-candidate limit, wall limit을 별도 counter로 남긴다.
- `candidate_started`, `candidate_completed_before_deadline_check`,
  `deadline_observed_after_candidate`, `neighbors_examined`,
  `function_sets_examined`, `function_combinations_examined`, pending-set peak
  size와 reranking 횟수/비용을 별도 기록한다. completed counter는 현재 evaluator의
  실제 순서를 반영하며 in-progress 후보에 대한 추정치를 만들지 않는다.
- initialization, incidence, ranking, candidate generation, full validation,
  objective, fallback, serialization 시간을 겹치지 않는 top-level scope로 둔다.
  기존 profile의 nested `move`/`improvement`/candidate 경계를 합산하지 않는다.

### Stage 1: CFGR 신호

- violation class별 count와 first/last occurrence, resource/node/link id의
  sanitized index, route dependency cardinality, unknown/overflow/fallback count.
- cache hit/miss와 cache lookup/insert 비용. cache가 candidate를 생략하지 않고
  동일 결과를 재사용했는지 검증한다.
- profile-off와 profile-on을 분리하고 profiling overhead를 별도 빈 run으로
  측정한다.

### Stage 2: 분포와 실패 보존

- 총 wall time, CPU process/thread time, candidate당 cost, full validation cost,
  ranking cost의 p50/p95/p99 및 모든 raw outlier.
- timeout, zero feasible, route missing, unsupported, overflow와 실패 run을
  성공 run과 동일하게 보존한다. elapsed 열은 inclusive인지 exclusive인지
  명시하고 중첩 scope는 합산하지 않는다.
- 모든 counter의 합이 total candidate/assignment 수와 일치하는지 audit한다.

## 8. Ablation과 음성 조건

다음 ablation은 한 번에 한 요소만 제거한다.

- no-feedback: 이전 validation incidence를 사용하지 않고 고정 순서.
- no-history: 현재 candidate의 즉시 위반만 사용.
- no-graph: route dependency를 제거.
- no-fallback: fallback을 제거한 변형을 **simulation-only optional ablation**으로
  실행해 unavailability/no-result와 비교한다. deployment에는 안전 fallback을
  강제하며, 이 ablation은 실제 안전 동작이나 real safety를 변경하지 않는다.
- conflict-only: resource incidence와 route dependency를 제거.
- rank/weight 고정과 대안 tie-break를 분리한다.

음성 조건은 반드시 포함한다.

- 위반이 포화되어 모든 함수가 비슷한 incidence를 갖는 saturated fixture.
- violation/resource/route가 거의 균일한 uniform fixture.
- 설명이 실제 원인과 어긋나는 bad-explanation fixture.
- 희귀 위반이 소수 후보에서만 발생하는 rare-violation fixture.

각 조건에서 CFGR이 개선되지 않는 결과도 유효한 결과이며, 조건을 삭제하거나
objective를 바꾸지 않는다.

## 9. 구현 경로, 테스트와 단계별 milestone

아래는 현재 코드에 대한 **구체적인 구현 제안**이며 owner가 선택할 backlog나
승인된 변경사항이 아니다. 기존 baseline, holdout, failure artifact와 사용자
작업은 변경하지 않는다.

### 코드와 테스트 위치

- baseline 경계는 `common-platform/src/mapping_solver_search_evaluation.cpp`,
  `common-platform/src/mapping_solver_exact_reassignment.cpp`,
  `common-platform/src/mapping_solver_local_search.cpp` 및
  `common-platform/src/mapping_solver_incremental_objective.cpp`로 고정한다.
- proposed CFGR candidate path는 우선
  `common-platform/src/mapping_solver_exact_reassignment.cpp`의 bounded scan에
  붙이고, 순위/feedback helper가 커지면 별도 proposed
  `common-platform/src/mapping_solver_cfgr.cpp`와 내부 header로 분리한다.
  `mapping_solver_cfgr.cpp`는 현재 tree에 존재하지 않는 **제안 파일**이다. 이는
  파일을 지금 만들거나 기존 solver를 바꾼다는 뜻이 아니다.
- search status와 counter의 proposed 표현은
  `common-platform/src/mapping_solver_search_internal.hpp`에 두되,
  `CFGRDiagnosticStatus::Unknown`은 기존 status와 호환되는지 검토 후에만
  추가한다. 기존 invalid/unsupported 즉시 반환 semantics는 유지한다.
- 현재 tree에 실제로 존재하는 회귀/경계 테스트는
  `common-platform/tests/mapping_search_budget_tests.cpp`,
  `mapping_local_search_boundary_tests.cpp`,
  `mapping_local_search_tests.cpp`, `test_mapping_comparator_four.py`,
  `mapping_incremental_objective_tests.cpp`,
  `mapping_evaluator_tests.cpp`, `mapping_validator_tests.cpp`에 해당하는
  경계를 먼저 잠근다. 위 이름들은 현재 baseline 테스트이며 CFGR을 실행했다는
  뜻이 아니다. `common-platform/tests/mapping_cfgr_tests.cpp`는 현재 tree에
  존재하지 않는 **제안 파일**이고, 새 CFGR 전용 테스트를 만들 경우의 목표
  위치일 뿐이다. 현재 테스트의 의미나 증거 파일을 덮어쓰지 않는다.

### 단계와 완료 조건

1. **S0 baseline lock**: local/four_incremental의 기존 결과 identity, invalid/
   unsupported immediate return, candidate increment/deadline order를 regression
   test로 고정한다. 결과가 다르면 CFGR을 중단한다.
2. **S1 instrumentation only**: 새 선택 로직 없이 counters와 p50/p95/p99
   scopes를 profile-off/on으로 비교한다. profile-off의 status, objective,
   candidate identity가 유지되어야 한다.
3. **S2 bounded pending-set prototype**: fixed fallback과 deterministic key
   dedup만 구현하고 `function_set_cap`, `function_combination_cap`,
   `route_candidate_cap`, `pending_set_cap`, wall cap을 독립적으로 시험한다.
4. **S3 feedback arm**: infeasible/missing-route feedback만 재순위에 사용하고
   invalid/unsupported는 short-circuit한다. saturated/uniform/bad-explanation/
   rare-violation 음성 fixture에서 fallback과 cap status를 확인한다.
5. **S4 small oracle**: exact finite oracle와 full validator objective를 맞춘다.
   oracle cap 또는 UNKNOWN은 optimal/no-feasible로 승격하지 않는다.
6. **S5 matched validation/holdout**: owner가 baseline 후 metric, cap, model update
   정책과 illustrative target을 승인 또는 수정하고, holdout 전에 모두 freeze한다.
   holdout 중 rank/weight, feedback history, caps, fallback과 model/calibration
   update를 변경하지 않는다.

owner 선택이 필요한 항목은 CFGR 채택, `Unknown` enum의 API 노출 여부, exact
function-combination cap 수, target threshold와 telemetry 연계 승인이다. 이 문서는
그 선택을 owner를 대신해 했다고 쓰지 않는다.

## 10. Holdout 사전등록 초안

아래 수치는 **소유자 승인 목표가 아니라 제안용 illustrative target**이다.
baseline과 holdout partition을 본 뒤 성공 기준을 소급 변경하지 않도록, owner가
측정 전에 이 표를 승인하거나 수정해야 한다.

- primary feasibility metric: matched `k`/budget에서 feasible incumbent를 찾은
  run 비율. 제안 목표는 conflict-only 대비 절대 +10 percentage points 이상,
  단 zero-feasible 기준은 relative reduction으로 계산하지 않는다.
- primary quality metric: feasible runs의 objective median. 제안 목표는 local
  대비 1% 이상 낮음이지만, V7의 1.93984595%는 CFGR 수치가 아니며 목표를
  달성한 것으로 간주하지 않는다.
- primary time metric: 동일 function-combination/route-candidate cap에서
  time-to-first-feasible의 median과 p95를 wall time으로 보고한다. 이는 아직
  측정되지 않은 **제안 runtime timing target**이며 목표 달성이나 runtime
  superiority를 의미하지 않는다. 실제 CPU process/thread time은 같은 run에서
  별도 측정해 wall 결과와 분리한다. p95 악화 없이 median 개선이라는 방향과
  구체적인 %는 owner가 baseline 분포를 본 뒤 측정 전에 freeze한다.
- guardrail: full validator 불일치 0, unsound prune 0, invalid/unknown을
  feasible로 분류한 건 0, candidate cap 초과 0. timeout/overflow/zero-feasible
  비율과 total candidate evaluations는 함께 보고한다.
- secondary: p50/p95/p99 total wall/CPU time, candidate당 cost, fallback 비율,
  cache hit/miss와 profiling overhead.

Train에서 rank/weight/cap을 freeze하고 validation에서 한 번만 선택한다. final
holdout에서는 재학습·재정렬·budget 조정·fallback 규칙 변경을 금지한다. 각 arm의
paired order는 고정/교대 규칙으로 사전등록하고, 결과가 불리해도 dropped run을
제외하지 않는다. feasible mapping이 하나도 없는 partition은 실패한 holdout
결과로 보존한다.

## 11. 기존 결과와의 관계 및 결정 규칙

V7의 objective transfer는 CFGR을 채택할 이유를 제공하는 측정이 아니라,
objective와 runtime을 분리해야 한다는 경계 사례다. diagnostic의 zero accepted
move는 새로운 repair 신호가 필요하다는 추측을 허용할 수 있지만, 왜 그런지에
대한 인과 증거는 아니다. CFGR을 채택하려면 small oracle에서 correctness를
확인하고, matched baseline에서 predeclared guardrail을 통과하며, 음성 조건과
holdout에서 failure boundary를 공개해야 한다.

local 또는 exact finite oracle이 충분히 좋으면 CFGR을 폐기하거나 단순한
baseline을 채택한다. CFGR이 objective만 개선하고 비용을 크게 늘리면 quality/time
Pareto 결과로만 보고하고 speedup이라고 부르지 않는다. 모든 결론은 owner review
후 `PROPOSED`, `SUPPORTED UNDER THIS SYNTHETIC HOLDOUT`, 또는 `REJECTED` 중 하나로
기록한다. 소유자 viewpoint는 이 문서가 대신 쓰지 않는다.

## 12. 이후 SDV telemetry offline 연계 가설

후속 단계에서 sanitised SDV telemetry를 **offline replay**의 violation/resource/
route-dependency signal로 사용할 수 있는지 별도 가설로 조사할 수 있다.

> H-telemetry: 실제 운행을 흉내 내거나 배포하지 않고, 비식별·오프라인 trace에서
> 추출한 resource/route incident가 synthetic holdout보다 CFGR ranking의 안정성을
> 높인다.

이 단계의 불확실성은 telemetry sampling, clock alignment, missing event, fleet
selection bias, workload drift, route metadata 부재 및 synthetic-to-real residual이다.
오프라인 correlation만으로 원인, safety, ASIL, worst-case timing을 주장하지 않는다.
telemetry는 후보 신호 검토용이고 validator/guardrail/fixed fallback을 대체하지
않는다. 실제 vehicle, actuator, production deployment, online self-modifying
policy로 확장하지 않으며, 연계 여부는 synthetic evidence와 owner 승인 후 별도
실험계획으로 결정한다.

### Offline handoff contract (proposal)

runtime track에서 EE track으로 넘길 때 사용할 식별자는
`runtime_to_ee_offline_v1`로 제안한다. 이 schema는 아직 구현된
공통 contract가 아니며 owner가 승인해야 한다. 허용 필드는 sanitized
`schema_id`, run/trace pseudonymous id, monotonic time bucket, scenario class,
function class token, node/resource class token, route/link class token,
violation class, normalized headroom bucket, route-missing flag, source version,
model/calibration version, dropped/unknown reason, integrity digest와 retention
expiry다. raw VIN, GPS, user identity, exact vehicle identifier, actuator payload,
private path, secret, unbounded raw trace는 금지한다.

원본 telemetry -> sanitized offline schema -> EE replay artifact의 세 단계와
각 단계의 version/digest/access log를 보존한다. schema 또는 calibration/model
update는 train/validation 결과를 본 뒤 임의로 바꾸지 않고, final holdout 실행
전에 version과 변환 규칙을 freeze한다. holdout 중 online update나 feedback
learning은 없다. schema drift, missing/unknown field와 conversion failure는
`UNKNOWN`/invalid artifact로 기록하며 값으로 추정해 채우지 않는다.

### Privacy and resource-poisoning gates

- GDPR/privacy 관점에서 목적 제한, 최소 수집, 보존 기간, 접근 권한, 삭제/정정
  절차와 합법적 처리 근거는 owner/조직의 privacy review 없이는 가정하지 않는다.
  이 연구 문서가 GDPR 적합성을 인증하지 않는다.
- trace poisoning은 비현실적 violation incidence, forged version/digest, replay
  duplication, crafted route dependency로 순위를 오도할 수 있다. schema/version
  allowlist, digest/integrity check, duplicate detection, source provenance,
  bounded field/count/size와 quarantine을 적용하고, 실패 artifact를 숨기지 않는다.
- resource-exhaustion은 거대한 trace, 높은 cardinality pending key, route fan-out,
  pathological overflow가 유발할 수 있다. input size, per-run record, function-set,
  pending memory, combination/route/wall cap을 독립 제한하고 `RESOURCE_LIMIT`를
  성공으로 세지 않는다.
- offline artifact는 solver decision을 자동으로 배포하거나 online policy를
  제어하지 않는다. 기존 PR/evidence history, failed/invalid/negative run, final
  holdout과 user work를 삭제·재작성하지 않고 immutable link로 참조한다. 보안
  검토가 별도로 통과되지 않은 상태를 보안 검증 완료로 표시하지 않는다.

AGX-first 원칙에 따라 telemetry 재생과 CFGR 비교를 AGX에서 재현할 수 있도록
환경·전력·클럭·열 상태·affinity와 trace overhead를 기록한다. AGX virtual ECU나
single-host replay 결과를 physical bus timing, 독립 failure domain, HIL 또는
  production safety evidence로 확대 해석하지 않는다. 이 연계의 다음 milestone은
  (M-T0) sanitized schema/retention owner review, (M-T1) offline converter와
  integrity/poisoning negative fixture, (M-T2) synthetic replay와 matched CFGR
  comparison, (M-T3) pre-holdout freeze 후 final holdout이다. 어느 milestone도
  real deployment를 포함하지 않는다.

## 13. 참고문헌과 적용 경계

| 문헌 | 실제 제목과 URL | 기존 방법과 CFGR 제안의 경계 |
|---|---|---|
| Jussien & Lhomme (2002) | *Local search with constraint propagation and conflict-based heuristics*. Artificial Intelligence 139(1), 21–45. [DOI](https://doi.org/10.1016/S0004-3702(02)00221-7) | constraint propagation과 conflict-based heuristic으로 local search의 방향/repair를 안내한다. CFGR의 violation/resource incidence는 이 conflict-guided 계열과 겹치는 연구 질문이며, route dependency를 더한 조합이 새롭다는 주장은 하지 않는다. |
| Prud'homme, Lorca & Jussien (2014) | *Explanation-based large neighborhood search*. Constraints 19(4), 339–379. [DOI](https://doi.org/10.1007/s10601-014-9166-6) | explanation으로 제거/repair neighborhood를 안내하는 LNS이다. CFGR의 feedback과 bounded function-set 생성은 이 원리와 비교해야 하며, 새 repair 이론이라고 부르지 않는다. publisher full text는 확인 당시 503이어서 여기서는 검색/abstract 수준만 사용한다. |
| Shaw (1998, sole author) | *Using Constraint Programming and Local Search Methods to Solve Vehicle Routing Problems*. In CP98, 417–431. [Springer chapter](https://link.springer.com/chapter/10.1007/3-540-49481-2_30), [DOI](https://doi.org/10.1007/3-540-49481-2_30) | constraint programming과 local search를 결합한 vehicle-routing neighborhood search의 선행 예다. Jean-Francois Puget은 이 chapter의 coauthor로 표기하지 않는다. CFGR의 bounded neighborhood와 full validation 보존은 일반 LNS 선행기술과 구별되는 새 원리로 주장하지 않는다. |
| Ropke & Pisinger (2006) | *An Adaptive Large Neighborhood Search Heuristic for the Pickup and Delivery Problem with Time Windows*. Transportation Science 40(4), 455–472. [DOI](https://doi.org/10.1287/trsc.1050.0135) | adaptive destroy/repair와 heuristic selection을 사용한다. CFGR의 동적 pending-set reranking은 ALNS와 비교할 실험 요소이지, adaptive ranking의 독창성 증명이 아니다. |

요약하면 conflict repair는 위반에서 repair 방향을 얻고, explanation-based LNS는
설명으로 neighborhood를 만들며, ALNS는 destroy/repair 선택을 적응시킨다. CFGR의
제안 요소는 현재 EE finite route evaluator에 violation incidence, resource
incidence, route dependency, unique pending-set cap, exact full-validator fallback을
함께 넣어 비교하는 **구성 및 실험 설계**다. 이 조합도 novelty로 주장하지 않으며,
상기 선행 방법과 strong baseline을 이기지 못하면 표준 방법을 채택한다.

이 문서의 정량 수치는 위의 두 내부 evidence 문서에서 명시적으로 확인된 값만
측정치로 표시했다. CFGR complexity, illustrative target, proposed cap과 SDV
telemetry 가설은 설계값/미측정값이며 measured result가 아니다.
