# Runtime-to-E/E offline integration research charter

상태: `PROPOSED`, 2026-12-29. 구현, 온라인 feedback, 차량·ECU 실측,
성능 개선, 실시간 보장, 안전성 또는 독창성을 주장하지 않는다. 이 문서는
공개 가능한 sanitized synthetic AGX 연구 설계이며, owner 승인 전의 제안이다.

## 1. 연구 질문: 세 트랙을 하나의 오프라인 경계로 연결하기

이 문서는 다음 세 연구 트랙을 연결하되 서로의 결과를 과장하지 않는 방법을
정의한다.

1. **EE CFGR**: E/E mapping의 violation/resource/route dependency feedback이
   동일한 bounded search 예산에서 feasible incumbent와 objective/time Pareto를
   개선하는가. CFGR은 현재 구현되지 않은 연구용 제안이다.
2. **SDV PCAS**: user-space queue의 risk/lookahead/chain-aware dispatch가
   동일 offered workload에서 valid-result tail과 miss/goodput trade-off를
   개선하는가. PCAS는 현재 구현되지 않은 정책이며 현재 runtime 정책을 PCAS로
   재명명하지 않는다.
3. **장기 runtime bottleneck -> EE architecture**: runtime trace에서 확인 가능한
   queue/worker/resource/path 관측을 E/E scenario envelope의 입력으로 바꾸어,
   placement와 link/resource constraint의 후보를 오프라인에서 재평가할 수 있는가.

핵심 경계는 **runtime이 E/E solver나 topology를 온라인으로 제어하지 않고**,
versioned artifact를 만들어 사람이 승인한 오프라인 replay가 기존 E/E model을
검증·교정하는 것이다. `runtime_to_ee_offline_v1`은 아직 구현된 공통 contract가
아니다.

## 2. 현재 증거와 명시적 미지수

### 2.1 보존해야 하는 EE 증거

- E/E V7은 frozen `four_incremental` assignment와 paired frozen local
  assignment를 fresh 5개 synthetic block에서 replay한 결과다. 10/10이
  evaluable/feasible였고 exact median objective reduction은
  `27721/1429031 = 1.9398459515%`였다.
- 이 `1.93984595%`는 **fixed-assignment objective transfer**다. CFGR runtime
  speedup, algorithm-speed comparison, generalization, global optimum 또는
  telemetry benefit으로 재해석하지 않는다.
- CFGR의 violation incidence, resource incidence, route dependency는 아직
  미측정 연구 신호다. 기존 full validator가 반환한 상태를 feasible로 바꾸거나,
  score가 낮다는 이유로 후보를 unsound prune하지 않는다.

### 2.2 보존해야 하는 SDV/runtime 경계

- 현재 runtime은 하나의 프로세스 안의 non-preemptive user-space worker다.
  measured IPC transport, 독립 ECU 경계, cross-process scheduling delay,
  preemption 또는 실행 중 작업 취소가 없다.
- queue trace와 dispatch/wait telemetry는 일부 존재하지만 실제 end-to-end
  chain의 검증된 `chain_id`, `edge_id`, edge별 timestamp, clock uncertainty와
  IPC/path 비용은 없다.
- 현재 비용·forecast 값은 실행 WCET가 아니라 설정 또는 추정 입력이다.
  configured jitter, guard, deadline, defer cap을 empirical bound로 쓰지 않는다.
- trace-off의 no-ready telemetry, trace loss, missing chain/path, clock failure는
  0 또는 clean state가 아니라 `UNKNOWN`/`UNAVAILABLE`/reject 후보로 남긴다.

따라서 이 charter의 입력은 **sanitized synthetic AGX trace와 측정 가능하거나
명시적으로 unknown인 요약량**뿐이다. 물리 차량, actuator, 실제 사용자 식별자,
실제 ECU 독립 timing은 범위 밖이다.

## 3. 정확한 문제 정의와 측정 가능성

### 3.1 문제

각 offline sample `s`는 하나의 offered workload/scenario와 runtime trace 요약을
나타낸다. 이 sample에서 다음을 해야 한다.

1. runtime queue/worker 관측을 provenance와 uncertainty를 보존한 EE constraint
   envelope로 변환한다.
2. envelope를 기존 E/E model의 CPU, memory-capacity, link/traffic 등의 **이미
   정의된 constraint 단위**에 넣는다.
3. 기존 solver와 optional guided solver가 동일 scenario/workload에서 feasible,
   rejected, unknown, limit 결과를 내도록 한다.
4. 결과를 다음 unseen evaluation partition에서만 평가한다.

목표는 “runtime telemetry가 architecture를 자동 결정한다”가 아니다. 목표는
`offline telemetry-derived envelope`가 static synthetic envelope보다 holdout의
constraint violation 설명력 또는 feasible Pareto를 개선하는지, 추가 overhead와
missing-data reject를 포함해 검증하는 것이다.

### 3.2 허용되는 measured quantity

runtime trace에서 직접 또는 명시적 변환으로 방어할 수 있는 값만 사용한다.

| 관측/요약 | EE 입력 후보 | 한계 |
|---|---|---|
| queue depth, offered/admitted/completed/expired/dropped count | scenario별 workload rate, burst bucket, admission-loss envelope | workload trace의 관측 분포이며 worst-case나 차량 보장이 아님 |
| enqueue/start/complete/result-delivery interval | class별 observed response/freshness/miss envelope | wall queue/handler latency는 CPU demand가 아니며 WCET도 아님 |
| per-thread CPU time with validated platform calibration and units | class/node CPU demand bucket | per-thread CPU time이 없으면 CPU demand는 `UNKNOWN`; process busy/idle 또는 aggregate CPU load에서 per-job CPU를 추론하지 않음 |
| measured memory allocation/working-set 또는 명시된 memory counter | class/node memory capacity demand bucket | memory bandwidth와 capacity를 혼동하지 않음 |
| 검증된 transport/path byte counter | link traffic demand bucket | path/IPC가 없으면 link demand를 만들지 않음 |
| trace loss, clock uncertainty, missing identity | `UNKNOWN`, partial/unattributed, artifact reject | 값을 평균·0·보간으로 채우지 않음 |

`EMC%`, GPU/CPU utilization percentage 또는 다른 aggregate counter를 bytes,
per-task memory traffic, link load 또는 per-job CPU demand로 변환하지 않는다.
특히 EMC%와 memory bytes의 mapping을 발명하지 않는다. 독립 ECU의 clock, scheduling, bus timing, failure
domain이 측정되지 않았으면 EE model에 독립 ECU timing constraint를 추가하지
않고 `NOT_MEASURED`로 기록한다.

## 4. 완전한 offline dataflow

```text
sanitized SDV queue/worker trace
  -> schema + source/config hash byte-consistency check
  -> identity/clock/path/trace-loss audit
  -> temporal train/calibration/validation/holdout separation
  -> batch feature extraction using pre-holdout calibration only
  -> uncertainty-aware runtime summary
  -> scenario envelope (CPU/memory/link only if defensible)
  -> existing EE model + optional CFGR-guided search
  -> full EE validation / reject / unknown accounting
  -> paired report, provenance, immutable artifact index
```

### Stage A: 원본 trace와 공통 metadata

허용되는 public-safe artifact는 pseudonymous `run_id`/`trace_id`, synthetic
scenario class, sanitized function/node/link class token, observation time domain,
monotonic time bucket, calibration epoch, observation age, freshness TTL와 단위,
policy/model/schema version, trace-loss and uncertainty status, source/config hash,
retention expiry만 가진다. raw VIN/GPS, user identity, exact vehicle identifier,
actuator payload, private path, secret, unbounded raw trace는 금지한다.

`freshness_ttl`은 관측값이 모델 입력으로 유효한 논리적 기간이고,
`retention_expiry`는 public-safe artifact를 삭제해야 하는 보존기간이다. 둘을
혼합하지 않는다. TTL의 단위와 monotonic/clock domain이 observation time domain과
호환되고 calibration epoch와 비교 가능한지 사전 등록한다. TTL 초과는 명시적
`STALE` outcome이며, clock domain이 invalid하거나 age를 계산할 수 없으면
`UNKNOWN_CLOCK`/`UNKNOWN`으로 기록한다. TTL 단위, clock compatibility, stale rule은
holdout 전에 freeze하고 holdout trace를 본 뒤 바꾸지 않는다.

### Stage B: 검증과 reject

각 artifact의 schema allowlist, version, digest의 byte-consistency, bounded
size/cardinality, monotonic sequence, duplicate identity와 timestamp order를
검사한다. digest/SHA hash는 신뢰된 원본과의 byte consistency를 확인할 뿐,
source authenticity나 authenticated provenance를 증명하지 않는다. 인증된
provenance는 현재 구현·검증되지 않았으며, 향후 별도 cryptographic
authentication 설계가 승인·구현될 때까지 미검증으로 표시한다. 다음은 값으로
복구하지 않고 reject 또는 `UNKNOWN`으로 격리한다.

- chain/edge identity missing, duplicate, cyclic 또는 out-of-order;
- clock domain mismatch, uncertainty가 사전 등록 cap 초과;
- IPC/path metadata missing;
- trace loss가 sample의 required field를 덮음;
- source/config/model version mismatch;
- digest mismatch/byte inconsistency, duplicate replay, oversized input.

reject된 sample은 분모에서 숨기지 않는다. `offered`, `admitted`, `usable`,
`partial`, `unattributed`, `rejected`, `unknown`을 별도 count로 보고한다.

### Stage C: batch temporal feature extraction

시간 순서를 보존하는 batch에서만 feature를 만든다. `train`에서 후보 transform을
학습하고 별도 `calibration` partition에서 bucket, quantile, uncertainty rule,
TTL/freshness threshold를 calibrate한 뒤 `validation`에서 한 번 freeze한다.
평가 placement를 결정하는 모든 telemetry-derived feature와 envelope는 해당
holdout workload의 trace를 보기 전에 이 pre-holdout train/calibration 절차에서
생성·동결되어야 한다. freeze된 transform과 placement를 target holdout trace에
적용하며, holdout trace로 transform, envelope, placement, threshold, cap 또는
missing rule을 갱신하지 않는다.

random row split, 미래 event의 과거 feature 사용, 같은 `run_id` 또는 동일 chain
instance를 partitions에 분산하는 것을 금지한다. feature는 class-level bucket,
quantile/range, count, missingness, uncertainty와 provenance pointer를 포함한다.
exact timestamp와 private identity를 결과 문서에 복사하지 않는다.

평가 holdout과 동시 관측 telemetry를 사용해 즉석 feature를 만드는 경우는 별도의
`TRANSDUCTIVE_EXPLORATORY` 분석으로만 표시한다. 이는 frozen held-out result가
아니며, 사전 동결된 placement/transform을 사용한 본 연구의 holdout metric과
pool하지 않는다.

### Stage D: scenario envelope 변환

runtime summary를 EE model이 이미 소비하는 CPU demand, memory capacity demand,
그리고 측정된 link traffic demand의 scenario envelope로 변환한다. envelope는
`lower/central/upper`, sample count, uncertainty, transform version,
`measured|modeled|unknown` tag를 가진다. upper는 관측 maximum을 proven worst-case로
부르지 않고 pre-registered conservative quantile/range로만 표현한다.

다음은 금지한다.

- EMC%에서 bytes/s 또는 memory traffic을 계산;
- queue delay에서 독립 ECU execution time을 계산;
- IPC/path가 없는 trace에서 link/path capacity를 추정;
- missing field를 평균값, zero, 마지막 값으로 대체;
- observed bucket을 ASIL, WCET, hard deadline guarantee로 승격.

### Stage E: EE replay와 결과

기존 EE model의 full validator를 통과한 결과만 feasible로 기록한다. `UNKNOWN`,
unsupported numeric range, overflow, missing required envelope, route missing은
feasible가 아니다. freshness TTL을 넘은 관측은 `STALE`로 기록하고 envelope에
사용하지 않는다. retention expiry는 artifact 삭제 시점이며 `STALE` 판정과
동일하지 않다. route-less assignment를 전체 instance infeasible로 바꾸지
않으며, no-feasible와 incomplete/limit를 분리한다. CFGR은 후보 순서를 guided할
수 있지만 full validation, deterministic fallback, cap/status accounting을
대체하지 않는다.

## 5. 제안 schema: `runtime_to_ee_offline_v1`

이 schema는 제안이며 구현되지 않았다. 모든 field는 versioned metadata와 함께
저장하고, field를 추가·재해석할 때 새 schema ID를 만든다.

| field | required | 의미/허용값 |
|---|---:|---|
| `schema_id` | yes | `runtime_to_ee_offline_v1` |
| `run_id`, `trace_id` | yes | pseudonymous, bounded identifier |
| `scenario_class`, `partition` | yes | synthetic class, `train|calibration|validation|holdout`; calibration is not a repetition |
| `observation_time_domain`, `time_bucket_monotonic` | yes | compatible monotonic domain; wall-clock identity 금지 |
| `calibration_epoch`, `observation_age`, `freshness_ttl`, `ttl_unit`, `ttl_clock_compatibility` | yes | frozen pre-holdout age/TTL rule; invalid clock yields `UNKNOWN_CLOCK` |
| `function_class_token`, `node_class_token`, `route_link_class_token` | conditional | sanitized class index; exact identity 금지 |
| `queue_summary` | yes | offered/admitted/depth/terminal buckets and missingness |
| `worker_summary` | yes | observed interval/busy bucket, worker count, uncertainty |
| `cpu_demand_envelope` | conditional | only measured/declared transform, units and bounds |
| `memory_capacity_envelope` | conditional | capacity/working-set only, no invented bandwidth |
| `link_traffic_envelope` | conditional | measured path/transport bytes only |
| `chain_edge_summary` | conditional | verified edge identity/timestamps or explicit unavailable |
| `clock_uncertainty`, `trace_loss`, `unknown_reason`, `freshness_status` | yes | `FRESH|STALE|UNKNOWN_CLOCK|UNKNOWN`; no silent imputation |
| `policy_version`, `model_version`, `calibration_version` | yes | exact artifact versions |
| `source_hash`, `config_hash`, `transform_hash`, `integrity_digest` | yes | byte-consistency/provenance references; not proof of authenticity |
| `privacy_class`, `retention_expiry` | yes | public-safe deletion deadline; distinct from freshness TTL |

`topology_version`, `placement_version`, `ipc_path_version`는 실제로 정의되고
검증된 경우에만 optional metadata로 추가한다. chain/path가 unavailable이면
`null + reason`으로 남기고 fake ID를 만들지 않는다. artifact에는 producer,
converter, EE consumer version과 access log pointer를 남긴다.

## 6. 의사코드와 단계별 cap/overhead

```text
OFFLINE_RUNTIME_TO_EE_V1(batch, manifest, ee_model, solver_mode):
    verify_schema_hash_byte_consistency_and_size(batch, manifest)
    if verification fails:
        emit REJECTED_ARTIFACT with reason; stop this artifact

    # Assign partition from the frozen manifest before inspecting trace content.
    # Missing/invalid partition identity is counted separately as UNASSIGNED.
    ledger = initialize_offered_and_partition_counts(batch, manifest)
    audited = []
    for trace in bounded_traces(batch, TRACE_CAP, BYTE_CAP):
        audit = audit_identity_clock_loss_path(trace, AUDIT_EVENT_CAP)
        if audit.required_unknown or audit.byte_consistency_failure:
            emit UNKNOWN_OR_REJECT(trace, audit.reason)
            ledger.record_partition_outcome(trace, audit.reason)
            continue
        audited.append(trace)

    train, calibration, validation, holdout = temporal_split(audited)
    transform = fit_transform(train, FEATURE_CAP, SAMPLE_CAP)
    calibration_features = apply_transform(transform, calibration)
    calibrated = calibrate_rules_and_ttl(calibration_features)
    calibration_envelope = make_defensible_envelope(
        calibration_features, CPU_CAP, MEMORY_CAP, LINK_CAP,
        UNCERTAINTY_CAP, transform.version)
    frozen = freeze_transform_rules_placement(
        transform, calibrated, calibration_envelope, validation)

    for holdout_batch in temporal_batches(holdout, BATCH_CAP):
        # Holdout telemetry is not used to create the evaluated envelope or placement.
        result = common_reference_replay(
            frozen.placement, holdout_batch, frozen.reference_model,
            solver_mode, EE_WORKLOAD_CAP, EE_WALL_CAP)
        result = full_validate_or_explicit_limit(result)
        emit(result, provenance=frozen.hash_references,
             overhead={audit, calibration, placement, evaluation})

    emit_partition_summary_without_online_update(ledger, audited)
```

설계상 비용은 다음처럼만 표현한다. `S`는 usable temporal samples, `V/E`는
검증된 chain graph의 bounded vertex/edge 수, `P`는 distinct paths, `A`는
scenario envelope rows, `R`은 EE replay candidates, `M`은 사전 정의된 histogram
bin/group 수다. 아래 feature extraction의 O(S)는 samples가 시간순으로 이미
정렬되어 있고, bucket/bin/group 선택이 bounded histogram 또는 linear selection으로
수행된다는 가정에서만 성립한다. 정렬, 일반 quantile 계산 또는 key join이 필요하면
각각 `O(S log S)` 또는 key cardinality `M`에 대한 `O(S log M)` 항으로 보고한다.

```text
schema/audit       O(S + bytes)       bounded by TRACE_CAP, BYTE_CAP, AUDIT_EVENT_CAP
feature extraction O(S)               only for preordered samples + bounded histogram/linear selection
feature sort/join   O(S log S) or O(S log M) when sorting/key joins are required
chain audit        O(V + E)           only when verified chain metadata exists
path summary       O(P)               bounded by PATH_CAP; no path means UNKNOWN
envelope transform O(A)               bounded by ENVELOPE_CAP
EE replay          T_solver(F, E, R, limits)   solver treated as a black box
total               O(S + V + E + P + A + bytes) + T_sort_join + T_solver(F, E, R, limits)
```

`T_sort_join`은 정렬이 필요 없으면 0이고, 필요 시 위에 명시한 정렬·join 비용을
포함한다. partition별 `offered/rejected/unknown` 분모는 유효 sample 목록과 별도
ledger에 남는다. partition을 판별할 수 없는 항목은 `UNASSIGNED`로 별도 보고한다.

`T_solver(F, E, R, limits)`는 함수 수 `F`, edge 수 `E`, 방문·평가 후보 수 `R`,
그리고 solver의 combination/route/wall limits를 인자로 받는 **측정 대상 black-box
cost**다. 이 문서는 이를 O(...) 선형 또는 다른 worst-case 복잡도로 주장하지
않는다. 실제 CPU/wall time, serialization, hashing, audit, feature extraction,
envelope conversion, solver evaluation, trace-on instrumentation overhead를
겹치지 않는 scope로 각각 측정한다. cap 초과는 성공이 아닌 `RESOURCE_LIMIT`,
`TIME_LIMIT`, `UNKNOWN`으로 보고한다.

## 7. 비교 설계: 2x2, stronger oracle, AGX serial

### 7.1 주 비교 2x2

동일 offered workload, scenario, seed mapping, AGX 조건에서 다음 네 arm을 paired
비교한다. 다만 static envelope와 telemetry envelope는 optimization constraint와
내부 objective를 바꿀 수 있으므로, A/B/C/D의 solver 내부 objective나 내부
feasibility를 서로 직접 같은 척도로 비교하지 않는다.

| | 기존 EE solver | telemetry-guided solver/ordering |
|---|---|---|
| **static envelope** | A: static × existing | B: static × guided |
| **telemetry envelope** | C: telemetry × existing | D: telemetry × guided |

“telemetry-guided”는 telemetry를 input envelope 또는 CFGR ranking signal로 쓰는
offline 경로만 뜻한다. D가 좋아도 runtime online control이나 PCAS deployment의
증거가 아니다. 각 arm은 동일 offered workload를 같은 unseen workload block에
적용하고, holdout 전에 freeze한 **common reference evaluation model/objective**와
동일 validator로 각 arm이 산출한 frozen placement를 독립 평가한다. 이 reference
model/objective가 report의 외부 비교 estimand이며, 각 arm 내부의 optimization
objective/constraint feasibility와 구분한다. reference evaluation에서도
infeasible, unknown, limit, rejected를 distinct outcome으로 보고하고, 어느 arm의
unknown을 feasible이나 infeasible로 임의 변환하지 않는다. guided solver가 cap을
우회하거나 validator를 생략하면 비교에서 제외하고 실패로 기록한다.

solver 내부 objective/feasibility는 model estimand이고, AGX에서 측정한 solver
CPU/wall time과 trace overhead는 runtime estimand다. 이 둘을 합쳐 objective
개선 또는 runtime speedup이라고 부르지 않는다.

### 7.2 stronger oracle와 기존 V7

작은 finite synthetic instance에서 가능한 경우 exact finite oracle 또는 exhaustive
full enumeration을 추가한다. oracle cap/unknown은 global optimum 또는 no-feasible로
승격하지 않는다. oracle은 correctness/reference 용도이며 AGX runtime speed
결과가 아니다. 기존 V7의 10/10 및 `1.9398459515%`는 A의 fixed-assignment
objective reference로만 보존하고, telemetry arm이나 speedup baseline으로 쓰지
않는다.

### 7.3 AGX 실행과 trace-on/off

- primary evidence는 Jetson AGX Orin serial paired run이다. JetPack/L4T, kernel,
  compiler, power mode, clocks, thermal state, affinity, warm-up, OS 조건을
  manifest에 freeze한다.
- 각 조건은 trace-off와 trace-on을 별도 arm으로 실행한다. trace-on의 collection,
  serialization, hashing, conversion overhead를 trace-off와 비교하되, trace-on이
  solver semantics를 바꾸지 않는지 확인한다.
- `train`/`calibration`/`validation`/`holdout` 네 partition은 데이터 분할이며,
  서로 독립적인
  반복 trial이나 통계적 replicate가 아니다. 반복의 단위(run, temporal block,
  또는 사전 선택한 다른 단위)와 필요한 반복 수는 study 시작 전에 선택·기록한다;
  이 문서에서 임의의 `n`이나 독립성을 주장하지 않는다. paired repeat은 선택한
  동일 반복 단위 안에서만 적용하며, 상관된 block을 독립 표본으로 세지 않는다.
  tail sample이나 반복 수가 부족하면 blocked로 기록하고 반복을 유리한 결과에
  맞춰 사후 증원하지 않는다.
- virtual ECU/single-host 결과는 algorithmic/offline evidence일 뿐 physical bus,
  independent ECU failure domain, HIL 또는 production safety evidence가 아니다.

## 8. batch temporal training, unseen evaluation, leakage 금지

1. `train` batch에서만 후보 transform, feature family, CFGR rank/weight와 solver
   guidance를 선택한다.
2. 별도 `calibration` batch에서 bucket, quantile, uncertainty policy,
   freshness TTL/stale rule을 calibrate한다. calibration은 반복 trial이 아니다.
3. `validation`에서 한 번 freeze하고 schema, transform hash, calibrated rules,
   placement, caps, fallback, reject rule을 고정한다.
4. `holdout`은 unseen time block/scenario/seed partition으로 평가한다. 평가
   placement에 사용되는 telemetry-derived feature/envelope는 holdout trace를
   보기 전에 freeze된 transform과 placement에서만 생성한다. 같은
   chain instance, run, near-duplicate trace, future-derived aggregate가 train에
   들어가면 holdout을 무효 처리한다.
5. holdout을 본 뒤 threshold, envelope quantile, missing-data policy, workload,
   denominator, solver cap, metric을 바꾸지 않는다.

`batch temporal training`은 행을 임의 shuffle해 미래를 과거로 누출시키지 않는다는
뜻이다. holdout에 trace loss나 unavailable chain이 포함되면 제거하지 않고 해당
분모와 reject/unknown으로 보고한다. usable-only metric은 전체 offered denominator와
나란히 제시한다. holdout과 동시 telemetry를 transform/envelope에 넣는 별도
분석은 `TRANSDUCTIVE_EXPLORATORY`로만 보고하고 held-out result와 분리한다.

## 9. acceptance envelope와 실패 규칙

사전 등록할 acceptance envelope는 절대적인 차량 보장이 아니라 다음 연구 판정이다.

- required field와 provenance가 valid인 sample의 envelope coverage;
- CPU/memory/link 각 constraint에 대한 feasible/violating/unknown 비율;
- static 대비 telemetry envelope의 false accept/false reject와 uncertainty interval;
- solver objective, feasible incumbent 발견, candidate/route/wall cap, p50/p95/p99
  evaluation time;
- missing/trace-loss/clock-uncertain/path-unavailable sample와 `STALE` sample의
  separate reject/unknown rate;
- trace-on collection/conversion overhead와 trace semantics identity;
- 전체 offered workload 분모, rejected/partial/unattributed sample 분모.

다음은 즉시 valid success가 아니다: incomplete chain, clock uncertainty cap 초과,
unmeasured IPC/link, unknown resource unit, digest failure, overflow, cap/time limit,
no feasible incumbent. 이들은 각각 `REJECTED`, `UNKNOWN`, `LIMIT`, `NO_FEASIBLE_FOUND`
등으로 보존한다. fallback은 기존 static envelope와 기존 solver baseline으로
되돌아가며, online runtime feedback이나 self-modifying policy는 없다.

## 10. 오버헤드·위협 모델·public-safe 경계

### 10.1 측정할 overhead

schema/hash verification, trace collection, timestamp/event writing, serialization,
offline conversion, feature extraction, envelope construction, CFGR ranking,
solver evaluation을 별도 scope로 측정한다. nested scope를 더해 총비용을 부풀리거나
누락하지 않는다. trace-on이 workload 자체를 교란할 수 있으므로 trace-on/off의
semantic identity와 overhead를 함께 보고한다.

### 10.2 위협

- **poisoning/authenticity**: forged digest/version, duplicate replay, crafted
  violation/resource/route signal은 ranking과 envelope를 오도할 수 있다. hash/SHA
  값은 trusted reference가 있을 때 byte 변경을 탐지하는 consistency aid일 뿐
  forged digest의 source authenticity를 해결하지 않는다. allowlist, recorded
  provenance, sequence/duplicate check, bounded size와 quarantine을 적용하되,
  authenticated provenance와 forgery 방지는 현재 구현·검증되지 않은 future
  control로 명시한다. 이는 security proof가 아니다.
- **label/attribution**: missing edge, clock offset, queue loss를 임의 label로
  backfill하지 않는다. `partial`과 `unattributed`를 separate class로 둔다.
- **synthetic-not-physical**: synthetic AGX trace는 실제 vehicle workload,
  physical ECU timing, bus contention, ASIL 또는 safety evidence가 아니다.
- **privacy**: 실제 VIN/GPS/user identity/actuator payload와 proprietary raw trace를
  저장하지 않는다. retention, access, deletion boundary를 manifest에 둔다.
- **resource exhaustion**: trace, graph, path, pending key, candidate에 독립 cap을
  두고 OOM/limit를 성공으로 세지 않는다.

## 11. 장기 feedback의 architecture decision rule

이번 연구에서 허용되는 feedback은 다음 단방향뿐이다.

```text
runtime observation
  -> sanitized versioned artifact
  -> offline audit and batch calibration
  -> scenario envelope review
  -> owner-approved EE replay / architecture candidate comparison
```

holdout 결과가 좋다는 이유만으로 runtime policy, EE topology, placement, threshold,
transform을 자동 갱신하지 않는다. drift, schema mismatch, poisoning suspicion,
unknown 증가 또는 feasible envelope 손실이면 마지막 검증된 **static baseline**으로
rollback하고 해당 artifact를 quarantine한다. static baseline은 fallback이며,
telemetry model의 성공을 가정하지 않는다.

장기적으로만 검토할 수 있는 architecture feedback은 (a) 어떤 class가 반복적으로
queue/resource envelope을 초과하는지, (b) 실제 측정된 link/path가 어느 constraint에
기여하는지, (c) placement 후보가 동일 workload에서 Pareto를 어떻게 바꾸는지다.
이것도 correlation과 intervention을 구분한다. runtime trace만으로 원인, 최악조건,
독립 ECU timing 또는 safety case를 결론내리지 않는다.

## 12. 사전등록 성공·음성·중단 기준

성공은 임의의 % 하나가 아니라 **holdout을 열기 전에 freeze한** pre-registered
Pareto와 common reference evaluation model/objective로 정의한다. baseline
profiling 후 owner가 primary KPI, guardrail, uncertainty method, reject/unknown
분모, comparison estimand, solver/runtime estimand 분리와 acceptance rule을
승인·동결한다. telemetry envelope/guided solver는 동일 unseen workload에서
독립 평가한 frozen placement의 reference feasibility/objective와, 별도로
측정한 solver CPU/wall cost 및 trace overhead를 함께 보고한다. 이 문서에는
owner 승인 수치나 임의의 `n`을 제안된 성공 숫자로 두지 않는다. V7의
`1.9398459515%`를 target 또는 성공 증거로 재사용하지 않는다.

다음 결과도 유효하다.

- telemetry가 static baseline보다 개선하지 않음;
- guided solver가 기존 solver보다 나쁘거나 overhead 때문에 Pareto 이득이 사라짐;
- missing/path/clock uncertainty 때문에 usable coverage가 낮아 결론이 blocked;
- trace-on overhead가 측정량을 교란함;
- 사전 선택한 run/block 반복 단위에서 direction이 불일치함;
- stronger finite oracle과의 correctness가 맞지 않음.

이 경우 “no benefit”, “blocked”, 또는 조건부 “static baseline 유지”로 결론내리고,
더 복잡한 online feedback을 추가하지 않는다. 음성 결과와 실패 artifact를 삭제하지
않는다.

## 13. 작은 구현·검증 계획 (코드 변경은 이 문서에 포함하지 않음)

1. `runtime_to_ee_offline_v1` field allowlist, privacy class, retention과 hash
   provenance를 owner review한다.
2. sanitized synthetic fixture에서 valid, missing, duplicate, clock-uncertain,
   trace-loss, forged digest, oversized artifact를 만들고 reject accounting을
   고정한다.
3. temporal batch splitter와 leakage audit를 구현하고 train/validation/holdout
   manifest hash를 freeze한다.
4. CPU/memory/link envelope converter를 측정 가능한 field만으로 구현한다.
   EMC-to-bytes, IPC-to-link, independent-ECU timing 변환 테스트는 만들지 않는다.
5. 기존 EE model/validator를 black-box consumer로 연결하고 static/existing arm을
   먼저 재현한다. feasible, unknown, limit, route missing을 분리한다.
6. optional CFGR-guided arm과 finite small oracle를 추가한 뒤 2x2 paired protocol을
   preregister한다.
7. AGX serial trace-off/on에서 study 시작 전에 정한 run/block 반복 단위의 paired
   repeat을 실행한다. partition 수를 반복 trial 수나 독립성으로 간주하지 않으며,
   overhead, failure, negative result를 포함해 보고한다.
8. owner review 후에만 holdout을 평가한다. 어떠한 단계도 runtime online feedback,
   vehicle deployment, ECU flashing, production control을 포함하지 않는다.

## 14. 선행 연구와 overlap / originality 경계

- **MPORA**, *Uncertainty-Aware Resource Allocation for Multi-Path Programs with
  In-Kernel Predictions*, ECRTS 2026, [DOI](https://doi.org/10.4230/LIPIcs.ECRTS.2026.17):
  uncertainty-aware prediction/resource allocation과 겹친다. runtime-to-EE
  envelope 또는 CFGR ranking을 독창적인 prediction/resource-allocation 원리로
  주장하지 않는다.
- **Rasco**, *Rasco: Resource Allocation and Scheduling Co-design for DAG Applications
  on Multicore* (2025), [DOI](https://doi.org/10.1145/3761814): runtime/resource와
  architecture co-design 관점과 겹친다. 이 문서의 offline feedback loop를 새
  co-design 이론으로 부르지 않는다.
- **RunSoC 2.0**, *Scheduling and Allocating Automotive Software Tasks to Hardware
  Partitions in Heterogeneous MPSoCs* (2026 preprint), [preprint](https://arxiv.org/abs/2609.01614):
  heterogeneous automotive allocation/mapping과 AGX 관련 평가가 겹친다. preprint이며
  여기서 그 결과를 재검증하지 않았고, E/E mapping 자체를 새롭다고 주장하지 않는다.

독립 기여 후보가 있다면 그것은 관측된 bottleneck에 한정한 sanitized artifact,
uncertainty-aware reject, AGX matched offline protocol과 세 트랙의 평가 경계를
명확히 결합한 engineering study일 뿐이다. 이는 측정과 독립 review 전까지
`PROPOSED`다.

## 15. 구체적 경로와 feasibility limits

- EE source/model 경계: `r01-ee/Car SDV E/E project/common-platform/`의 기존
  mapping model, validator, search evaluation. 실제 파일 변경은 이 문서의 범위가
  아니다.
- CFGR 연구 근거: [`docs/CFGR-RESEARCH-20261229.md`](CFGR-RESEARCH-20261229.md).
- runtime 연구 근거: [PR #5](https://github.com/kjy1813/kjy1813.github.io/pull/5)의
  논리 경로 `sdv-integration/PCAS-RESEARCH-20261229.md`를 참조한다. 해당 문서가
  PR에 공개되기 전까지는 pending reference이며, 이 문서에는 절대 local/private
  path를 사용하지 않는다.
- canonical output 후보: `r01-ee/Car SDV E/E project/docs/` 아래의 sanitized
  artifact index와 manifest. raw trace와 private path는 이 public 문서에 넣지 않는다.

현재 feasibility limit은 명확하다. runtime queue/worker trace만으로는 IPC,
physical path, independent ECU timing, memory bytes 또는 worst-case를 알 수 없다.
그 정보가 없으면 해당 EE constraint를 생성하지 않고 `UNKNOWN`/reject하며, static
baseline으로 돌아간다. 이 문서는 그 결손을 숫자로 채우지 않는다.

## 16. 증거 공백과 현재 상태

현재 상태는 `PROPOSED`이며 benchmark 결과가 없다. 이 문서에서 확인한 것은 source
문서와 설계 경계뿐이다. 다음 증상은 아직 해결된 측정 증거가 아니라 명시적
blocker/gap이다.

- measured IPC transport, cross-process/path timestamp, clock-domain uncertainty가
  없어 link/path 또는 end-to-end causal envelope를 만들 수 없다.
- per-thread CPU time 또는 validated platform calibration이 없어 wall
  queue/handler latency와 process busy/idle로 per-job CPU demand를 산출할 수 없다.
- `EMC%`를 bytes, memory traffic, link load 또는 CPU demand로 변환할 근거가 없다.
- authenticated provenance/anti-forgery control은 구현·검증되지 않았다. SHA/digest는
  trusted reference가 있을 때 byte consistency를 보조할 뿐이다.
- freshness TTL, observation clock compatibility, calibration epoch와 retention
  deletion은 아직 구현·측정되지 않았다. clock invalid와 stale는 결과를 차단해야
  하지만 실제 outcome ledger는 없다.
- strict holdout, repeated run/block unit과 independent replicate의 수·상태는
  아직 사전등록·측정되지 않았다.

추적 링크 상태: runtime 근거 문서
[PR #5](https://github.com/kjy1813/kjy1813.github.io/pull/5)의 논리 경로
`sdv-integration/PCAS-RESEARCH-20261229.md`에 연결되지만, 해당 문서의 공개가
pending이다. 이 charter는 그 pending 문서를 이미 공개되었거나 검증된 것으로
주장하지 않는다.

확인한 설계 근거:

- [`CFGR-RESEARCH-20261229.md`](CFGR-RESEARCH-20261229.md)
- [`research-charter.md`](research-charter.md)
- [`performance-plan.md`](performance-plan.md)

코드, schema implementation, solver, AGX benchmark, runtime trace와 online feedback은
이 문서의 산출물이 아니며, 이 문서만으로 측정·검증·배포를 주장하지 않는다.
