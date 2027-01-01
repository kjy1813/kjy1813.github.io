# 통합 연구계획: 배치–런타임 유효성 계약

상태: **PROPOSED / 독립 구현·효과 미검증 / 사용자 검토 전**. 기존 CFGR 배치와 EDF, fixed-guard 및 PCAS를 변경하지 않고 baseline으로 보존한다. 본 계획은 단일 AGX의 가상 ECU에 적용할 수 있는 검증 가능한 연구 설계이며 실제 분산 차량 ECU나 안전 인증을 주장하지 않는다.

## 1. 문제와 근거

서로 다른 배치가 CPU·RAM, 경로·링크 이용과 runtime queue, blocking, deadline 및 freshness에 함께 영향을 줄 수 있다. 그러나 현재 [CFGR DEV02](CFGR-DEV02-20270101-RESULT.md)와 [PCAS DEV02](../sdv-integration/PCAS-DEV02-RESULT-20270101.md)는 서로 다른 독립 실험이며, **배치 변화가 런타임 결과를 바꿨다는 통합 실측은 없다**. 두 문서는 별도 PR에 있으므로 하나의 브랜치에서 상대 문서가 아직 없을 수 있다. 본 계획은 관찰된 validator 반복과 PCAS 전역 latch를 동기로 삼는 가설이지 통합 효과의 측정값이 아니다.

[Lukasiewycz와 Chakraborty](https://doi.org/10.1145/2380445.2380506)는 automotive time-triggered 시스템의 자원 배정·task mapping·message routing과 스케줄을 공동 최적화했다. [Zhu 등](https://doi.org/10.1145/2362336.2362352)은 분산 hard-real-time 시스템의 task allocation·signal mapping·priority assignment를 함께 다뤘다. **배치와 스케줄을 함께 최적화하는 것 자체는 이미 존재한다.** 이 프로젝트의 잠정 차별점은 로컬 제약 검증의 의존성·유효성 계약과 실제 AGX 런타임 telemetry 기반의 재검증 비용을 결합하고, 보수적 fallback과 누출 방지 평가를 함께 계측하는 것이다. 학술적 신규성은 추가 조사 전 미확인이다.

## 2. 모델과 공동 목적

함수 f의 ECU 배치를 `x[f,n]`, finite route 선택을 `r[e,p]`, 스케줄 정책·매개변수를 `pi`, scenario를 `s`라 한다. 각 함수는 하나의 ECU, 각 inter-ECU edge는 유효한 경로를 갖고 기존 CPU·RAM·링크·관계·affinity hard constraint를 만족해야 한다. 포화 계산, 정수 반올림과 issue 순서는 기존 full validator를 기준으로 검증한다. UNKNOWN을 infeasible로 바꾸지 않는다.

작업별 유효 결과 전달시간을 `delivery_j`, deadline을 `d_j`, freshness 결과를 `fresh_j`라 할 때 원래 offered 작업 집합 J에 대해:

`miss = |{j in J : no valid delivery by d_j}| / |J|`

`goodput = count(valid and on-time deliveries) / observation_time`

drop·expired·unfinished는 각각 보존하며 miss에 다시 더하지 않는다. 모든 offered 작업을 deadline까지 추적한다. deadline 전에 관측이 끝난 작업은 censored/UNKNOWN으로 별도 보고하고, miss 분모와 처리 규칙을 평가 전에 고정한다. 비율 분모 0은 UNKNOWN이다. goodput의 관측 시작·종료와 drain 포함 여부도 사전등록한다. 링크 비용은 `traffic_s = sum_e payload_e * rate_e,s * path_hops_e`, contention은 측정 가능한 CPU worker 시간·queue·blocking 및 명시한 모델링된 link load로 별도 표현한다. modeled 교통량은 실제 물리 링크 지연이 아니다.

초기 공동 목적은 가중합 하나로 모든 안전·품질을 숨기지 않는 제한형이다:

`min_lex_(x,r,pi) (max_s miss_s, max_s normalized_tail_latency_s)`

subject to 기존 feasibility, `freshness_s >= F_min`, `goodput_s >= G_min`, `traffic_s <= B_max`, CPU/RAM/link limits 및 `offline_compute <= budget`. 주 비교는 표시된 사전식 순서를 고정하고 Pareto frontier는 별도 진단으로 보고한다. `F_min`, `G_min`, `B_max`와 latency 정규화, deadline miss 허용치는 아직 사용자/실험 증거로 확정되지 않은 **연구 매개변수**다. 임의 수치를 owner 결정으로 간주하지 않는다.

## 3. 시스템 아키텍처와 데이터 경계

```text
frozen calibration/training telemetry --> cost + uncertainty model (versioned)
                |                                  |
                v                                  v
 E/E placement + independent validator --> validity/dependency contract
                |                                  |
                +--> virtual ECU deployment --> runtime policy + bounded fallback
                                                   |
                  separate held-out telemetry <-----+
```

계약은 model/source version, 배치·route identity, 영향을 받는 자원, deadline/freshness 규칙, 비용의 **측정 추정치와 입증된 상한을 분리**한다. runtime은 queue·실제 release·TTL·forecast confidence·handler 완료 및 결과 freshness를 기록한다. 다음 offline cycle은 오직 training/calibration 데이터에서 모델을 갱신하고 저장된 입력·모델·seed·artifact hash 및 이전 iteration을 기록한다. 변경 불명 또는 contract mismatch면 기존 full validation/reference policy로 간다.

## 4. 최적화 및 종료 조건

```text
freeze(train, validation, holdout, baselines, budgets)
model = fit_only(train.telemetry)
for k in 0..K-1:
    placement = optimize(model, fixed_policy_budget, hard_constraints)
    if not independent_full_validate(placement): record_failure(); stop_or_reference()
    runtime_config = choose_from_training_only(placement)
    data = run_training_scenarios(placement, runtime_config)
    model_next = update(model, data)  # explicitly versioned
    record_objective_and_feasibility(model_next, placement, data)
    if preregistered_stop_condition: break
freeze_chosen_pair(); evaluate_once_on_untouched_holdout()
```

반복 한도 K, 모델·스케줄 탐색 비용, 평가 시간, 실패 및 timeout을 사전에 정한다. telemetry는 배치에 의해 바뀌므로 `x_k -> observed load -> x_(k+1)`가 진동할 수 있다. 유한 K는 종료를 보장하지만 **수렴이나 전역 최적**은 보장하지 않는다. 고정 목적의 정확한 alternating minimization은 각 단계가 해당 목적을 증가시키지 않을 때만 단조성을 주장할 수 있고, 모델이 매번 업데이트되면 그 가정이 깨진다. damping·trust region·주기 감지를 ablation으로 비교하고 실패한 반복도 유지한다.

배치 P개, 시나리오 S개에 대해 단순 비교비용은 O(P × (C_validate + S × C_runtime))이고 저장은 원시 관측과 모델 크기에 비례한다. 의존성 재사용은 영향 scenario만 재평가할 수 있다는 **증명된** 경우에만 비용을 줄인다; 최악은 전체 재실행과 관리 오버헤드다.

별도로 정의한 스칼라 목적 `R`에 대한 조건부 품질 한계: 모든 동일 feasibility 집합의 배치에 대해 `|Rhat(p)-R(p)| <= epsilon`이 성립하고 근사 최적화 오차가 eta라면, 선택 결과는 참 스칼라 목적의 최선보다 최대 `2 epsilon + eta` 높다. 이는 위 사전식 벡터 목적 전체의 보증이 아니다. 표본 평균 오차나 실험적 p99는 모든 배치에 대한 uniform epsilon의 증거가 아니다. 실제 epsilon은 미측정이다.

## 5. 실험 및 누출 방지

| 배치 기준 | 기존 runtime | 신규 runtime 가설 |
|---|---|---|
| 기존 CFGR 목적 | baseline `Y00` | runtime-only `Y01` |
| runtime-aware 배치 | placement-only `Y10` | joint `Y11` |

각 배치 행에서 training으로 선택해 동결한 **동일 배치**를 양쪽 runtime 열에 적용한다. 정책별로 배치를 다시 최적화하는 비교는 별도의 실험으로 분리한다. 동일 workload와 실측 가능한 offered jobs, ECU 자원 한도, topology, 신호·최종 semantics, affinity 및 wall 예산을 맞춘다. 2×2 비교의 `I=Y11-Y10-Y01+Y00`는 선택한 lower-is-better 스칼라 지표 척도에서의 상호작용 기술량이며, 단독으로 일반화된 인과성을 증명하지 않는다. 기존 PCAS에 대해서도 EDF·fixed guard 비교를 유지한다. 컴파일/훈련/오프라인 탐색/재검증 비용과 online decision 비용을 별도 보고한다.

Calibration·training·validation·holdout은 seed뿐 아니라 시간 블록, 부하 조건, topology family 및 관측 출처가 겹치지 않도록 정의하고 배치·정책·특징·hyperparameter를 holdout 공개 전에 동결한다. 적응형 튜닝은 training에서만 수행하고 모든 변경을 기록한다. 높은 평균 goodput이 deadline tail 악화, starvation, freshness 위반, 통신 비용 증가를 숨기지 못하도록 guardrail을 적용한다. 결과가 단순한 EDF/fixed 배치 또는 강한 solver 기준선보다 나쁘면 그대로 보존하고 제안을 기각한다.

## 6. 정확성과 현실 경계

가상 ECU는 동일 SoC·커널·메모리·클록을 공유한다. 네트워크·통신량은 모델 또는 로컬 에뮬레이션이고 실제 이더넷/CAN 지연, 독립 고장, 분산 시계 오차 및 HIL이 아니다. 실제 AGX CPU/메모리 telemetry와 모델 입력을 구분하고, 무관한 프로세스·열·DVFS·전력 상태는 관측 가능한 만큼 기록한다. 독립 ECU 검증은 장비와 별도 프로토콜이 필요하다.

정확성 평가는 작은 입력 완전열거, 독립 objective/validator replay, queue 및 terminal identity 보존, injected mismatch·TTL·overrun, 실행 전후 상태 무결성을 포함한다. 안전한 selective recovery는 아직 증명되지 않았으며 별도 연구 가설이다. 이 단계에서는 연구계획만 제출하고 신규 알고리즘 본격 구현은 사용자의 검토 이후에만 진행한다.
