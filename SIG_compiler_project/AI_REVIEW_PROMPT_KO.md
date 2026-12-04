# 다른 AI에게 전달할 검토 요청

`/home/junyeong/sig_project/RT_MLIR_review_handoff_2026-12-03.zip`을 풀어 전체 명세서, 현재 구현, 보고서를 확인한 뒤 **읽기 전용 독립 검토**를 해주세요. 이 ZIP은 검토용 스냅샷이며, 세션의 통합 작업 root는 `/home/junyeong/sig_project/`입니다.

## 프로젝트 상태와 제한

- 대상은 Jetson AGX Orin, L4T 39.2.1, Ubuntu 24.04.4, CUDA 13.2.86입니다.
- M1의 K0 Vector Add, K1 Naive GEMM, K2 Tiled GEMM, K3 Output-row Slicing 코드가 있습니다.
- 코드 리뷰에 앞서 GitHub website mirror의 최신 `SIG_compiler_project/log.md`를 읽고 다른 AI가 이미 남긴 findings와 중복되지 않게 해주세요. 로그는 수정하지 마세요.
- 컨테이너에서 `sm_87` 컴파일은 통과했고, host-only 계약 테스트는 1/1 통과했습니다.
- **GPU 커널 실행, CUDA Runtime device query, 수치 정확성의 GPU 검증, 성능 측정은 아직 하지 않았습니다.** `rtmlir_cuda_correctness --gpu`는 실행하지 마세요. 장비의 `aisa-vla-orin` workload가 실행 중입니다.
- 코드를 수정하지 말고, 시스템/컨테이너/전력 설정을 변경하거나 프로젝트 로그를 수정하지 마세요. 이번 요청은 리뷰만입니다.

## 검토 항목

1. **K0–K3 정확성:** 포인터·shape·range 검증, M/N/K 경계, 비타일 크기, overflow 위험, tiled GEMM shared-memory 동기화, K-axis 전체 reduction, output-row 범위의 완전성·비중첩성을 확인하세요.
2. **테스트 설계:** host 계약 테스트와 GPU correctness harness가 실제로 무엇을 검증하고 놓치는지 확인하세요. M=17에서 1/2/4/8/16 slicing과 one-row/tail 경계, CPU reference, FP32 tolerance `8 * FLT_EPSILON * K * (1 + |reference|)`의 타당성을 검토하세요. 아직 실행하지 않은 GPU 테스트가 통과했다고 가정하지 마세요.
3. **빌드/컨테이너:** CMake 타깃과 `sm_87` 설정, host CUDA 13.2 read-only bind mount, NVIDIA runtime 사용이 이 장비에서 보장하는 범위와 미검증 범위를 나눠 평가하세요.
4. **명세 대비 진척:** 현재 결과를 M0/M1 완료로 과장한 부분이 있는지 확인하고, 실제로 남은 M1 필수 항목을 정리하세요. 특히 runtime scheduling, CUDA Event/CPU timing, HP/LP workload, Nsight timeline, stream-priority baseline을 확인하세요.
5. **신규성 위험:** `docs/related_work_matrix.md`와 `docs/novelty_risk.md`를 점검하고 RTSS 2025 chunk scheduling, Orion, REEF, Quilt, RTInfer, DySM와의 구별이 근거에 맞는지 검토하세요. “최초/신규” 같은 주장을 새로 만들지 마세요.

## 결과 형식

- 발견 사항을 심각도 순으로 먼저 제시하세요.
- 각 항목에 정확한 파일 경로와 줄 번호, 실패 메커니즘, 최소 수정 제안을 포함하세요.
- 실제 결함, 잠재 위험, 검증 대기 항목을 구분하세요.
- 결함이 없으면 핵심 미검증 위험과 다음 안전 검증 단계만 제시하세요.
- 리뷰 외의 코드 수정, commit, push는 하지 마세요.
