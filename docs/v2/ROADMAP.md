# 단계별 개발 로드맵 및 통과 조건
기준일: 2026-12-11. 아래 순서 고정 원칙. 단계 간 의존성과 검증 결과를 STATUS에 기록한다. 각 단계 종료 시 체크포인트 커밋과 증거를 남기고, 사용자 결정 또는 실사용 테스트가 필요한 단계는 확인 후 넘어간다. 실패하면 해당 단계 내에서 수정→재빌드→재검증한다.

| ID | 단계 | 주요 산출물 | 다음 단계로 가기 위한 통과 조건 |
|---|---|---|---|
| PHASE 01 | 전체 기능 기획 | 기존 기능 전수 목록; 유지/개선/통합/삭제/신규/보류 분류; 우선순위; 조작/서식 범위/파일 호환 요구 | 사용자 기능 범위 승인, 복잡한 설정 정리, 미확정 사항 기록 |
| PHASE 02 | UI·UX 기획 | 직접 조작 가능한 UI 시안(운영/편집/프리뷰/송출/환경설정); 키보드 흐름; 기본값; 설정 배치 | 사용자 화면·조작 방식 승인, 요구사항별 UI 위치/동작 명시 |
| PHASE 03 | 핵심 엔진 제작 | C++/Qt/CMake 기술 검증; 문서/레이아웃/재생/렌더러 독립 모듈; OS별 CI; 테스트 앱 | Windows/macOS CI 성공, 기본 재생/서식 자동 테스트 통과, 최소 테스트 앱 생성, Qt 라이선스/버전 검토 |
| PHASE 04 | 핵심 엔진 실사용 검증 | 성능 측정 도구; 프레임 타이밍; 자간/행간/빈 줄 및 재생 중 실시간 변경, 일반 속도 0 제한·보호 역재생·줄 이동 회귀 시나리오; 두 OS 테스트 | 사용자 실제 송출·서식 검증, 합의된 측정 기준 통과 또는 예외 명시 승인; 미해결 핵심 오류 없음 |
| PHASE 05 | 편집·대본 관리 및 제품 UI 기초 | 한글 IME, 단일 서식 도구 및 선택 범위 적용, 편집/검색/Undo, TXT 설정 포함/미포함/복구/호환 | 자동 회귀 + 두 OS 사용자 편집/저장/복구 테스트, 데이터 손실 없음 |
| PHASE 06 | 송출 기능 | 모니터 선택, 독립 출력, 전체화면, 반전, 리드선/마커, 동기화, 장애 대응 | 두 OS 실제 모니터 및 전체화면 테스트, 프리뷰·송출 일치, 장치 변경/종료 안정성 |
| PHASE 07 | 확정 부가 기능 | 단일/조합 단축키 지정·충돌 검사·안전 기본값, 내부 사용자 프리셋 및 TXT 입출력/기본 지정/공장초기화, 시간 측정 및 PHASE 01 승인 기능 | 각 기능의 자동/실사용 테스트 및 핵심 엔진 회귀 통과 |
| PHASE 08 | 통합 테스트·피드백 및 UI 완성도 | 통합 체크리스트, 사용자 피드백 목록, 수정 커밋, 재검증 | 승인 기능 전수 테스트, 피드백 처리 결과 기록, 미해결 차단 결함 없음 |
| PHASE 09 | 안정성·최종 검증 | 8시간 송출, 10만 자, 100회 시작/종료, 모니터/DPI/해상도/복구 시험, 릴리스 후보 | 합의된 안정성 목표 검증, 누락/미검증/예외 사용자 확인, 양 OS 배포 후보 검증 |
| PHASE 10 | 정식 배포 | 최종 승인, 버전/tag/release, Windows·Mac 설치물, SHA-256, 설명서, 변경이력, 라이선스/서명 안내, 복구 방법 | 사용자 최종 승인 이후 배포, 설치물과 소스 버전 일치, 배포/다운로드 검증, 최종 STATUS 기록 |

## 공통 검증 규칙
- 기획 단계에서는 실행 소스 변경/빌드를 하지 않는다. PHASE 02 조작형 시안은 기획 검증용이며 실제 C++/Qt 프로그램이 아니다. PHASE 03에서 신규 CI를 구성한다. 기존 main workflow의 성공 여부는 신규 CI 증거가 아니다.
- 신규 CI는 Windows x64/macOS ARM64 환경에서 소스 검사, 단위 테스트, 통합 테스트, 패키징, 설치물/체크섬 생성 및 진단 로그 업로드를 지향한다. CI 권한/트리거/서명은 실제 설정 및 결과로 확인한다.
- 테스트 데이터에는 한글, 공백, 여러 빈 줄, 긴 문장 자동 줄바꿈, 일부 글자/문단 서식, 마커, 다양한 속도 및 중간 이동 포함.
- 자동/사용자 수동/미검증 결과를 분리한다. 성능 지표는 OS/하드웨어/해상도/주사율/측정 시간과 함께 보관한다. 실제 FPS 측정 없이 60FPS 달성 주장 금지.
- 모든 오류는 재현 조건, 예상/실제 결과, 수정 커밋, 테스트 결과, 해결 여부를 기록한다. 차단 결함은 다음 단계 진입 금지.
- 기존 기능 삭제, 아키텍처 변경, 일정/목표 완화, 정식 배포는 사용자 결정 필요. 새 요청은 현재 단계에 맞게 반영하거나 후속 단계에 등록한다.
- 2.0의 첫 실행 빌드는 별도 테스트 식별자/경로를 사용하여 v1.2.7 사용자 데이터를 보호한다.

## PHASE 04 R2 — 사용자 요구 변경 (2026-12-11)
- R1 v0.4.1 사용자 추가 피드백: Ctrl+왼쪽 보호 역재생 및 음수 속도 변화, Ctrl 해제 후 일반 오른쪽으로 음수 감소→0→양수, 재생 중 편집창 위치 연동, 프리뷰 이동 시 편집창 읽는 줄을 하단 아닌 중앙에 배치. 개별 기존 검사 결과는 아직 미보고.
- R2가 이전 R2 UI/PHASE 04 R1의 hold-to-reverse/키 해제 즉시정지 규칙을 대체한다. 물리 Ctrl+← (macOS Qt MetaModifier 매핑), 2단위 감속; 양수에서 0을 거쳐 음수, -100~100 시험 범위. 키 누름 반복으로 연속 조절, 키 해제 후 역재생 지속. 일반 왼쪽/직접 입력/버튼은 역재생 진입·심화 금지, 일반 오른쪽/+는 음수 완화, 정확히 0에서 즉시 정지, 다음 + 입력으로 정방향 자동 재생(역재생에서 복귀하는 경우). 일반 정지 상태에서 양수 설정만으로 재생하지 않는 이전 규칙 유지. 명시 정지/처음/앱 비활성/긴 지연/문서 시작 도달은 역재생 0 정지. -100 한계, 2단위 및 정확한 0 경유는 시험 구현값.
- 편집창과 프리뷰 읽기 줄 중앙 연동. 재생/역재생 중 약 32ms 간격 편집창 스크롤만 동기화; 편집 커서/선택 유지, 현재 송출 스냅샷의 오프셋을 편집 저널로 매핑. 정지 중 프리뷰 이동은 커서도 이동하고 읽기 줄 중앙으로 스크롤. 문서 양 끝은 스크롤 범위 내 제한(빈 여백 추가하지 않음). 실제 편집/IME 및 프레임 영향은 사용자 검증 필요.
- v0.4.2 시험 후보. 이전 68개 통합 검사 기반으로 역재생 계약 변경에 따른 기존 검사를 수정하고 음수 속도 경계/중앙 스크롤/편집 선택 보존 추가. Qt 6.12.1 유지, main 보존. CI 미확정. 10만 자 전체 스타일 지연, 실제 GPU FPS 여전히 미해결. PHASE 04 유지.

## PHASE 04 R3 — 2026-12-14
- 사용자: Mac Ctrl+← OS 데스크톱 전환 단축키 충돌은 어차피 커스터마이징 가능하므로 넘어가자. 이 특정 검사만 PHASE 07 사용자 지정 키 및 충돌 검증으로 이관한다. 다른 물리 장비 테스트/성능 목표 완화 승인으로 해석하지 않는다. v0.4.2의 실제 사용자 검사 결과는 아직 미보고. PHASE 04 유지.
- R3 v0.4.3 성능 후보: 현재 전체 서식 변경은 모든 줄을 32비트 이미지로 재생성/압축하므로 비용이 큼. 일반 단일색 줄에서 각 alpha 값이 정확히 한 ARGB 값에 대응하는 경우 256-entry palette + 8-bit alpha index lossless compression 사용. 충돌하는 혼합색/동일 alpha 다른 ARGB는 기존 32-bit qCompress level 1 fallback. Pixel exactness preserved (not reduced color precision), no persisted format change. Existing 32MiB per-row and 128MiB snapshot limits, cancellation, old snapshot preservation and generation gates retained. Validate compressed size header and encoding before decode.
- Add all 256 alpha roundtrip, mixed-color fallback, reference raw roundtrip, malformed header/mode rejection, full 100k geometry equivalence and sampled pixel equality against same-input 32-bit reference, benchmark same CI run, retained 76 integration gates and pixel/anchor/selection safety. Report actual timings and cache bytes; no assumed speedup. Need physical FPS/latency; if optimization insufficient, investigate next hot path before phase advance. Qt 6.12.1 unchanged, no main change. CI pending.

## 2026-12-14 R3 결정
- Mac Ctrl+← OS 데스크톱 전환 충돌 검사는 사용자 승인에 따라 PHASE 07 사용자 지정 단축키 검증에 이관. 그 외 PHASE 04 실사용 및 성능 통과 조건 유지. R3 v0.4.3 양 OS 자동검증 PASS; PHASE 04 아직 완료 아님. 상세 증거 STATUS.md.

## PHASE 04 R4
- 재생 중 편집창 따라가기 ON/OFF (사용자 요청). 기본 ON, 정지 중 동기화 유지; OFF는 송출에 영향 없음, ON은 중앙 복귀 및 선택 보존. Windows R3 1–9 통과 및 60Hz rolling 60.1 FPS 증거 기록. 남은 실검증/긴 정지 1/전체 지연 및 R4 CI 미확정. PHASE 04 유지.

## PHASE 04 R5 사용자 요구 변경
- 개별 빈 줄 전용 설정 폐지, 전체 빈 줄 설정만 유지; 개별 간격은 행간. 음수 속도 유지 일시정지/재개, 앱 전환 재생 유지, 상하반전 추가. R5 정책이 과거 개별 빈 줄/포커스 정지 정책을 대체. 실제 Windows 결과 및 CI/남은 검증 STATUS 참조.

## PHASE 04 R6 사용자 요청
- 커서/선택 서식 실제값 표시(혼합 안내), 기울임/밑줄/취소선과 글자 음영, 독립 프롬프터 배경, 재생바 트랙 클릭 이동. 이전 보류 장식 정책 대체. Windows R5 1–12 성공, 실장비 성능 및 R6 검증은 유지. STATUS 참조.

## PHASE 04 R7
- 혼합 서식 안내 사용자 실패에 따라 독립된 안내 영역 및 다른 속성 목록으로 개선. 첫 글자 표시/선택 부분 적용 규칙 유지. R6 기타 기능 사용자 성공, 성능·Mac 검증 및 R7 CI 유지. STATUS 참조.

## Product UI direction — user preference 2026-12-14
- 사용자: 전반적으로 프로페셔널하고 고급스러운 UI, 현재 Engine Lab 디자인은 최종 제품에 부적합. 기능 검증용 임시 UI임을 명확히 한다.
- 제품 UI의 기초는 PHASE 05에서 편집 및 파일 관리와 함께 구현한다. PHASE 06~07은 동일한 디자인 시스템을 적용하고 PHASE 08에서 전체 UI 완성도, 시각적 통일성, 사용성, 사용자 피드백 및 디자인 승인 집중 검증.
- 제안: 전문 편집 소프트웨어 수준의 절제된 다크 톤, 정보 계층·여백·일관된 아이콘/상태 표시, 깔끔한 단일 서식 도구, 편집/프리뷰 분할과 하단 재생 제어, 우상단 설정. 특정 제품 외형 복제 아님. 기존 승인 조작 흐름/접근성/가독성 유지, 고 DPI 및 최소 창 크기 검사, 무거운 시각 효과 금지. 실제 제품 시안은 구현 전 제시 및 검토. 현재 확정된 것은 디자인 품질 방향이며 세부 색상/레이아웃은 사용자 승인 전 제안이다.

## 2026-12-14 R8 사용자 결정 / R9
- Mac 실장비 사용 테스트는 완성 후 진행한다는 사용자 명시 요청에 따라 PHASE 04~08의 Mac 수동 검사를 PHASE 09 완료 제품 검증으로 이관. 각 단계 Windows 실사용 및 Windows/Mac 자동 검사 유지, Mac 실검사 면제/통과 아님. 정식 배포 전 Mac 검증 필수. Windows 전체 자간 변경 체감 약 3초는 R9 최적화 및 검증 대상, PHASE 04 유지. 상세 증거 STATUS.md.

## PHASE 04 R10 사용자 승인
- 화면 우선·화면 밖 선행 계산·속성별 계산·이미지 재활용·GPU 확대·추가 병렬 모두 사용자 승인. R10A–D 독립 단계로 검증, 성능 이득과 기존 정확성/안정성 증거 필수. 세부 순서/안전 기준 STATUS 및 PROJECT_SPEC 참조. Mac 실검사 PHASE 09 유지.

## R10A 검증 완료 / R10B 진행
- R10A 양 OS 129/129 PASS, 100k 행간 발행 26.3/45.9ms 자동 검사. R10B 정확한 투명 여백 제거와 소형 GPU 텍스처 업로드, 원본 복원 및 컬러 폴백 검사. 색상 자체 재계산 생략은 미적용. R10C/D 및 실사용 최종 성능 검증 유지. STATUS 참조.

## R10B accepted / R10B2 candidate
- R10B exact crop CI accepted, Windows/Mac 129/129. R10B2 v0.4.12 uses existing bounded lanes for large all-ink invalidation with compatible font; exact serial reference and whole foreground GUI timing/pixels required on both OS. No claim of color target, no unsafe palette recolor. R10C viewport-first and R10D adaptive lanes remain after evidence gate. STATUS contains measures, artifacts, pending actual tests.

## R10B2 accepted / R10C1 candidate
- R10B2 131/131 on both OS. R10C1 v0.4.13 geometry and priority range raster split core equivalence/cancellation gate; then C2 live coherent viewport readiness, seek/reverse/reopen and first actual screen latency. Do not count core stage timing as GUI or physical GPU speed; retain R10D adaptive lanes and final physical gates.

## R10C1 accepted / R10C2 candidate
- C1 exact core both OS PASS, 131/131 GUI. C2 live viewport early publication, prioritized bounded worker and coherent fallback, measure actual rendered pixel probes and seek hold. Full logical timeline currently commits with complete raster; further C work must improve/validate navigation, latest timeline and rapid changes, GPU and memory. R10D and physical gates remain. STATUS evidence.

## R10C2 accepted / R10C3 candidate
- C2 137/137 both OS, priority actual software-rendered pixel probes recorded, latency targets not yet achieved. C3 latest logical geometry and timeline at first viewport, staged seek/reverse/reopen/rapid changes and hold duration; CI gate before further GPU/latency work and R10D. Mac physical PHASE 09; Windows final consolidated.

## R10C3 accepted / R10C4 candidate
- C3 149/149 both OS. C4 actual viewport first and shared worker-decoded image cache with per-view cap, phase timings and upload counters; verify both OS then review R10D adaptive lanes and further measured GPU/latency work. Windows consolidated, Mac physical PHASE 09. Targets still open.

## R10C4-R1 gate
- Correct near-aspect integration margin classification, require exact centered fit and deterministic actual letterbox pixels, then rerun both OS. No R10D until C4 accepted. Prior v0.4.15 fallback.

## R10C4-R1 accepted / R10D1 candidate
- R1 157/157 both OS. D1 adaptive bounded raster lanes and same-input comparison to capped two/serial, live bounds plus prior regression tests. D2 review results, geometry/latency and diagnostic footprint if needed; physical Windows consolidated after automatic evidence, Mac PHASE 09. Targets not waived.

## R10D1 accepted / R10D2 candidate
- D1 both OS 158/158, Mac cancelled retry succeeded, lane policy verified; D2 exact foreground-only geometry reuse and fixed diagnostic footprint. Review actual first-frame/full metrics and eligibility after both OS CI before further optimization/Windows consolidated physical tests. Mac PHASE 09. No waived targets.

## R10D2 accepted / R10 consolidated physical gate
- Both OS 160/160, v0.4.19 accepted sample-only package. Perform focused Windows 100k real-device tests (follow ON/OFF, live styles, navigation/rapid changes, reopen, actual cadence, diagnostics and resource observations), review remaining goals including full <1s, correct any issues or obtain explicit exception. No PHASE 05 implementation before PHASE 04 gate and UI design approval. Mac real device PHASE 09. No source change for this evidence-only checkpoint.

## PHASE05 design entry (2026-12-14)
- R10 user overall performance satisfaction and next request; subjective acceptance only. Enter PHASE05 design review; do not represent PHASE04 quantitative physical gate as passed or waived. Carry unresolved actual performance evidence to final gate, revisit on regression. PHASE05_PRODUCT_PLAN.md R1 proposal/HTML layout only. Native implementation awaits UI approval; then shell, editor, TXT compatibility and atomic lifecycle/recovery, focused tests. Mac actual PHASE09. Main unchanged.

## PHASE05-01 candidate
- R1 design direction accepted by next instruction. Implement native shell on v0.4.19 verified core, v0.5.0 candidate, both OS CI plus existing engine regressions. Following 05-02 editor functions, 05-03 TXT, 05-04 lifecycle/recovery, 05-05 Windows physical. Mac physical PHASE09, quantitative R10 still tracked.

## PHASE05-01 accepted / PHASE05-02A candidate
- Both OS 167/167. Split 05-02 into A find/replace, B complete undo/redo and editing/clipboard safety, C independent zoom and further IME/editor regression as needed. Each requires dual OS CI. File/TXT and recovery remain 05-03/04. Windows consolidated physical later; Mac PHASE09. No performance waiver.

## PHASE05-02A-R1 candidate
- Requested same-phase enhancement: default ignore line breaks in search; exact LF remains supported, protect replacement unless intentional. Both OS full CI required before 05-02B. Clickable Success/Failure user controls in CI guidance, independently verify actual state. STATUS details.

## PHASE05-02B1 candidate
- A-R1 both OS 187/187. B1 native undo history global font/blank and toolbar buttons; B2 safe clipboard and remaining background history; C independent zoom/input. Both OS CI before progression. Physical gates unchanged.

## PHASE05-02B1-R1 gate
- B1 core failure both OS; R1 fix special first paragraph format restoration, dual OS core and all GUI/package regression required before B2. Last accepted v0.5.2. No bypass.

## PHASE05-02B2 candidate
- B1-R1 both OS 197/197. B2 clipboard default plain/explicit safe rich and background history, core+GUI tests; both OS CI before C independent zoom and input verification. Physical gates unchanged.

## PHASE05-02C candidate
- B2 both OS 209/209 accepted. C v0.5.6 independent view zoom with exact document/engine invariance and synthetic IME, both OS CI before 05-03 TXT format/compatibility proposal. Physical checks at 05-05 and PHASE09; no performance waiver.

## PHASE05-02C accepted / handoff
- Both OS 225/225. PHASE05-03A legacy v1.2.7 TXT compatibility investigation and format proposal next; then codec and roundtrip tests, PHASE05-04 safe file lifecycle/recovery, 05-05 Windows physical. Mac physical PHASE09. PHASE05 not yet complete. No new runtime changes in handoff.

## PHASE05-03B candidate
- Approved 05-03A; v0.5.7 pure native TXT codec, separate CTest. Gate both OS successful engine/codec tests and packaged 225 existing integration assertions, then 05-03C legacy converter, 05-03D document integration; 05-04 lifecycle. No real file UI until safe; no performance waiver.

## PHASE05-03C1 candidate
- 05-03B accepted both OS 52 TXT/225 integration plus engine tests. v0.5.8 C1 legacy global conversion candidate, then C2 partial HTML mapping after dual OS gate; encoding review, 05-03D document integration and 05-04 lifecycle remain. No performance waiver.

## PHASE05-03C2 candidate
- C1 accepted v0.5.8 52/28/225 both OS. C2 v0.5.9 inert HTML subset conversion and regression tests; after dual OS pass finish remaining encoding/actual DOM fixture evidence before 05-03D. File lifecycle 05-04, physical gates unchanged.

## PHASE05-03C3 candidate
- C2 accepted v0.5.9 both OS 52/51/225. C3 v0.5.10 explicit Korean encoding and required real legacy writer DOM fixture gate, both OS CTest. After verified pass proceed 05-03D document integration, then 05-04 lifecycle. No main changes/performance waiver.

- C3-R1 accepted v0.5.10, run 49309589420 both OS 68 TXT/51 legacy/24 real DOM/225 integration; see STATUS for evidence.

## PHASE05-03D1 candidate — v0.5.11
- Split D into D1 read-only actual QTextDocument capture and detached restore, D2 live editor/controller baseline tracking and controlled swap/atomic failure, D3 actual preview/output pixel/geometry/history regression and export contract before file lifecycle 05-04. D1 new script_document.hpp/cpp uses explicit caller-owned global brush/row/alignment baseline, actual document default font/global blank and explicit canvas background; no arbitrary caret sampling. Collect text from blocks and verify raw text (NBSP, tabs, ZWSP, UTF16 offsets, leading/trailing empties), supported sparse character properties, block initial char format separately, row/alignment, no brush versus solid RGBA. Reject unsupported format/object/gradient/soft separators or invalid schema; no silent clamp. Detached document built with undo disabled, validated native value and exact raw text/offsets, clean history/modified flag; plain import uses supplied baseline only. No live editor swap, no file actions, no renderer changes, no disk I/O. Full native QFont attributes outside schema, exact raster/resolve-mask fidelity, brush inheritance normalization and baseline ownership/history require further validation. New script_document_tests offscreen CTest uses real Qt document, captures read-only, checks rich ranges/first-empty-terminal initial styles, plain baseline, failure isolation, deterministic recapture of supported properties, 100k memory-only test. Existing 4 CTest targets and 225 GUI checks retained. Both OS CI pending, no physical/performance waiver, main unchanged, no release. Next D2 only after successful logs.

- D1-R1 accepted v0.5.11 source de30d681df5d6169265c97827b227269feaed970 run 49378661577 attempt 2 both OS TXT68/legacy51/DOM24/document22/GUI225; see STATUS for evidence.

## PHASE05-03D2 candidate — v0.5.12
- Live internal memory-only capture and validated document replacement integrated in Lab; separate global row/alignment/brush choices recorded with native undo commands for whole-document formatting, selection changes do not replace globals; staged documents initialize choices. Document default font and blank factor retained as existing actual values; independent background state used. No arbitrary caret-based global inference. Reconnect document-specific layout and search signals on swap; editor undo/redo signals remain attached, clean new history, cursor and reading position reset, playback paused, view zoom retained. Cancel obsolete worker generation and reset logical/render snapshots; explicit null Surface snapshot discards old scene graph (normal incomplete viewport retains prior valid scene unchanged). New generation then publishes through existing worker path. Invalid staged data does not mutate live document or engine. Internal controller only, file actions remain disabled until 05-04 dirty/path/atomic/recovery lifecycle. Added packaged real GUI assertions for baseline whole/partial/undo/redo, read-only capture, invalid input isolation, actual swap, preview+output generations, plain baseline, new document edits/undo/redo/search; prior 225 assertions and all five CTest targets retained. Actual CI pending; no claim of exact raster or cross-renderer fidelity. D3 next after verified pass: actual before/after pixel/geometry evidence, canonical capture/restore and pure export contract, unsupported property/empty paragraph details, pending numeric and physical tests not waived. Main unchanged, no release.

- D2-R1 accepted v0.5.12 source 24e3ae42cdb5c26b8f3763c75d15d699e7a1432d run 49387996544 both OS TXT68/legacy51/DOM24/document22/GUI249; see STATUS for evidence.

## PHASE05-03D3 candidate — v0.5.13
- Pure text export separate read-only contract `exportPlainDocument`: exact raw UTF8/LF, no metadata, reject unsupported structure/soft separators/invalid body, independent of unsupported character formatting. Global brush capture now refuses unsupported brush via missing schema key, canonical sparse brush equal to global omitted, explicit NoBrush against solid global retained. Native initial format/font/paragraph schema otherwise unchanged. Added fresh independent full-layout row offset/length/y/height/naturalHeight/enterX/rasterHeight and exact reconstructed row pixel comparisons on actual rich Qt document and long wrapped fixture, plus all 5 actual legacy DOM writer files converted through Qt stage/capture/native restore; required fixture passed into document CTest. GUI real editor fixture with supported mixed formatting, canvas background, blank and align: pure export preserves selection/history/dirty/generation; independent new generation, deterministic recapture bytes, all row geometry/pixels, exact grabbed preview/output images at two positions. Existing 249 GUI assertions and 5 CTest targets retained. These are same-OS synthetic Qt/software renderer comparisons, not cross-OS font equality, legacy Electron screenshot equality, GPU or physical display validation; no comprehensive unsupported QFont attribute coverage beyond supported schema, no new runtime file access. CI pending; 05-04 safe file lifecycle next only after verified dual OS gate, potentially further D3 fixes if exact equality fails. No main change, no release, no physical or numeric performance waiver.

- D3-R1 accepted v0.5.13 source ed21b7405c8cb0367c7e147eb2d2fe630c27c122 run 49390415922 attempt 2 both OS TXT68/legacy51/DOM24/document60/GUI259 plus exact same-OS render matches; see STATUS for evidence.

## PHASE05-04A candidate — v0.5.14
- Split lifecycle into A bounded filesystem primitive and conflict checks; B document lifecycle/path/dirty/signature, explicit legacy Save As, save failure/cancel, new/open/save/save-as/export and close guards; C independent recovery drafts and restore/discard/cancel, isolated app data and startup/multiple-instance protection; further substeps if needed. A implements script_file.hpp/cpp: canonical existing parent path, refuse final symbolic links, nonregular/oversize/unreadable files, explicit Missing vs Present vs Error, bounded 64 MiB reads, SHA256 exact bytes+size+path stamp, optimistic pre-write and immediately pre-commit conflict checks. QSaveFile with direct-write fallback disabled, cancel temp write on mismatch/short write, report success only after commit. No lock across other apps/processes; race between final check and rename, filesystem/OS durability, hard links, case aliases, access-denied detection, network filesystems and actual disk-full/permission failure require further consideration/test, not claimed solved. New script_file_tests real isolated QTemporaryDir tests create/replace/roundtrip, same-size same-timestamp external edit, deletion, stale/missing destination, empty files, pure export, oversized read/write, directory/vanished parent and POSIX symlinks (Windows link privileges not assumed), normalized parent. No user data, no actual file menu enabled until B and recovery readiness; previous five CTest targets and 259 GUI checks remain. No main edits or release. CI pending, B only after verified Windows/Mac pass. Physical Windows 05-05 and Mac 09, all previous numeric goals retained.

- 05-04A accepted v0.5.14 source 3e97a34e77e4acb707b9e7ea469a4b83d9d6b0ca run 49402990428 both OS CTest6/6, file29/32, TXT68/legacy51/DOM24/document60/GUI259; see STATUS for evidence.

## PHASE05-04B candidate — v0.5.15
- File menu, top New/Open/Save buttons and standard Qt file shortcuts connected; Save As, plain export, explicit raw-text open and CP949/EUC-KR modes. UTF-8 default; legacy envelope decoded via existing converter; warnings require acknowledgement. Native settings save default. Conservative decision: all non-native imports (including ordinary plain, forced plain, edited body, legacy, explicit Korean encoding) protect original and require distinct Save As. Native source saved only against observed stamp; same-path Save As cannot bypass conflict, plain export cannot overwrite active source. Other destination replacement requires explicit confirmation against observed bytes. Path aliases case-insensitive refusal on both platforms, not full filesystem lock/identity proof. Read/stage before dirty guard, recheck source after guard, install only after validation. New/close/diagnostic long-text replacement use save/discard/cancel guard; failed/cancelled save cannot authorize abandoning unsaved edits. New clean draft retains current document global baseline; diagnostic draft dirty. Native modified flag plus canonical SHA256 signature checked at guard, clean only after commit; cheap status refresh via modificationChanged. Pure export does not change active path, history, selection or dirty. Real QTemporaryDir GUI integration exercises file commands/guard boundary decisions, conflict, invalid input, save-as, background undo and state, preserving all 259 previous GUI checks and 6 CTest targets. Native OS dialog keyboard focus/shortcuts, window close/quit UX, genuine disk-full, permission and race durability still require further evidence; tests inject guard decisions, not full OS modal automation. No automatic recovery yet; explicit settings warning, no recovery files or startup restore. C next after verified dual OS gate: independent app data drafts, multiple instance isolation, crash restore/discard/cancel; then 05-05 actual Windows, Mac 09. No main changes or release, no numeric waiver.

- 05-04B accepted v0.5.15 source 1cb870e4c92f7c71f2b0e7422dec4f14a12112d2 run 49413207536 both OS CTest6/6, TXT68/legacy51/DOM24/document60/file29/32/GUI287; see STATUS for evidence.

## PHASE05-04C1 candidate — v0.5.16
- Split C into C1 recovery storage primitive, C2 live periodic checkpoint/startup restore/discard/cancel and lifecycle integration, further crash-process evidence if needed. C1 adds script_recovery.hpp/cpp with fixed draft.recovery slot in app-owned absolute directory, QLockFile exclusive writer (no age-only expiry), POSIX owner-only directory, reject final symlink and unsafe slot, bounded native TXT payload with canonical JSON header magic/version, length, SHA256 of source hint plus NUL plus exact payload. Hint is display-only, not destination authority. QSaveFile atomic write via existing primitive, repeated identical checkpoint no rewrite, invalid/corrupt previous slot not silently overwritten, explicit discard of fixed regular file only; destructor releases lock and retains draft. Dedicated CTest QTemporaryDir tests exact data, source sentinel preserved, second writer refused, scope reopen retention, replacement, checksum/duplicate header rejection, explicit discard, invalid inputs and POSIX links. Existing 6 CTest and 287 GUI checks retained. No live recovery timer or startup dialog yet; manual saves still required. C2 must use QStandardPaths isolated v2 app-data path, never overwrite source from recovered hint, restored draft dirty and Save As only, startup cancel must preserve and not overwrite, clear only after confirmed successful save/discard/replacement, avoid GUI stalls and ensure errors visible. Need actual process crash/stale lock testing, OS ACL/durability and physical tests; current test uses scope exit, not crash. No encryption, no cross-process lock against unrelated external writers; local draft may contain sensitive script. No main changes/release. Dual OS CI pending, no numeric or physical waiver.

- 05-04C1-R1 accepted v0.5.16 source b5e655e48e554a0f7b9f86ff8f2905b0f9547728 run 49416597960 attempt 2 both OS CTest7/7, recovery29/34, file29/32, TXT68/legacy51/DOM24/document60/GUI287; see STATUS for evidence.

## PHASE05-04C2 candidate — v0.5.17
- Normal launch attaches recovery-v1 under QStandardPaths::AppLocalDataLocation (v2 app identity), exclusive writer; on unavailable lock/path refuse startup with explanation rather than silently operate without recovery. CI --integration and --smoke bypass user data. Startup checks slot: valid Restore/Discard/Cancel, corrupt Discard/Cancel only, explicit destructive confirmation default No; Cancel exits preserving bytes, Restore installs validated native draft dirty, no active filename, preserves checkpoint and requires Save As away from known original hint. Hint display-only, not path opened/written; known same-path refusal; manual save/open in private recovery directory refused. Periodic 10-second timer uses document-change generation including background custom history and document replacement; skip active modal dialogs; changed dirty document captured and atomically checkpointed, no change no work; clean undo removes stale draft. Recovery label displays last success/failure; failures retain last valid checkpoint, retry. Successful native save and successful guarded new/open/diagnostic replacement clear recovery; failed/cancelled save or pure export does not; normal close after guard clears, on cleanup failure explicit confirm exit preserving data. No automatic overwrite original. Test injection uses QTemporaryDir and 40ms real QTimer, guard choices instead of native modal automation; text/style/background, startup cancel/lock/corrupt discard, original sentinel, save failure/export/replacement/undo and background-only checkpoint, read-only renderer state. Existing 287 GUI and 7 CTest targets retained. Default interval and single-instance startup refusal are conservative assistant decisions. Capture/encode and disk I/O synchronous on GUI thread once per changed timer tick; performance impact (particularly playback/large rich docs), actual killed-process/relaunch, stale lock recovery, OS modal/quit and ACL/durability still unverified. C3 crash-process and cost evidence before 05-05; consider worker optimization if measured need. Auto recovery is not normal Save, no guarantee latest <10s edits or abrupt power loss; local recovery is not encrypted. Main unchanged, no release or numeric waiver. CI pending.

- 05-04C2 accepted v0.5.17 source b5ba69bfb9ace1b89423399e7b40b5d868a1b8fc run 49420941951 both OS CTest7/7, recovery29/34, file29/32, TXT68/legacy51/DOM24/document60/GUI312; see STATUS for evidence.

## PHASE05-04C3 candidate — v0.5.18
- Add explicit packaged executable --recovery-probe mode restricted to caller's isolated sentinel directory, no user recovery paths. Actual Lab controller and real accelerated 40ms timer write dirty rich fixture and source hint, then child reports READY and stays alive. Packaged parent verifies independent process lock refusal, forcibly kills writer via QProcess, checks persisted draft and stale lock remain, launches fresh same executable and exercises startup Restore through injected choice, verifies dirty untitled/protected state, text, color, background, original unchanged and refused save to original; requires successful child exit and evidence. No simulated graceful exit substituted for kill. No actual power-loss/during-commit claim; startup modal choices still injected, normal 10-second timer unchanged.
- Instrument GUI capture+encode/hash, recovery validation+I/O and total checkpoint wall times. Packaged integration adds >=100k UTF16 mixed-format fixture, real preview/output and forward playback, follow off/on, accelerated 500ms timer after settled baseline; report RECOVERY_PERF with callback FPS/p95/max, GUI tick max gap and >250ms gap count, require exact recovered text, unchanged layout generation and continued forward playback. Callback metrics use existing rolling frame meter and hosted software backend, not isolated panel scanout or statistical benchmark. No hard FPS claim; inspect measured logs before next stage, optimize if significant cost (including worker split if needed). All existing 312 GUI assertions and seven CTest targets retained; new process/metrics assertions not yet verified. Physical Windows 05-05, Mac 09, no quantitative acceptance waiver. No engine policy change, main unchanged, no release. If dual OS gate passes and measured costs acceptable for current development gate, move to 05-05; otherwise fix/optimize C3 first.

- 05-04C3 functional gate accepted v0.5.18 source ebebcefd3468f8a034cc196fba773a389cb88e17 run 49422439188 CTest7/7 and GUI334 both OS, actual force-kill restore passed; C4 added before physical test because synchronous recovery cost up to 118ms; see STATUS.

## PHASE05-04C4 candidate — v0.5.19
- Added after C3 measured 35–125ms GUI gaps during synchronous checkpoint; assistant decision to optimize before 05-05. Separate structural QTextDocument value extraction on owner thread from strict codec validation; public captureDocument still validates as previously. Recovery only uses unvalidated value temporarily, worker must encode/validate before any storage. Single std::async worker for native encoding/hash, clean comparison, validation and atomic recovery I/O; nonblocking future polling in existing tick, one in flight, captured generation only acknowledged, newer edits stay pending. Explicit native save/new/open/close cleanup drains worker before deleting slot, destructor waits before store destruction; no concurrent writer and no late stale recreation. 10s interval and original recovery lock/format unchanged. Explicit lifecycle actions may still wait for current worker; GUI structural extraction remains synchronous and must be measured, disk/power loss and physical panel behavior not guaranteed. Add generation race and pending cleanup assertions; previous C3 process-kill and all 334 GUI assertions/7 CTest targets retained. FrameMeter reset for independent 1500ms baseline and checkpoint windows, 300ms warmup; GUI capture/worker encode/worker validate-I/O separately reported, total is capture plus worker execution, excludes dispatch/poll latency. No hard hosted FPS threshold; compare actual logs and decide if further optimization needed, do not waive real numeric/physical gates. Main unchanged, no release. CI pending.

- 05-04C4-R1 accepted v0.5.19 source 5d40aaca6881d83eac05cd52e81448462d7db1fe run 49426161216 attempt 2, both OS CTest7/7 GUI339, actual crash restore, GUI capture10.9–18.7ms, checkpoint max GUI gap25.1–40.9ms, 0 >250ms playing gaps, see STATUS for evidence. PHASE05-04 automatic scope complete; PHASE05-05 Windows physical pending, use PHASE05_USER_TEST_PLAN.md and pinned artifact 16827571276. Mac actual PHASE09; numeric/physical open gates not waived. Docs-only handoff, no runtime version change. PHASE06 blocked pending user results.

- 2026-12-15 PHASE05-05 Windows v0.5.19 physical user results 25/25 (A7/B7/C5/D6), Windows11 Pro FHD60Hz one display, OFF/ON preview/output 60.0–60.1FPS rolling, playing gaps0/paused3, layout713.1ms, publish723.1ms; scene metric22074.6ms unresolved, other operation-specific targets remain open. See STATUS for full evidence. PHASE05 functional gate accepted. PHASE06-01A proposal in PHASE06_OUTPUT_PLAN.md; await design approval before runtime changes. Mac actual PHASE09. No version increment/release/main edit.

## PHASE06-01A approved / 06-01B candidate — v0.5.20 (2026-12-15 KST)
- User explicitly approved 06-01A and requested 06-01B. Implement pure output_screen.hpp/cpp selection policy and actual Qt QScreen inventory in Lab; read screenAdded/Removed, primary change, geometry/available geometry/DPI/refresh signals and refresh on menu open. Store process-local monotonically increasing token per live QScreen, never persist token. List primary first then deterministic logical x/y/name/token order, auto prefers first eligible non-primary then primary/single screen. Logical coordinates may be negative, scale and refresh are Qt-reported, not guaranteed physical pixel resolution or panel cadence. Invalid geometry/duplicate tokens excluded.
- Explicit selection binds to current session token and identity; missing/changed live token never silently falls back/rebinds. Local QSettings OutputMonitorV1/preference records auto or hashed identity based on serial/vendor/model, weak name/vendor/model fallback; common generic serial treated weak. Unique strong remembered match binds to live token; missing/ambiguous/weak choice requires deliberate re-selection even when topology later resolves. Duplicate/anonymous live objects can be selected explicitly; anonymous choice cannot be restored automatically. Conservative identity policy is best-effort Qt metadata, not proof of physical device identity (e.g. duplicated/fabricated serial); do not route on ambiguous match. No raw serial in UI/diagnostics, no portable TXT change. CI/smoke/recovery-probe skip user monitor settings, test isolated INI.
- Compact header monitor menu displays current automatic/explicit selection or confirmation required and details in tooltip/menu (name/model, primary, logical size, coordinate, scaling, refresh); settings page shows current selection. Selection locked while existing output test window visible. Existing QQuickWindow test output remains unchanged, windowed, NOT routed to chosen screen; menu/tooltip clearly identify next-phase routing. No fullscreen, actual device placement, sleep inhibition, hotplug stop controller or geometry/marker change yet. Next 06-01C actual native output lifecycle/controller; 06-04 physical hotplug and scene timing audit. Preserve prior 339 GUI assertions and 7 CTest, add pure topology/identity CTest and actual hosted Qt inventory/controller/preference integration. No claim physical multi-display tests; Mac physical 09. 05-05 performance open items unchanged. CI pending. Main unchanged, no release.

- 06-01B-R1 accepted v0.5.20 source 2621b44901f13cbc3aece0cc1d67b673ef85a0b1 run 49435524145 attempt 2 both OS CTest8/8 GUI348 screen29; see STATUS for evidence.

## PHASE06-01C1 candidate — v0.5.21
- Split 06-01C into C1 native screen placement/fullscreen/session safety and C2 F5/F11/Esc/double-click/gather/control policies to isolate regressions. Start/stop real QQuickWindow on selected QScreen: setScreen before native show, explicit logical geometry centered within available area, one screen windowed, >1 screen fullscreen on real launch; hosted regression default windowed. Preserve existing shared Surface snapshot/options/position and fresh native window per reopen; output cursor blank, no operator UI. Fullscreen toggle via bottom button; request full screen bounds (not available area), restore previous normal geometry clamped to available area on windowed return. OS async geometry/taskbar/Dock behavior physical validation pending. Output session pins current token+identity; no automatic reroute even if automatic preference changes. Screen inventory refresh and native screenChanged check target; hide/close and pause with persistent operator warning on lost/mismatched target. Deliberately moving a window across screens also stops it for now (conservative routing safety); C2 gather is explicit authorized move. Screen removal race/OS compositor may move surface before Qt notification; no claim zero wrong-screen frames until physical testing. Ordinary close/stop preserves rehearsal playback and document. No change to engine, storage, recovery, or file schema.
- Retain all 348 GUI checks and eight CTest, add actual hosted selected-screen render/fullscreen state and windowed return/pixel/revision/position checks, simulate lost target via invalid pinned token and verify safe stop/explicit restart. Physical multi-monitor, DPI, taskbar/Dock, actual hotplug and same-target geometry reconciliation remain later gates; C2 key controls/gather and 06-04 robust device changes, sleep inhibition and scene timing audit pending. Current fullscreen intent may differ transiently from OS-reported state; verify before claiming accepted. No actual release, main unchanged, Mac physical 09, outstanding performance metrics unchanged. CI pending.
