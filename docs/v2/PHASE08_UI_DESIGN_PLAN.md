# PHASE 08 — 최종 UI 디자인 A안 (검토용)
2026-12-16 KST. v0.5.63 검증 기준. 디자인 기획만 시작, 실행 소스 변경 금지 until approval.
## 사용자 검증
v0.5.63 사용자 8항목: 1 전체화면 화질 NOT TESTED, 2 멀티 모니터 NOT TESTED, 3 마커 PASS, 4 파일명 PASS, 5 한글 TXT 저장·열기 PASS, 6 메모장 설정 수정 PASS, 7 본문 수정 PASS, 8 기존 기능 간단 재검사 PASS. 추가 의견 없음. F1/F2/F3 physical correction accepted. Earlier 15/18 v0.5.57 accepted functional reports retained. No new monitor configuration or numerical metrics. Two physical items remain open and must be reviewed before release, not waived. UI proposal may be prepared independently; no claim PHASE06/08 gate fully met.
## 시안
[Studio_Prompter_Phase08_Design_A.html](prototypes/Studio_Prompter_Phase08_Design_A.html)
독립 HTML, 외부 라이브러리/네트워크 없음. UI 배치 검토용. 브라우저로 열기. 분할 드래그/키보드, 전용 보기, 편집 샘플, 검색창 열기, 편집 확대, 정렬, 리드선/Enter 표시 예시, 상태 버튼, 설정 탭 지원. 시간/송출 상태/마커/서식 도구는 시각적 샘플 또는 안내이며 실제 기능/파일/장치/시간 계산/단축키 검증 아님. 실제 방송 금지. 브라우저 실행/스크린샷 검사 미수행, native CI 불필요(문서만 변경).
## A안 제안
- 차콜 #15171b, 패널 #1c1f25, 툴바 #22252c, 포인트 블루 #4c8edb, 본문 명암 대비. 송출 시작 blue / 종료 muted red, 상태 문구 함께 표시. 색만으로 상태 표현 금지.
- 상단 파일명/저장 상태, 새 파일/열기/저장, 설정/모니터/송출. OS 파일 메뉴 및 안전 확인 유지.
- 두 서식 행: 실행 취소/글꼴/크기/굵기/기울임/밑줄/취소선/색상/음영/배경/정렬, 다음 행 자간/행간/전체 빈 줄/붙여넣기/마커. 기존 단일 속성 컨트롤과 혼합 안내 보존.
- 중앙: 편집과 프리뷰 최대 공간, 드래그 분할, 편집창 검색/따라가기/확대, 프리뷰 리드선·Enter·좌우상하반전. 송출은 운영 UI 없는 기존 Quick renderer 유지.
- 하단: 긴 타임라인, 처음/재생/속도, 고정 폭 시간 표시(전체 예상/남은 예상/실제 재생/전체 경과), 전체화면/모으기/분할·편집·프리뷰. 실제 시간 상태에 따라 창 크기 변하지 않게 유지.
- 환경 설정: 화면·송출, 재생·단축키, 프리셋, 파일·복구, 고급·진단. 기능은 기존 승인 범위 유지. 접근성 이름/툴팁/키보드 포커스, 960 기존 최소 폭에서 버튼 미클립·1280x720 및 1920x1080/HiDPI 검사. 좁은 폭에서 중요 안전 조작 숨기지 않음; 추가행/그룹 재배치 구현 검증 필요. QSS 범위 제한, native dialog/system menus 존중; 사용자 대본 글꼴/배경/렌더 해상도에는 테마 영향 금지.
## 구현 순서 (승인 후)
08-01A design tokens/toolbar visual shell and state tests, 08-01B panel/transport/time fixed layout responsive tests, 08-02 settings and accessibility, 08-03 integrated user visual review/corrections. Incremental dual OS CI, preserve 768/778 baseline or strengthened equivalent. Before changing source, review A with user and confirm how to handle two outstanding physical checks; no unapproved waiver. No renderer/file/marker/playback semantic change. Remaining PHASE09 physical Mac, 8h, 100 cycles, numeric latency and Windows monitor/quality tests; release only PHASE10 explicit approval.


## PHASE08 A-R1 design feedback (2026-12-16 KST)
- User likes A direction; asks live time colors and historical records, favorite font colors, and selected-block alignment. Source audit confirms existing paragraph-scoped applyAlignment, not new backend; add scope/active/mixed UI and verification. Proposed 4 fixed colored time fields, separate local history, six editable quick foreground slots. Detailed history boundaries/retention/local-only/privacy and visual proposal in [PHASE08_UI_DESIGN_R1.md](PHASE08_UI_DESIGN_R1.md); [A-R1 prototype](prototypes/Studio_Prompter_Phase08_Design_A_R1.html). Original A retained. Actual code/CI version v0.5.63 unchanged, browser and native tests not run for proposal. User's latest requested features accepted in scope; specific UX/defaults/physical deferral subject to review. No main/release.


## PHASE08 A-R2 user refinements (2026-12-16 KST)
- User explicitly requests history deletion within history window. Confirm individual row, selected multiple, and all records deletion with explicit confirmation; all means entire stored history regardless of filters, selected means currently visible checked IDs; clear selection on filter change; do not delete source TXT, current active session, presets or favorites. While actual output active, retain prior guard on destructive operations. Delete atomically, rollback on failure, empty state/count, persistence/relaunch tests, no hidden deletion.
- User requests favorites integrated with font color, character highlight, prompt background, not separate toolbar. A-R2 design uses three adjacent tool groups: current color/picker, first three direct favorite swatches, dropdown remaining/all six and management per target. Six per target (proposed defaults; preserve separate slots), independent local settings, no per-document index, foreground/highlight use existing selection semantics, background always global. Management does not apply color until explicit choice; selection preserved, keyboard accessible, responsive wrapping not hide safety actions. No separate favorite region.
- Actual source native/src/main.cpp lines 611/789: clearShade applies QTextCharFormat background QBrush(Qt::NoBrush) through fmt; important highlight removal, not canvas reset. Keep and rename explicit "음영 제거", within highlight group; tooltip scope. Other color/background actions unchanged. Test selected/global highlight clear, other properties preserved, undo/redo and editable TXT restoration.
- [A-R2 prototype](prototypes/Studio_Prompter_Phase08_Design_A_R2.html) supersedes A-R1 visual arrangement; in-browser mock deletion only sample/current mock history, color swatches illustrate preview, no real file access, browser execution not verified. Prior history/clock/alignment features remain scope. Actual Qt remains v0.5.63, no new native CI. Approval of revised design and pending Windows physical test deferral before implementation. No main/release changes.
