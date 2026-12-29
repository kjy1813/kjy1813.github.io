# PCAS 연구 설계

상태: `PROPOSED` 연구 문서. 구현, 성능 측정, 독창성, 실시간 보장을 주장하지 않는다.

## 1. 목적과 용어

이 문서의 PCAS는 사용자가 지정한 **Predictive Chain-Aware Scheduling**의 약어다. 다른 확장으로 재정의하지 않는다. PCAS는 현재 구현된 정책의 이름이 아니라, 공유 실행기의 **비선점 user-space queue scheduling/dispatch 정책**으로 제안하는 연구 대상이다. 이 정책은 이미 실행 중인 작업을 건드리지 않고, queued work의 선택과 보류를 chain-aware 정보로 조정한다. 여기서 `per-job` 및 `same-release-batch`는 현재 런타임에 이미 존재하는 별도의 **admission option**이며 PCAS의 약어 확장이나 OS scheduler가 아니다.

연구 질문은 다음과 같다.

1. 값싼 현재 큐 위험 게이트만으로 충분한가, 아니면 임계 릴리스와 비용을 제한적으로 내다보는 것이 같은 offered workload에서 유효한가?
2. 예측 비용과 chain 정보가 부정확하거나 없을 때 PCAS의 보수적 fallback이 안전한가?
3. 예측·lookahead 비용, drop/expire/freshness 손실, starvation을 포함하면 강한 EDF·fixed guard·release-aware 기준보다 나은가?
4. 실제 end-to-end chain 측정이 가능한 경우에도 단일 프로세스 런타임 결과를 시스템 보장으로 과장하지 않고 offline 분석에만 사용할 수 있는가?

### 현재 시스템과 연구 경계

현재 `sdv-integration` 런타임은 `VehicleServiceFramework`와 하나의 프로세스 안의 비선점 worker 모델이다. handler 호출이 동기식으로 실행되고 handler 반환이 현재 결과 전달 시각과 사실상 같은 경계다. 측정된 IPC transport, 별도 ECU 경계, 독립 실행기, preemption 또는 실행 중 작업 취소는 없다. queue trace, dispatch decision/wait telemetry, monotonic timestamp와 terminal accounting은 존재하지만 실제 chain의 전 구간 edge ID와 edge별 timestamp는 없다.

현재 소스의 정책 목록에는 FIFO, static priority, EDF, `FixedLookaheadGuard`, `ReleaseAwareEdf`, `ReleaseAwareCostSlack`가 있다. release-aware 경로는 lookahead와 threshold/guard, bounded defer를 이미 사용하며, PCAS 구현은 존재하지 않는다. `runtime.cpp`, `runtime_policy.cpp`, `runtime_forecast_index.cpp`, `runtime_admission.cpp`의 비용·forecast 값은 실행 WCET가 아니라 설정 또는 추정 입력이다.

따라서 이 문서는 기존 정책을 PCAS라고 재명명하지 않는다. 비교 가능한 새 정책을 **나중에** 정의·구현할 수 있는 실험 설계만 제안한다.

## 2. 알려진 것과 모르는 것

### 2.1 알려진 증거

- corrected exploratory run은 120 processes, 2,160 jobs를 보존했다.
- scheduled deadline 기준 miss는 299, actual-release-relative 기준 miss는 280이다. 두 정의는 바꿔치기하지 않는다.
- 2,160 releases 중 configured release jitter 200 us를 넘은 관측은 7개였고, release-aware 관측에서는 5개였다. 이는 설정값의 준수 증명이 아니다.
- 실제 C release gap 90개는 53,441 ns부터 2,083,804 ns까지였다. 274,000 ns는 scheduled offset이지 관측 gap의 bound가 아니다.
- 해당 자료는 synthetic, descriptive evidence다. 3회 반복은 significance, causal ranking, equivalence, WCET, feasibility, schedulability 또는 hard-real-time 주장을 지지하지 않는다.
- per-job EDF는 다른 bounded method의 same-release-batch admission과 의미가 달라 policy-only fairness 비교가 아니다.
- trace-off의 no-ready telemetry는 null/unavailable이며 zero가 아니다.
- strict same-UID scan은 same-UID executable 검사 중 `EACCES`로 workload 전에 막혔다. stopped full SDV multi-metric holdout은 실패 상태로 보존하고 재개하거나 성공으로 해석하지 않는다.
- 현재 `tools/runtime_baseline_collection.cpp:298-343`의 `attach_dispatch_events`는 WAIT event를 검증하지만 record에 decision interval을 attach하지 않고 selected event만 per-job decision cost로 연결한다. 따라서 현재 수집 결과의 decision p99는 selected-only이며 WAIT를 포함한 full decision cost가 아니다.
- 현재 handler는 synchronous이고 timeout/cancel 계약이 없다. `stop()`은 worker join을 기다리므로 handler가 반환하지 않으면 stop과 benchmark drain이 끝나지 않을 수 있다.
- 현재 clock failure 경로는 queued/active job을 `unfinished_after_drain` count에 반영한 뒤 queue를 clear할 수 있지만, 모든 cleared identity에 terminal outcome을 기록하지 않는다. 그러므로 clock-failed run에서는 per-identity conservation을 결론내릴 수 없다.
- 현재 `deferred_since_ns`는 first policy defer timestamp가 아니라 `actual_release_ns`에서 채워진다. 현 `max_defer_ns` 결과는 release-to-selection cap의 의미이지 first-defer starvation age의 측정이 아니다.
- 현재 queue-full은 `CapacityReached` pre-admission rejection이며 `DROPPED_QUEUE_FULL` terminal outcome과 같은 계약이 아니다. offered denominator에는 pre-admission rejection도 남기되, admitted terminal `DROPPED`와 혼합하지 않는다.
- 현재 자료의 299/280 miss, release-gap, jitter exceedance는 관측된 증상(descriptive symptoms)이다. 이것만으로 queue, handler, IPC, GPU, clock 또는 policy를 확정된 bottleneck으로 부르지 않는다.

공개 참조는 [현재 런타임 경계와 admission semantics](README.md),
[최종 비교 중단 기록](POSTRUN-20261225.md), [project status](../STATUS.md)다.
위 탐색적 수치의 append-only 교정 원본은 로컬 `NOT_SYNCED` 자료이며 이 PR에
포함되지 않는다. 이 근거는 PCAS 구현이나 chain 계측의 존재를 증명하지 않는다.

### 2.2 모르는 것

- 실제 IPC transport latency, serialization/copy cost, cross-process scheduling delay.
- end-to-end chain의 실제 `chain_id`, producer/consumer `edge_id`, release/enqueue/start/completion/result-delivery edge timestamp.
- 예측 비용의 calibration error, tail coverage, interference별 drift와 실제 WCET.
- chain false attribution, clock offset/uncertainty, queue trace loss가 chain metric에 미치는 영향.
- PCAS의 own decision cost가 critical tail 또는 saturation을 악화시키는지.
- Linux/AGX 환경에서 preemption, kernel scheduling, GPU overlap, thermal/DVFS가 결과에 끼치는 인과적 영향.

1 ms, 15 ms, 200 us jitter, guard, max defer, freshness limit 등은 해당 config의 숫자일 뿐 empirical bound나 보장이 아니다. 측정되지 않은 값은 문서·manifest·분석에서 `configured_not_measured` 또는 `PROPOSED`로 표시한다.

### 2.3 EVIDENCE: bottleneck status

현재 확인된 숫자들은 release jitter, deadline-definition 차이, observed release gap, missing/blocked instrumentation의 **증상**이다. 이를 queue contention, handler runtime, IPC, GPU interference, clock failure 또는 scheduling policy의 established bottleneck으로 분류하지 않는다. R-07의 실제 CPU/GPU overlap gate와 full multi-metric holdout이 blocked인 상태에서 PCAS는 bottleneck을 해결했다고 주장할 수 없다. 연구 시작 조건은 matched intervention으로 bottleneck과 counter-hypothesis를 먼저 식별하고, 식별되지 않으면 PCAS optimization을 중단하거나 연구 질문을 integration reliability/accounting으로 전환하는 것이다.

## 3. 가설과 반증 조건

가설 H1(제안): 같은 admission queue, trace, workload, hardware와 offered releases에서 PCAS가 critical valid-result-delivery P99 및 unique service miss rate의 Pareto frontier를 개선할 수 있다.

반증 조건은 다음 중 하나다.

- 튜닝된 EDF, release-EDF, fixed guard 또는 cost-slack이 같은 valid AI goodput에서 PCAS보다 낫다.
- PCAS의 decision cost를 포함하면 개선이 사라진다.
- chain/risk 기능을 켠 PCAS가 단순 risk-only 또는 no-fallback보다 일관되게 나쁘다.
- overload에서 fallback이 starvation, queue-full, expired 또는 stale-result를 증가시킨다.
- 실제 bottleneck이 관측되지 않거나 critical deadline이 모든 arm에서 충족되어 adaptive intervention의 필요성이 없다.
- 예측 error와 trace loss에서 보수적 fallback이 재현 가능하게 실패한다.

이 경우 표준 정책을 채택하거나 PCAS를 폐기한다. 실패한 arm과 blocked holdout은 결과의 일부다.

## 4. 제안하는 PCAS 정책

### 4.1 입력과 명시적 계약

각 offered job은 불변 `JobId=(run_id, task_id, sequence)`를 가진다. 다음 값은 입력 계약으로 제안한다.

- 절대 release `r`, 절대 deadline `d`, request TTL과 result-freshness limit.
- 현재 queue `Q`, 각 ready job의 enqueue order, priority, forecast cost `C_hat`.
- 임계 task의 알려진 주기 release forecast와 forecast identity.
- 선택적으로, 외부 계측에서 검증된 chain graph의 `chain_id`, `chain_instance_id`, ordered `edge_id`, producer/consumer identity, data-causality/dependence relation, edge release/dequeue/start/completion/delivery timestamp.
- affected chain마다 bounded downstream lower/upper estimate와 현재 remaining slack. 이 estimate들은 heterogeneous critical chains별로 독립적으로 유지하며, 실행시간의 hard bound나 WCET로 해석하지 않는다.
- 최근 calibrated response slack, miss, queue depth, in-flight 수, trace-loss 상태와 resource state.
- 정책 예산: 최대 lookahead window `L`, 최대 examined forecast `F_cap`, 최대 prediction work `P_cap`, algorithmic predictor step cap `predictor_step_cap`, decision-cost budget `B_dec`, defer cap `D_cap`, risk threshold `theta`, confidence threshold `theta_conf`, guard `g`.
- helper별 `chain_step_cap`, `confidence_step_cap`, `candidate_step_cap`, `ranking_step_cap`과 입력 크기 `Q_cap`, `V_cap`, `E_cap`은 별도 설정으로 정의하고 같은 단위의 누적 work budget과 함께 사전 고정한다. 단위가 다른 step 수와 wall time을 직접 더하지 않는다.

실제 chain ID, chain instance dependence/data-causality, edge timestamp가 모두 검증되지 않으면 chain feature를 사용할 수 없다. 그 경우 chain-only arm은 `UNAVAILABLE`로 기록하고 production safeguard는 보수적 no-chain fallback을 유지한다. 임의의 ID, timestamp, clock, causal edge 또는 chain estimate를 합성하지 않는다.

### 4.2 2단계 게이트

PCAS는 매 dispatch decision마다 다음 순서로 실행되는 것으로 제안한다.

1. **값싼 현재 위험 게이트**: queue의 임박 deadline, TTL, 현재 backlog, active/in-flight 수, 최근 miss/stale, `C_hat + g`, 오래 defer된 job을 O(1) 또는 O(Q) 제한 스캔으로 계산한다. `risk >= theta`이면 lookahead를 열고, risk가 낮고 hysteresis 구간 안이면 baseline 선택을 반환한다.
2. **bounded lookahead**: 위험 threshold를 넘은 경우에만 `now`부터 `now+L` 안의 forecast를 검색한다. 미래 critical release의 conservative latest-start를 `d_f - (C_hat_f + g)`로 계산하고, 현재 후보를 실행했을 때의 finish와 큐/예약된 work를 비교한다. 예산을 다 쓰면 더 보지 않고 stale fallback으로 간다.

값싼 게이트가 낮은 위험이어도 request TTL 조건은 우회하지 않는다. `now >= request_ttl_expiry`인 queued job은 pre-dispatch `EXPIRED`로 종결한다. 이것은 source/result freshness 판정이 아니다. source freshness와 result freshness는 available한 source/result timestamp를 사용해 result delivery 시점에 평가하며, scheduling selection/fallback은 freshness를 TTL처럼 선제 만료시키지 않는다. freshness spec, timestamp 또는 clock이 unavailable이면 원자료와 identity를 보존하고 `UNKNOWN`으로 accounting한다. 이미 handler가 시작된 job은 PCAS가 interrupt, cancel, rollback, priority 변경을 하지 않는다.

### 4.3 confidence, stale fallback, bounded work

예측마다 `confidence`와 age를 함께 유지한다. confidence가 사전 선택 threshold 미만이거나 calibration version이 맞지 않거나 trace/clock loss가 있으면 예측을 신뢰하지 않는다. 이것은 safety guarantee가 아니라 보수적 정책 선택이다.

- confidence high, forecast fresh, budget 여유: bounded lookahead 결과 사용.
- confidence low 또는 stale: 가장 보수적인 fixed guard/EDF fallback 사용.
- prediction timeout 또는 `P_cap` 초과: 즉시 fallback하고 `PREDICTION_BUDGET_EXCEEDED` 기록.
- queue full, TTL 만료, invalid/cyclic graph: 각각 별도 admission/status reason으로 기록하고 다른 상태와 합산하지 않는다. queue-full은 현재 계약상 `CapacityReached` pre-admission rejection이며, admitted terminal `DROPPED`로 소급하지 않는다.

fallback은 숨은 재시도나 무제한 계산을 하지 않는다. hysteresis로 NORMAL/THROTTLE 상태를 두더라도 진입/복귀 threshold, minimum dwell, update rate를 holdout 전에 고정한다. `D_cap`을 넘은 queued job은 starvation 방지를 위해 deadline/oldest-defer rule로 선택한다. queue가 포화되면 새 release를 pre-admission `CapacityReached`로 기록한다. 향후 별도 accounting schema를 승인해 `REJECTED_PRE_ADMISSION/QUEUE_FULL`과 admitted terminal `DROPPED`를 함께 보고할 수는 있지만, 둘을 같은 terminal status로 변경하는 것은 제안일 뿐이다.

### 4.4 선택 규칙

위험이 없으면 해당 baseline의 selection order를 그대로 사용한다. 위험이 있으면 다음 우선순위를 제안한다.

1. TTL이 이미 만료된 queued job은 실행하지 않고 expire 처리.
2. `now + C_hat_candidate + g`가 임박 critical forecast의 conservative latest-start를 넘으면 해당 후보를 보류.
3. 보류하지 않은 후보 중 deadline 또는 configured cost-slack 순으로 선택하되 enqueue order로 tie-break.
4. 모든 후보가 위험하면 bounded wake 시각까지 wait하거나, `D_cap`을 넘은 oldest-defer job을 선택.
5. wait 후에는 새 decision을 다시 계산한다. running job은 건드리지 않는다.

이 규칙은 schedulability proof가 아니다. 비용 estimate와 guard가 실제 execution의 상한이 아니므로 “latest-start를 지켰다”는 계산상 선택일 뿐이다.

## 5. 명시적 의사코드

```text
PCAS_DECIDE(now, queue Q, critical forecasts F, state S):
    validate identities, absolute times, TTL, and graph metadata
    if invalid input or cyclic chain graph:
        record INVALID_INPUT
        return baseline_or_fail_closed()

    # Request TTL is a pre-dispatch expiry only.
    # Source/result freshness is evaluated at delivery, not here.
    expired = expire_queued_by_request_ttl(Q, now)
    if expired exists:
        record each EXPIRED/TtlExpiredBeforeWork with its JobId and reason
    if Q is empty:
        return NO_READY_WORK

    if running_work_exists():
        # No interrupt, cancel, or retroactive reschedule.
        keep running work unchanged

    budget = new_budget(F_cap, P_cap, B_dec, L, predictor_step_cap,
                        chain_step_cap, confidence_step_cap,
                        candidate_step_cap, ranking_step_cap)
    cheap = bounded_current_risk(Q, S, now, C_hat, guard, defer_cap, budget)
    if cheap.budget_exceeded or cheap.data_stale or cheap.confidence_low:
        record FALLBACK_STALE_OR_UNCERTAIN
        return select_baseline_with_defer_cap(Q)

    if cheap.risk < theta and not mandatory_guard_triggered(cheap):
        return select_baseline_with_defer_cap(Q)

    window = bounded_forecasts(F, now, now + L, budget.F_cap)
    if window.loss_or_timeout:
        record PREDICTION_BUDGET_EXCEEDED
        return select_conservative_fallback(Q)

    chain_context = UNAVAILABLE
    if validated_chain_metadata_available(Q, window, S):
        chain_context = bounded_chain_context(
            validated_chain_instances(Q, window, S),
            validated_dependence_and_data_causality,
            downstream_lower_upper_caps,
            remaining_slack_caps,
            budget.chain_step_cap,
            budget.P_cap,
        )
        if chain_context.budget_exhausted:
            record PREDICTION_BUDGET_EXCEEDED
            return select_conservative_fallback(Q)
    else:
        record CHAIN_METADATA_UNAVAILABLE
        # No fabricated chain IDs, clocks, edges, or downstream estimates.
        # Use the production-safe conservative no-chain path; chain-only is unavailable.

    threat = NONE
    for f in window in release_order:
        if budget_exhausted(budget):
            record PREDICTION_BUDGET_EXCEEDED
            return select_conservative_fallback(Q)
        confidence = calibrated_confidence(
            f, S, budget.confidence_step_cap, budget.P_cap)
        if confidence < theta_conf or f.is_stale:
            record STALE_FORECAST(f.id)
            return select_conservative_fallback(Q)
        chain_effect = unknown
        if chain_context is not UNAVAILABLE:
            chain_effect = chain_context.for_affected_chain_instance(f.chain_instance_id)
            # lower/upper downstream estimates and remaining slack are
            # heterogeneous estimates, not hard time bounds or WCET.
        latest = f.deadline - (f.C_hat + guard)
        if chain_effect is known:
            latest = conservative_chain_latest_start(latest, chain_effect)
        if candidate_queue_cannot_clear_before(
                Q, f, now, latest, budget.candidate_step_cap, budget.P_cap):
            threat = min_by_latest_start(threat, f)
        consume_prediction_budget(budget)
        if budget.exhausted:
            record PREDICTION_BUDGET_EXCEEDED
            return select_conservative_fallback(Q)

    if threat is NONE:
        return select_baseline_with_defer_cap(Q)
    allowed = []
    for q in Q:
        finish = bounded_add(now, q.C_hat + guard)
        if finish <= q.deadline and not conflicts_with(
                threat, finish, budget.ranking_step_cap, budget.P_cap):
            allowed.append(q)
        consume_candidate_budget(budget)
        if budget.exhausted:
            record PREDICTION_BUDGET_EXCEEDED
            return select_conservative_fallback(Q)
    if allowed is not empty:
        decision = bounded_rank(allowed, budget.ranking_step_cap, budget.P_cap)
        if decision.budget_exhausted:
            record PREDICTION_BUDGET_EXCEEDED
            return select_conservative_fallback(Q)
        return decision.selection
    if oldest_defer(Q, now) >= defer_cap:
        return oldest_defer_job(Q)
    return WAIT_UNTIL(min(threat.latest_start, oldest_defer_deadline(Q)))
```

모든 selection/fallback 경로는 request TTL만 pre-dispatch에서 적용하고, delivery 단계의 source/result freshness와 `VALID/STALE/UNKNOWN` accounting을 동일하게 유지한다. freshness가 unmeasured라고 해서 raw data나 release를 삭제하지 않는다. `baseline_or_fail_closed`의 실제 선택은 preregistration에서 고정한다. fail-closed가 job을 자동 삭제한다는 뜻은 아니며, terminal/admission accounting과 offered-release denominator를 유지해야 한다.

Freshness contract는 다음처럼 분리한다(PROPOSED). `request_ttl_expiry`는 dispatch 전 queue eligibility만 결정한다. `source_timestamp`와 `result_delivery_timestamp`가 available할 때 source age/result age를 delivery boundary에서 계산해 `VALID` 또는 `STALE`로 기록한다. timestamp/spec/clock이 없으면 `UNKNOWN`으로 기록하고 raw trace, result identity, offered-release 분모를 보존한다. PCAS의 baseline, stale fallback, risk-only, chain-unavailable path는 이 delivery-time freshness evaluator를 우회하거나 TTL처럼 사용하지 않는다.

## 6. 복잡도와 비용

다음은 **제안된 자료구조와 성공적인 bounded path에 대한 분석식**이지 측정값이나 WCET가 아니다.

- queue를 unsorted vector로 현재처럼 유지하고 cheap gate가 전체 queue를 훑으면 한 decision은 O(Q)이다.
- deadline/oldest-defer heap과 bounded aggregate를 유지하면 cheap gate 후보는 O(1) 또는 O(log Q)로 줄일 수 있으나 유지 비용과 stale invalidation 비용을 별도로 측정해야 한다.
- release forecast가 release 정렬 배열이고 range minimum segment tree/index라면 window 위치 검색은 O(log F)이고, examined forecast가 `K <= F_cap`개다.
- `bounded_chain_context`, `calibrated_confidence`, `candidate_queue_cannot_clear_before`, `conflicts_with`, `bounded_rank` 각각은 per-call `step_cap`/`P_cap`과 cumulative `B_dec`/`P_cap` budget counter를 소비해야 한다. 각 call은 `{steps_used, prediction_units_used, exhausted}`를 반환하고, 누적 counter가 소진되면 risk gate가 즉시 conservative fallback을 선택한다. wall-clock timeout은 synchronous call을 preempt한다고 보장하지 않는다.
- 현재 의사코드는 각 forecast에서 `candidate_queue_cannot_clear_before(Q, ...)`를 호출하고 각 후보를 ranking하므로, 후보 queue를 forecast마다 다시 검사하는 비용이 발생한다. 각 operation cap이 실제로 적용되는 **조건부** worst-case policy calculation은 **O(Q + log F + K*Q + K*(V_c + E_c) + R)**이며, `K <= F_cap`, `Q <= Q_cap`, `F <= F_cap`, `V_c <= V_cap`, `E_c <= E_cap`, `R <= ranking_step_cap` 및 각 helper의 step/prediction budget이 충족될 때만 유효하다. 즉 핵심 형태는 O(KQ + ...)이지 무조건적인 실행시간 bound가 아니다.
- per-call count와 decision 누적 count를 함께 기록한다: `forecast_examined`, `chain_steps`, `confidence_steps`, `candidate_checks`, `ranking_steps`, `prediction_units`, `decision_budget_used`, `budget_exhausted`. 이 count가 trace loss 또는 unavailable이면 unknown으로 남기며 zero로 대체하지 않는다.
- `O(Q + log F + K + V_c + E_c)`는 현재 설계의 비용이 아니다. 각 forecast에 대해 안전성을 보존하는 단일 precomputed queue summary가 충분하다는 것을 별도로 증명하고 실제로 유지할 때만 가능한 미래 최적화 표현이다. 그런 summary나 증명은 이 문서에 없다.
- chain DAG의 bounded topological traversal은 O(V_c + E_c)이고, PCAS는 `V_c,E_c` caps를 선언해야 한다. cyclic graph는 실행하지 않고 reject한다.
- 이 분석은 OS 스케줄러 지연, mutex 대기, allocator, page fault, clock 호출, predictor의 synchronous wall time 또는 handler 실행시간을 포함하지 않는다. 이를 WCET나 hard real-time bound로 바꾸지 않는다.
- 평균/normal path는 cheap gate가 threshold 아래에서 종료되는 O(Q) 또는 자료구조에 따른 O(log Q)라고만 기록한다. 실제 p50/p95/p99 own decision cost는 selected/WAIT/all denominator를 보완한 뒤 실험에서 측정해야 한다.

PCAS 계산량에 대한 hard bound, execution cost의 WCET, 또는 end-to-end deadline 보장은 선언하지 않는다. 특히 synchronous expensive predictor는 시간 cap이 만료되었다고 현재 호출을 preempt할 수 없다. 따라서 predictor에는 algorithmic step/work cap을 적용하고, 그것만으로 중단할 수 없는 predictor는 bounded-overhead를 측정한 cancellable isolated worker로 격리하는 대안만 허용한다. worker isolation overhead, cancellation latency와 residual work를 실제로 측정하기 전에는 hard time cap이나 hard real-time을 가정하지 않는다. prediction cost가 critical tail을 악화할 가능성도 primary 결과에 포함한다.

## 7. Chain 측정과 원인 귀속

### 7.1 현재 결손

현재 trace는 enqueue/dequeue/start/completion/terminal과 decision/wait event를 보존하지만, 여러 서비스·프로세스·transport를 가로지르는 실제 edge identity와 edge timestamp가 없다. 따라서 지금 자료에서 end-to-end response를 복원하거나 특정 queue/IPC/handler를 원인으로 귀속하지 않는다.

### 7.2 향후 계측 제안

각 source release에는 `chain_id`, `chain_instance_id`, `edge_id`, producer sequence, consumer sequence를 불변으로 부여한다. 각 edge에서 다음 timestamp를 독립 필드로 남긴다.

`source_release`, `transport_send`, `transport_receive`, `queue_enter`, `dispatch_decision_start/end`, `work_start`, `work_complete`, `result_delivery`.

누락·중복·out-of-order·clock domain 불일치는 success로 보간하지 않는다. `chain_complete`, `chain_partial`, `chain_unattributed` 분모를 분리한다. time sync uncertainty와 measurement overhead도 별도 측정한다. end-to-end critical tail은 `result_delivery - source_release`이고, work-completion latency는 별도 진단이다.

chain attribution은 PCAS가 chain을 만들었다는 증거가 아니라 관측된 상관 관계다. 인과 주장은 동일 workload의 intervention과 matched baseline, 그리고 queue/IPC/resource counter의 동시 evidence가 있을 때만 제한적으로 검토한다.

## 8. 경쟁적 공정성 통제와 비교 arm

모든 arm은 동일한 admission queue, 동일한 trace schema, 동일한 offered jobs/releases, 동일한 service/model/input/output semantics, 동일한 queue capacity, worker count, hardware, power/clock/thermal 조건, seed mapping, run order 파일과 calibration split을 사용한다. 정책 외의 변경은 별도 ablation으로 분리한다.

필수 arm은 다음과 같다.

1. `EDF`: 강한 user-space EDF baseline.
2. `fixed-guard`: 이미 있는 fixed lookahead guard.
3. `release-EDF/cost-slack`: 이미 있는 release-aware EDF 및 cost-slack 경로. admission semantics가 같지 않으면 명시적으로 별도 비교로 표시한다.
4. `PCAS`: cheap risk gate + threshold-triggered bounded lookahead + confidence/stale fallback + defer cap.
5. `always-lookahead`: threshold 없이 매 decision lookahead.
6. `risk-only`: cheap risk gate만 사용하고 future chain/lookahead 없음.
7. `chain-only`: 검증된 chain feature만 사용하고 cheap risk-only arm과 분리. chain metadata가 없으면 `UNAVAILABLE`로 기록하며, metadata를 합성해 실행하지 않는다.
8. `no-fallback`: 예측 stale/low-confidence 때 보수적 fallback을 하지 않는 **simulation-only ablation/negative control**. production safeguard에는 사용하지 않는다.

`FIFO`, static priority와 **tuned fixed-inference-rate grid/Pareto frontier**는 admission variant(PCAS, risk-only, chain-only, no-fallback의 비교에 해당하는 경우)의 필수 baseline이다. rate grid는 calibration에서만 선택하고, fixed-rate arm은 같은 admission queue, resource load, newest-valid-first replacement, bounded queue, TTL/freshness semantics, offered jobs와 seed mapping을 사용한다. arbitrary bad fixed rate가 아니라 feasible Pareto frontier를 비교한다. per-job admission과 same-release-batch admission은 서로 다른 연구 요인으로 분리하고, 한 결과를 다른 의미의 arm과 합치지 않는다. 이 baseline은 admission의 resource-matched control이지 실제 GPU task의 측정 baseline을 의미하지 않는다. 현재 실제 GPU task baseline이 없으므로 GPU contention/AI task 개선을 주장하지 않으며, 별도 resource-matched GPU baseline이 마련되기 전까지 GPU 결과는 `UNAVAILABLE`이다.

## 9. 측정 지표와 분모

주요 KPI는 baseline profiling 후, final holdout을 열기 전에 하나를 선택하고 frozen preregistration에 기록한다.

- critical valid-result-delivery response의 p50/p95/p99 및 absolute units.
- unique released jobs 중 absolute deadline 이전 valid result가 없는 service deadline miss count/rate. denominator는 모든 offered releases다.
- AI Goodput: preregistration에 고정한 active measurement window의 wall-clock seconds당 freshness limit 안에 도착한 unique valid inference results. Window는 `measurement_start_ns`와 `measurement_end_ns`를 명시하고 warmup을 제외한다. start 이후 cutoff 이전에 delivery된 valid result만 numerator에 포함하며, cutoff 뒤 drain으로 도착한 result는 별도 `drain_after_cutoff`로 기록하고 primary numerator에는 포함하지 않는다. rejected input, request-TTL expiry, late delivery, stale, unknown freshness는 numerator에서 제외하되 각각 별도 count/denominator로 보고한다. window가 0초이거나 start/end가 invalid하거나 run이 blocked이면 Goodput을 0으로 나누지 않고 `UNAVAILABLE/INVALID_WINDOW`로 보고한다.
- decision own cost p50/p95/p99: decision start부터 decision complete까지. prediction/trace overhead를 포함하고 handler 실행시간과 섞지 않는다.
- end-to-end critical tail p50/p95/p99: chain complete 표본만 별도로, partial/unattributed 분모도 보고.
- `COMPLETED_ON_TIME`, `LATE`, `DROPPED`, `EXPIRED`, `UNFINISHED_AFTER_DRAIN` terminal counts.
- queue-full, handler failure, stale, unknown freshness, prediction timeout, trace loss와 clock failure.
- offered/admitted/completed 및 result freshness/Age of Information.
- class별 starvation, queue depth, in-flight, CPU/GPU/resource/thermal 상태. 현재 defer 값은 actual-release age이므로 first-policy-defer starvation metric으로 보고하지 않는다.

deadline miss는 terminal count를 더해서 계산하지 않는다. 한 release는 최대 한 번만 miss에 기여한다. dropped/expired/freshness-stale는 각각 terminal outcome으로 남기며 miss와 별도 차원이다. 모든 결과는 units, numerator, denominator, unavailable count, saturation 상태와 함께 제시한다. Goodput은 고정 active wall-clock window와 `measurement_start_ns`/`measurement_end_ns`/cutoff/drain 규칙을 반드시 함께 제시한다.

예측 비용이 증가해 critical p99가 나빠지면 goodput이 좋아도 성공으로 포장하지 않는다. baseline miss가 0이면 상대 감소율을 계산하지 않고 절대 차이와 infeasible/indistinguishable 상태를 보고한다. `no-fallback`은 이 trade-off를 드러내기 위한 simulation-only ablation이며, 실제 운용 경로는 stale/unknown/timeout에 대해 conservative fallback을 유지한다.

## 9.1 EVIDENCE: 현재 instrumentation의 측정 한계

`attach_dispatch_events`는 WAIT event의 형식과 timestamp 순서를 검사하지만, selected event만 해당 job record의 `decision_started_ns`, `decision_completed_ns`, `decision_duration_ns`에 연결한다. 따라서 현재 `runtime_baseline_output.cpp`의 decision p50/p95/p99는 selected-only 분포다. WAIT의 policy decision cost, wait duration, requested wake-to-resume interval을 포함한 full decision denominator로 해석하지 않는다.

PCAS 연구를 시작하기 전에 다음을 별도 구현·검증해야 한다(PROPOSED).

1. WAIT를 selected와 별도 event row로 보존하고, `decision_started_ns`, `decision_completed_ns`, `requested_wake_ns`, `actual_resume_ns`, wake reason을 모든 decision event에 연결한다.
2. selected-only, WAIT-only, all-decision의 세 denominator와 각각의 p50/p95/p99를 분리 출력한다. `NoReadyIdle`은 policy WAIT와 별도 분모로 유지한다.
3. WAIT 0개, WAIT 여러 개, spurious wake, timeout wake, trace loss fixture를 추가하고 selected-only p99가 full p99로 잘못 재사용되지 않는지 테스트한다.

그 전까지는 own decision cost를 `selected-decision cost (incomplete)`로만 보고하며 full decision overhead, PCAS overhead 또는 overhead 개선을 주장하지 않는다.

## 9.2 EVIDENCE: 실행 중단과 clock-failure blocker

현재 handler는 synchronous `ServiceHandler`이고 timeout/cancel 또는 cooperative stop 계약이 없다. `stop()`은 worker thread를 join하므로 non-returning 또는 과도하게 느린 synthetic handler가 있으면 stop, drain, benchmark 종료가 무기한 지연될 수 있다. 이것은 단순한 production limitation이 아니라 안전·benchmark blocker다. 현재 prototype의 handler return을 transport 결과나 bounded completion으로 해석하지 않는다.

후속 fixture는 다음을 요구한다(PROPOSED).

- bounded synthetic handler, deliberately slow handler, non-returning handler를 분리한 host-only test.
- benchmark watchdog와 explicit `UNFINISHED_AFTER_DRAIN/STOP_TIMEOUT` 상태를 정의하되, worker를 강제로 죽이거나 이미 실행 중인 work를 interrupt할 수 있다고 가정하지 않는다.
- timeout/cancel을 도입하더라도 handler API와 실제 cancellation cooperation을 먼저 설계하고, cancellation latency와 residual work를 측정한다.

이 correction과 fixture가 없으면 PCAS는 production safety mechanism도, stop-complete benchmark harness도 아니다. 이를 보완하기 전에는 handler completion에 대한 per-identity 보존이나 hard timing을 주장하지 않는다.

## 9.3 EVIDENCE: clock failure와 identity conservation

`invalidate_clock_locked`는 clock failure 시 queued/active 개수를 `unfinished_after_drain`에 반영하고 queue를 clear할 수 있지만, clear된 각 `JobId`에 terminal outcome row를 남기지 않는 현재 경로가 있다. 따라서 `released == completed + late + dropped + expired + unfinished` 같은 per-identity conservation은 clock-failed run에서 성립한다고 가정할 수 없다.

연구 전 correction은 다음을 요구한다(PROPOSED).

1. clear 대상 queue와 active work의 모든 identity를 별도 `UNFINISHED_AFTER_DRAIN/CLOCK_FAILED` terminal ledger에 기록하거나, 기록 불가능한 경우 명시적인 `identity_unresolved` 목록과 denominator를 만든다.
2. queued, active, already-terminal identity가 중복 기록되지 않는 exactly-once test를 추가한다.
3. clock-failed run을 policy comparison, miss-rate ranking, per-identity conservation 분석에서 차단하고, 기존 실패/old record는 수정·삭제·재해석하지 않는다.

이 correction이 통과하기 전에는 clock failure가 없는 정상 fixture 외의 연구 결과에서 identity conservation을 사용하지 않는다.

## 9.4 EVIDENCE: defer semantics와 starvation

현재 `runtime.cpp`는 `DispatchCandidate.deferred_since_ns`에 `actual_release_ns`를 전달하고, `runtime_policy.cpp`는 여기에 `max_defer_ns`를 더해 cap을 판단한다. 이는 실제로 policy가 처음 defer한 시각을 기록하는 것이 아니다. 따라서 현재 결과의 defer cap은 release 이후 경과시간에 대한 보수적 proxy이지, “first policy defer 후 starvation age”의 관측값이 아니다.

후속 구현에서는 queued job이 처음 policy WAIT/defer된 decision에서 `first_deferred_ns`를 한 번만 기록하고, 실제 선택·재시작·terminal 전환 시까지 보존하는 field를 제안한다. 재입력, spurious wake, batch admission은 별도 event로 남겨 중복 defer를 만들지 않는다. 새 field와 함께 first-defer age, release age, total wait, policy WAIT 횟수를 분리한 fixture를 추가한다.

그 전까지 per-class starvation은 측정 가능한 관측 결과일 뿐 cap의 보장이나 starvation-free 증명이 아니다. `oldest-defer` 선택도 실행 중인 nonpreemptive handler, clock loss, queue rejection을 해결하지 않는다.

## 10. 현재 실행 가능 범위와 구현 milestone

현재 runtime enum/CLI에는 FIFO, static priority, EDF, fixed lookahead guard, release-EDF, release-cost-slack의 **6개 policy만** 있다. PCAS, `always-lookahead`, `risk-only`, `chain-only`, `no-fallback`은 현재 runnable arm이 아니며, 문서의 비교 목록을 실제 benchmark 결과로 읽어서는 안 된다.

구현은 다음 순서의 별도 work item으로 제안한다(PROPOSED, 코드 변경은 이 문서에서 하지 않는다).

1. `sdv-integration/src/runtime.cpp`, `runtime_policy.cpp`, `runtime_forecast_index.cpp`, `runtime_admission.cpp`: first-defer field, bounded PCAS selector, stale/fallback state, prediction budget, admission/status accounting의 contract를 설계한다. 기존 release-aware policy의 의미와 old run을 변경하지 않는 opt-in 경로여야 한다.
2. `sdv-integration/tools/runtime_baseline_collection.cpp` 및 `runtime_baseline_output.cpp`: WAIT/selected/all decision event schema와 세 denominator를 분리한다. selected-only 기존 산출물은 보존하고 새 schema의 version을 명시한다.
3. `sdv-integration/tests/runtime_*_tests.cpp`: WAIT accounting, slow/non-returning handler watchdog fixture, clock-failure per-identity ledger, first-defer semantics, queue-full pre-admission semantics, cyclic graph, stale fallback, budget cap, starvation observation을 각각 negative test로 추가한다.
4. `sdv-integration/tools/runtime_baseline_options.cpp`와 manifest/runner: 새 policy arm이 실제로 실행 가능해진 뒤에만 preregistration에서 arm 이름·config hash·seed mapping을 freeze한다. 그 전에는 planned/unavailable로 표시한다.

cross-track handoff는 versioned sanitized schema로만 제안한다. runtime이 E/E의 CFGR에 온라인 decision이나 topology를 밀어 넣지 않는다. `runtime_to_ee_offline_v1` work item은 `chain_id/edge_id`, topology/placement version, queue/transport/work intervals, policy version, uncertainty, trace-loss, privacy classification, source/config hash, run ID를 포함한 **offline-only** artifact와 acceptance test를 정의해야 한다. CFGR은 이 artifact를 검증·교차 분석하는 수동/offline 소비자일 뿐이고, PCAS predictor나 차량 runtime에 자동 배포하지 않는다. owner/lead가 schema와 handoff를 승인하기 전에는 runtime→EE calibration을 실행하지 않는다.

## 11. 실험 단계와 통계

### 11.1 기능 fixture

먼저 host-only deterministic fixture로 다음을 검증한다.

- threshold 아래에서 lookahead가 호출되지 않는지.
- threshold 초과에서 `F_cap/P_cap/B_dec/predictor_step_cap`를 넘지 않는지.
- stale, low confidence, trace loss, slow predictor가 fallback을 선택하는지.
- running work가 interrupt/cancel되지 않는지.
- queue full pre-admission rejection, TTL expiry, cyclic DAG, duplicate/missing edge identity가 각각 명시된 admission/status/terminal record를 남기는지.
- request TTL은 dispatch 전에만 만료시키고, source/result freshness는 delivery에서 `VALID/STALE/UNKNOWN`으로 평가하며, timestamp 미측정/unknown result와 raw trace를 drop하지 않는지.
- defer cap이 starvation을 막고 tie-break가 재현 가능한지.
- offered-release, miss, terminal, freshness 분모가 서로 섞이지 않는지.

이 fixture는 기능 및 accounting 증거이지 성능, WCET 또는 hard-real-time 증거가 아니다.

### 11.2 AGX serial comparison

기능 fixture 후 Jetson AGX Orin에서 serial paired run을 수행한다. JetPack/L4T, kernel, compiler, CUDA/TensorRT, nvpmodel, clocks, CPU/GPU affinity, thermal state, power mode, warmup, OS 조건과 raw trace를 freeze하고 기록한다. 각 arm은 같은 offered jobs와 seed mapping을 사용하며 order는 holdout을 열기 전에 balanced/randomized로 생성한다.

현재 strict isolation study가 `EACCES`로 막힌 사실은 그대로 보존한다. 새 비교는 승인된 isolation policy와 새 preregistration/new holdout 없이는 시작하지 않는다. 약한 cooperative alternative를 strict isolation과 같은 증거로 합치지 않는다. privilege, sudoers, kernel, global power/clock/security setting을 이 문서가 변경하거나 요청하지 않는다.

최소한 각 조건의 paired replicates, warmup, order, 실패·denial·partial bundle을 모두 보존한다. 정규성 가정 없이 paired bootstrap 또는 사전에 정한 permutation/cluster method를 사용하고, p50/p95/p99의 uncertainty interval을 보고한다. bootstrap 단위는 job이 아니라 run/block이어야 하며, 반복 run 간 상관을 무시하지 않는다. CI와 bootstrap의 단위, seed mapping, saturation 조건, unavailable 값, drop/expired/freshness 분모를 명시한다.

### 11.3 선택과 holdout

threshold, guard, lookahead, confidence, defer cap, prediction budget, fallback rule은 training/calibration partition에서만 선택한다. validation에서 한 번 고정하고 final holdout을 결과를 본 뒤 조정하지 않는다. holdout에서 좋은 arm을 고르기 위해 threshold·workload·deadline·denominator·terminal semantics를 바꾸지 않는다.

## 12. 안전·보안·고장 처리

- **예측 오차**: calibrated quantile+margin을 사용하되 WCET라고 부르지 않는다. low confidence/stale는 conservative fallback; calibration drift는 배포가 아니라 offline review 신호다.
- **trace loss**: loss를 zero나 clean state로 대체하지 않고 unknown/unavailable로 기록한다. chain metric과 policy decision을 임의로 backfill하지 않는다.
- **false chain attribution**: 불변 identity와 complete/partial/unattributed 분리를 요구한다. 원인이 확인되지 않으면 correlation으로만 보고한다.
- **cyclic DAG**: topological validation 실패로 reject한다. 자동 cycle breaking이나 임의 순서를 사용하지 않는다.
- **queue full/overload**: 현재 queue-full은 `CapacityReached` pre-admission rejection이다. offered denominator에는 남기되 admitted terminal `DROPPED`와 합산하지 않는다. 새 `REJECTED_PRE_ADMISSION` accounting과 terminal accounting은 별도 contract/test로 제안한다.
- **synchronous handler/stop**: 현재 timeout/cancel이 없고 stop join이 handler 반환을 기다릴 수 있으므로 안전·benchmark blocker다. bounded synthetic handler, slow/non-returning handler, watchdog와 explicit unfinished/stop-timeout fixture를 먼저 추가한다. 이를 통과하기 전 production timeout/cancellation 또는 completion guarantee를 주장하지 않는다.
- **clock failure ledger**: 현재 clock failure가 queue를 clear하면서 per-identity terminal row를 남기지 않을 수 있다. correction 전에는 affected run의 identity conservation, miss ranking, policy comparison을 차단하고 기존 실패 기록을 보존한다.
- **slow prediction**: predictor에는 algorithmic step cap을 적용하거나 bounded-overhead cancellable worker 경계를 사용한다. synchronous predictor 자체는 wall-clock timeout으로 preempt할 수 없으므로, `B_dec/P_cap` 초과를 hard timing guarantee로 부르지 않고 측정된 overhead와 residual work를 기록한 뒤 conservative fallback한다.
- **starvation**: 현재 defer timestamp는 actual release이므로 first-policy-defer age가 아니다. 새 `first_deferred_ns` 계측 후 per-class starvation을 측정하며, 관측값을 starvation-free 보장으로 부르지 않는다.
- **privacy**: 실제 차량, actuator, production identity, 개인 데이터, 민감한 host/process 세부정보를 사용하지 않는다. sanitized synthetic signal과 isolated local testbed만 사용한다. trace의 보존기간·접근권한·민감도 분류를 manifest에 기록한다.
- **trace poisoning/forgery**: forged chain ID, edge ID, timestamp, dependence 또는 resource sample이 predictor를 오도할 수 있다. source/config/schema version, integrity digest, producer identity와 monotonic sequence를 검증하고, 검증 실패는 unknown으로 격리한다. 이는 실험 입력 무결성 통제이지 security proof가 아니다.
- **resource exhaustion/OOM**: oversized chain, forecast, trace, queue 또는 adversarial metadata가 memory/CPU를 고갈시킬 수 있다. 모든 입력·trace·graph·prediction buffer에 count/byte caps와 reject accounting을 두고, OOM/allocator failure를 성공·clean run으로 처리하지 않는다. 이 cap도 DoS 방어 또는 security guarantee가 아니다.
- **security boundary**: PCAS는 safety/security isolation이나 ASIL, host-wide reservation, foreign-UID 배제, denial-of-service 방어를 제공하지 않는다. bounded work는 계산량 실험 계약이지 보안 보장이 아니다. 현재 PR/failed-holdout과 inconclusive security-review 상태를 보존하며, 이 문서는 security validation을 암시하지 않는다.

## 13. 장기 분석: runtime에서 E/E로, 배포하지 않음

장기적으로 runtime trace에서 얻은 chain·queue·resource 관측을 P1 E/E architecture의 offline causal calibration에 사용할 수 있다. 후보 분석은 다음 순서다.

1. 완전한 chain identity와 timestamp 품질을 검사하고, partial/lost/clock-uncertain 표본을 분리한다.
2. topology, placement, IPC path, worker policy를 intervention 변수로 고정·변경한 matched trace만 사용한다.
3. queueing, transport, work, resource contention을 분해하는 offline model을 calibration하고 held-out trace에서 drift를 검사한다.
4. 검증된 관측 요약을 E/E의 자원 수요·통신 비용 시나리오로 변환해 기존 배치와
   CFGR 후보를 오프라인 비교한다. PCAS predictor 입력 후보로의 활용은 별도
   분석이며, 양쪽 모두 final holdout 전에 변환과 threshold를 고정한다.
5. drift, rollback, model version mismatch가 발견되면 이전 검증된 offline model 또는 보수적 fixed baseline으로 rollback한다.

이 과정은 연구용 offline causal calibration이며 차량 runtime, ECU placement, production admission 또는 safety controller에 자동 배포하지 않는다. 어느 모델도 WCET 또는 hard guarantee로 승격하지 않는다.

## 14. 선행 연구와 겹침 경계

다음 문헌은 관련 scheduling, chain reaction-time/data-age 또는 resource-aware scheduling의 근거로 사용한다. PCAS는 이들을 재명명해 독창성을 주장하지 않는다.

- Ekelin, **Clairvoyant Non-Preemptive EDF Scheduling**: https://doi.org/10.1109/ECRTS.2006.7
- Lee & Lee, **Limited Non-Preemptive EDF Scheduling for a Real-Time System with Symmetry Multiprocessors**: https://doi.org/10.3390/sym12010172
- Günzel et al., **On the Equivalence of Maximum Reaction Time and Maximum Data Age for Cause-Effect Chains**: https://doi.org/10.4230/LIPIcs.ECRTS.2023.10
- Casini et al., **Response-Time Analysis of ROS 2 Processing Chains Under Reservation-Based Scheduling**: https://doi.org/10.4230/LIPIcs.ECRTS.2019.6
- **Uncertainty-Aware Resource Allocation for Multi-Path Programs with In-Kernel Predictions** (MPORA): https://doi.org/10.4230/LIPIcs.ECRTS.2026.17
- Choi, Karimi & Kim, **Chain-Based Fixed-Priority Scheduling of Loosely-Dependent Tasks**: https://doi.org/10.1109/ICCD50377.2020.00109; primary PDF https://intra.ece.ucr.edu/~hyoseung/pdf/iccd20_latency.pdf

CEDF는 Ekelin의 **Clairvoyant Non-Preemptive EDF Scheduling**으로, 알려진 실행시간을 이용하는 비선점 EDF scheduling 문제를 다룬다. PCAS는 이를 재명명하지 않으며, 현재 runtime의 forecast cost는 설정/추정 입력일 뿐 clairvoyance나 WCET가 아니다. LCEDF는 Lee & Lee의 **Limited Non-Preemptive EDF Scheduling for a Real-Time System with Symmetry Multiprocessors**로, 대칭 multiprocessor의 제한된 비선점 EDF 문제를 다룬다. PCAS의 현재 범위는 단일 프로세스, 단일 worker user-space queue dispatch이며 multiprocessor EDF나 OS scheduling 정책이 아니다. 두 문헌 모두 PCAS의 chain-instance data-causality path, conservative unknown fallback, existing admission-option comparison을 자동으로 제공한다고 해석하지 않는다. 이 차이는 성능 우월성 주장이 아니라 비교 범위와 prior-art overlap의 명시다.

문헌의 deadline ordering, chain age/reaction-time, resource-aware 또는 lookahead 아이디어와 겹치는 부분은 prior-art overlap으로 표시한다. 본 설계에서 주장할 수 있는 독립 기여 후보는 AGX-first의 재현 가능한 matched protocol, 실제로 관측된 bottleneck에 한정한 bounded admission 조합, 그리고 failure/unknown/freshness/decision-cost를 포함한 검증 방법의 조합뿐이다. 이것도 측정과 독립 review 전에는 `PROPOSED`다.

직접적인 비동기 chain scheduler 비교도 포함한다. Choi et al.은 loosely-dependent task chain을 fixed-priority로 스케줄하는 chain-based 접근이며, PCAS의 chain identity/dependence 입력과 overlap된다. ECRTS cause-effect-chain 및 Casini 연구는 reaction time, data age, processing-chain 분석과 chain scheduling 가정을 다루며, PCAS의 end-to-end/age 지표 선택과 겹친다. Ekelin/LCEDF는 clairvoyant 또는 limited non-preemptive EDF 문제와 겹치지만, 현재 PCAS runtime의 설정 cost는 clairvoyant execution time이 아니며 단일 user-space worker는 해당 multiprocessor 모델이 아니다. MPORA는 in-kernel prediction을 포함한 multi-path resource allocation과 겹치므로 predictor/resource-allocation을 독창적인 PCAS 요소로 주장하지 않는다. 이 비교들은 component overlap과 비동일한 실행 모델을 밝히는 것이며, PCAS novelty나 superiority claim이 아니다.

## 15. 결론 기준과 중단 기준

다음 조건을 모두 만족하기 전에는 PCAS를 성능 개선으로 결론내리지 않는다.

- 실제 bottleneck과 counter-hypothesis가 관측·기록됨.
- 같은 admission semantics의 강한 baseline과 fair matched workload가 있음.
- own decision cost와 end-to-end critical tail을 포함한 frozen KPI가 있음.
- 모든 offered releases, drops, expired, freshness, trace loss, saturation을 분리한 분모가 있음.
- training/validation에서만 tuning하고 독립 holdout을 보존함.
- 반복·CI/bootstrap 단위와 AGX 실행 조건이 재현 가능함.
- 실패 arm, blocked isolation, negative result와 residual unknown이 보존됨.

PCAS가 EDF/fixed-guard/release-aware/cost-slack보다 낫지 않으면 더 복잡한 predictor를 추가하지 않고 표준 baseline을 선택한다. 현재 문서는 코드 변경, holdout 승인, benchmark 실행, security policy 변경 또는 배포 승인을 하지 않는다.

## 16. EVIDENCE: 보존·보안·재개 금지 경계

- 기존 PR #5와 관련 local `NOT_SYNCED` source/evidence, corrected exploratory run, blocked calibration, failed strict-isolation holdout은 immutable historical evidence로 보존한다. 이 문서는 어느 PR도 merge/close하지 않고, old run을 재개하거나 새 결과와 pool하지 않는다.
- `EACCES` strict scan 실패와 full multi-metric holdout blocked 상태는 새 preregistration과 새 holdout 없이는 변경하지 않는다. weaker cooperative condition을 strict condition의 성공이나 동등한 security evidence로 표시하지 않는다.
- trace poisoning, forged chain metadata, trace loss, OOM/resource exhaustion은 실험 threat model로 기록하지만 PCAS가 security control 또는 security proof를 제공한다고 주장하지 않는다. source/config/schema digest와 privacy classification을 남기되 실제 vehicle, actuator, production identity와 개인 정보는 사용하지 않는다.
- 이 문서의 모든 새 selector, instrumentation correction, handler fixture, accounting schema와 runtime-to-EE handoff는 `PROPOSED`다. 실제 구현·benchmark·AGX 실행·old data 수정은 이 문서의 산출물이 아니다.
