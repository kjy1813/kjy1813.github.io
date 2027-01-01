# E/E 구조 연구계획: 의존성 컴파일과 트랜잭션 검증

상태: **PROPOSED / 사용자 검토 전 / 신규 탐색 알고리즘 미구현**. 대상은 물리적 부품 포장 배치가 아니라 기능의 논리 ECU 배치와 유한 경로·시나리오다. 기존 CFGR, Local, four-incremental, 일반 multi, 유한 oracle 및 DEV02는 독립 baseline으로 보존한다. 선행연구와의 유사성은 확인했으나 학술적 신규성은 미확인이다.

## 1. 실측과 원인 범위

DEV02의 4노드 동일 관측 작업량 16쌍에서 재사용/기존 CFGR의 내부시간 비율 중앙값은 0.392078, 프로세스 시간은 0.448816이다. 이는 각각 60.79%, 55.12%의 기술적 감소이며 인과적·일반적 개선 증명이 아니다. 3노드 후보는 독립 산술 oracle 범위 밖이다. 시간 제한군의 각 CFGR arm에서 16/32 후보는 제한 이후 검증됐다. [기존 결과](CFGR-DEV02-20270101-RESULT.md).

후속 진단에서 동일 F8/F16 입력, 500후보, baseline/reuse의 trace-off 평균 내부시간은 각각 55.726/26.695 ms, 101.793/43.741 ms였다. trace-on에서 전체 입력 검증 시간차는 baseline 탐색의 45.15%/49.51%, 그 내부의 빈 매핑 호출 시간차는 22.57%/23.18%였다. 이 포괄 시간은 중첩되므로 더할 수 없다. 과거 1.40배는 빈 매핑 구간 28.59%만 무료 제거한다는 가정의 `1/(1-0.2859)`이고, DEV02 2.55배는 다른 fixture의 실제 arm 비율 역수다. 후속 동일 입력 계측은 범위 차이와 유력 기전을 보여주지만 과거 차이를 인과적으로 완전히 분해하지 않는다. 계측기 자체, 두 관측, 비격리 영향과 실행 중 잠깐 겹친 테스트를 유의한다.

과거 10,068 후보 중 2,396회(23.798%) 중복은 전체 exact-key 반복 발생률이다. 후속 두 500개 prefix는 각각 500개 전부 고유하여 FIFO-256 hit 0, eviction 244였다. 서로 다른 입력·탐색 길이·순서이므로 과거 전체 중복률이 현재 hit율을 예측하지 않는다. 인접 후보 499전이 중 단일 함수 변경은 F8/F16 각각 250회였고, 영향 경로 간선 보수적 합집합은 각각 1–7/7, 1–5/15였다. 두 fixture의 관계 제약은 0개다. 이는 부분 재사용의 **구조적 후보**이지 절감된 검사량이나 정확성 증거가 아니다.

후속 실험 식별자는 `CFGR-CONTROLLED-DIAGNOSTIC-20270101`이며 원시 trace와 별도 재계산 감사 `CONTROLLED-ORDERED-INDEPENDENT-AUDIT-20270101`은 비공개다. 수정된 계측 빌드는 DEV02 바이너리와 다르다. 18개 반환 후보의 4노드 산술 replay는 기록상 일치했으나 입력 생성은 bridge와 공유한다. 빈 매핑 타이머는 run-001 후 추가해 run-002 전에 별도 사전등록했다. 비공개 자료에 접근할 수 없는 검토자는 재현 가능한 세부 증거를 직접 확인할 수 없다는 한계가 있다.

## 2. 공통 비교 기준과 우선순위

점수는 현재 근거(E), 정확성·안전성 검증 가능성(C), 구현·유지비(F), 차별성 검증 가능성(D), 각 0–2의 **사전 제안**이다. 점수는 실험 결과가 아니며 동점은 기준선 검증 단순성으로 정렬한다.

| 후보 | E/C/F/D | 순위·판단 |
|---|---|---|
| A 의존성 컴파일 IR | 2/1/1/1 | 1: 불변 입력 검증의 반복과 고유 후보에 직접 대응 |
| B Apply-Evaluate-Rollback | 2/1/1/1 | 2: 인접 변경의 희소성 가능성, 전역 경로가 위험 |
| C 비용 인지 탐색 | 1/1/1/1 | 후순위: 후보 선택 변경과 validator 개선 분리 필요 |
| D 증명 기반 대형 이웃 재구성 | 1/1/0/1 | 별도 exact-repair 탐색; 이웃 선택 실패 가능 |
| E 경계 witness 기반 조기 반증 | 1/1/1/1 | 유효 witness만 검사 순서에 활용; 재사용 판정 아님 |
| F prefix 분해/meet-in-the-middle | 1/0/0/1 | 배치 prefix 열거를 양분해 결합; 메모리 폭발 위험 |

기준선은 기존 full validator, 불변 입력 재사용만, exact FIFO cache, 증분 목적함수, Local/multi 및 가능한 작은 완전열거다. 동일 입력·후보 순서에서 검증기 비용을 먼저 비교하고, 탐색 순서가 달라지는 실험은 동일 wall 예산과 결과 품질을 따로 비교한다. 관측과 계측 off/on은 분리한다.

## 3. 1순위 A: Constraint Dependency Compilation

**문제/가설.** 후보마다 모델·경로·수치 검증을 반복한다. 모델의 정적 부분과 배치·경로별 동적 부분을 versioned IR로 분리하고, 영향을 받은 검증 연산만 다시 실행하면 full-key 중복이 없어도 유효한 공통 작업을 재사용할 수 있다.

**설계.** IR 노드는 `kind, ordered_output_slot, read_set, version, dependencies`를 갖는다. 읽기 집합에는 함수 배치, 이전/새 ECU, CPU·RAM과 모든 scenario, edge endpoint·route·link, 관계·affinity·failure-domain, objective scale/weight, overflow 및 오류 순서를 포함한다. 모델/route/옵션 version이 바뀌거나 의존관계가 불명확하면 full validator로 되돌린다. 정적 결과는 immutable model fingerprint에 종속된다.

```text
compile(model): graph, versions, ordered_slots = conservative_dependencies(model)
evaluate(candidate, delta):
    if unknown_version_or_dependency: return full_validate(candidate)
    affected = transitive_closure(readers(delta), graph)
    values = reuse_only_unaffected_and_recompute(affected)
    return emit_in_reference_issue_order(values)
```

정확성 의무는 `z|D_i = z'|D_i => node_i(z)=node_i(z')`와 모든 관측 가능한 issue 순서·status·목적값 동등성이다. 해시 충돌 안전성은 exact identity 검사에 의존한다. 하나의 placement 변경이 공유 link의 다른 흐름까지 영향을 미치는 반례, overflow 및 관계 제약 순서가 필수다.

노드 N, 간선 E, 영향 부분 A, 후보 K에서 구축 O(N+E), 한 번의 무효화 O(|A|+|E_A|), 공간 O(N+E+저장 결과)다. 최악은 전체 그래프 재실행+오버헤드다. 전체 비용 F, 영향 비용 A_t, 컴파일 C, 관리비 h_t라면 이득 조건은 `C + sum(h_t) < sum(F-A_t)`이다. 이는 조건부 손익식이지 측정 속도 약속이 아니다. 오프라인 컴파일 및 메모리까지 포함한다.

**검증.** 작은 4/8 함수 완전열거와 독립 oracle, 3/4 노드·관계·경로·overflow·invalid model·issue order differential, model 변경 및 stale version 음성 테스트를 수행한다. A0 full, A1 invariant-only, A2 dependency IR, A3 불완전 의존성 강제 fallback을 비교한다. 실패 run과 first feasible/best 및 제한 내 최종 검증을 보존한다. 의존성 누락이 하나라도 있거나 전역 영향에서 full보다 일관되게 비싸면 기각한다.

**선행연구.** [Efficient constraint propagation engines](https://doi.org/10.1145/1452044.1452046)는 event·fixpoint·priority를, [Advisors for Incremental Propagation](https://www.gecode.org/papers/LagerkvistSchulte_CP_2007.pdf)은 propagator별 변경 정보를 이미 다룬다. [Adaptive functional programming](https://doi.org/10.1145/1186632.1186634)은 동적 의존 그래프와 변화 전파를 제시한다. 기존과 같은 부분은 의존성·변화 전파 자체이며, 후보 기여는 **현재 E/E validator의 순서·overflow·시나리오 의미와 full fallback을 정확히 보존하는 구체 계약 및 측정**이다. 선행기술 대비 신규성은 추가 문헌조사 전 미확인이다.

## 4. 2순위 B: Delta-Based Constraint Evaluation

유효 상태 `sigma=(assignment, route, CPU[s,n], RAM[n], bandwidth[s,l], objective, issues)`에서 이동/교환을 적용하고 수정 전 값을 trail에 기록한다. 예: 함수 f를 p에서 q로 옮기면 각 scenario에서 `CPU'[p]=CPU[p]-c[f,p]`, `CPU'[q]=CPU[q]+c[f,q]`이나, route 재선택·링크 공유·반올림·overflow는 별도 의존성 검사 없이는 이 두 식으로 충분하지 않다.

```text
mark = trail.size
try: apply_delta(move); evaluate_affected_or_full(); report = canonical_report()
finally: rollback_to(mark)
```

정확성은 `observe(apply(sigma,m)) = full_validate(m(x))`와 `rollback(apply(sigma,m))`의 이후 모든 평가에 대한 관측 동등성이다. 거부된 이동 후 다음 이동, 중첩·실패 도중 rollback, 공유 link, 최대값 제거, 경로 변경과 overflow를 포함한다. 변경 필드 w, 영향 검사 A에 시간 O(w+|A|+|E_A|), trail 공간 O(w), 최악 O(전체 모델)이다. delta 적용·복구·로그·메모리 및 마지막 full 검증까지 예산에 포함한다. [Gecode](https://github.com/Gecode/gecode)와 [Choco](https://github.com/chocoteam/choco-solver)는 증분 전파·복구의 기존 구현 참고이며, 라이선스와 버전은 후속 구현 전 별도 고정한다.

**Ablation/중단:** full, A만, B만, A+B, full fallback 강제를 비교하고 0/1/다중 함수 이동, 경로 수·관계 밀도·시나리오 수를 바꾼다. 정확성 불일치는 즉시 중지한다. 실제 영향 집합이 자주 전체이거나 trail 비용이 절감분을 넘으면 B를 기각한다. Trail과 delta 계산은 기존 기법이며, 프로젝트 기여는 E/E의 정확한 영향 폐쇄·복구 보장에 한정한다.

## 5. 나머지 독립 가설의 계약

| 후보 | 의사결정·조건부 비용 및 반례 | 실험·선행연구 |
|---|---|---|
| C 비용 인지 | `score=E[positive_gain]/(predicted_validation_cost+eps)`; 예측은 순서만 바꾸고 검증 생략 금지. O(M log M), O(M)이며 정확한 상한 없음. 비싼 고품질 이동이 굶주릴 수 있다. | 동일 시간 및 후보 예산, 무작위/기존 순서·탐험 할당 ablation, 품질과 다양성 비교. [propagator priority](https://doi.org/10.1145/1452044.1452046)와 혼동 금지. |
| D 이웃 exact repair | `destroy(neighborhood); solve(fixed_outside); full_validate()`; 이웃 k에 최악 지수, 보존 O(model+solver). 최적 이웃 밖 필수 변경은 실패한다. | 동일 wall 예산의 Local/CP-SAT와 이웃 크기 ablation. [OR-Tools](https://github.com/google/or-tools)는 기존 CP 도구다. |
| E witness | `if witness_version_matches: recheck_witness(); else full()`; 제한된 저장 O(W), 확인 O(W); 불일치 witness는 후보 반증만 하며 feasible 증명 금지. 다중 issue 순서 보존은 full fallback. | witness 적중률·오검출 0·검사비 측정, 관계/공유자원 반례. [Advisors](https://www.gecode.org/papers/LagerkvistSchulte_CP_2007.pdf)와 차별점 검증 필요. |
| F prefix 결합 | `L=enumerate(left); R=enumerate(right); join_compatible(L,R)`; 반쪽 생성·저장 O(b^ceil(n/2)), 일반적인 쌍별 결합은 최악 O(b^n). 더 빠른 join은 별도의 구조·인덱스 증명이 필요하다. 전역 link/관계가 prefix 결합을 무효화한다. | 작은 완전열거와 exact objective 일치, cross-edge 밀도·메모리 cap ablation. [Constraint Programming and OR-Tools](https://developers.google.com/optimization/cp)와 비교. |

모든 후보는 hard constraint의 full 검증과 issue 순서를 보존하거나 명시적으로 다른 계약으로 별도 평가한다. 실험의 유의미한 임계값, seed 분할, warmup, 순서, 예산 및 실패 처리는 평가 전에 고정하며 기존 holdout에 맞춰 조정하지 않는다. 모델별 원시 데이터는 비공개이고 보고서와 계측 코드의 공개 가능 여부는 별도 검토한다.
