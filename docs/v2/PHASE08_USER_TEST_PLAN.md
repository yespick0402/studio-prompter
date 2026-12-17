# PHASE08-05 — 최종 UI 통합 사용자 검사
2026-12-17 KST | v0.5.77 | source 14e98410e0731fa55b03874cfa4c20311cf1f928
## 실행 패키지
- [Windows x64](https://github.com/yespick0402/studio-prompter/actions/runs/49954835151/artifacts/17072055171)
- [macOS ARM64](https://github.com/yespick0402/studio-prompter/actions/runs/49954835151/artifacts/17070964810)
- [검사 결과](https://github.com/yespick0402/studio-prompter/actions/runs/49954835151)
GitHub 로그인 후 artifact ZIP 다운로드, 바깥 ZIP과 내부 OS ZIP 모두 압축 해제. Windows PrompterEngineLab.exe / Mac PrompterEngineLab.app 실행. 개발 테스트 앱, 정식 릴리스 아님. Windows 먼저; Mac 가능 시 별도 결과 기록. 자동 검사 PASS를 사용자 검사 PASS로 간주하지 않는다.
## 공통 안전 원칙
테스트용 새 대본 또는 원본의 복사본만 사용. 실제 방송 중 실행 금지. 테스트 전 기존 기록/프리셋 확인; 전체 삭제는 기존 기록이 전혀 없고 테스트용만 있는 경우에 한해 진행, 아니면 미검사. 정상 종료 시 저장 확인. 실제 화면/장비 상태를 기록하고 필요시 실패 스크린샷 첨부.
## 테스트
1. 실행/상단 UI: 버전 v0.5.77, 버튼 글자/아이콘, 분할·편집·프리뷰 모드, 창 크기 변경 시 겹침/잘림 없음.
2. 글자색: 드래그 선택 및 취소/적용, 즐겨찾기 6개 지정·사용·재실행 유지, 선택 글자 적용.
3. 글자 음영·배경: 고정 첫 슬롯 음영 없음 + 4개 편집 가능한 즐겨찾기, 드래그 색상, 재실행 유지, 배경은 즐겨찾기 없음.
4. 정렬·서식: 선택 문단만 좌/중/우 정렬, 선택 해제 시 전체, 혼합 상태, Undo/Redo; 한글 입력, 자간/행간/전체 빈 줄.
5. 편집·프리뷰: 재생 중 편집창 따라가기 ON/OFF, 재생바, 편집 확대와 송출 서식 분리, 줄바꿈 무시 검색, 마커 위치/번호 이동/표시.
6. 재생·시간: 정/역방향, 0, 일시정지, 처음 이동; 전체/남은 예상·실제 재생·전체 경과 색상, 일시정지 때 실제 재생 정지 및 전체 경과 증가, 종료 때 모두 정지.
7. 기록 저장: 테스트용 대본으로 정상 종료 및 중간에 처음 이동, 각각 기록 1개, 대본명/날짜/시간/상태, 앱 정상 종료·재실행 후 유지. 일시정지 자체로 추가 기록 생성되지 않음.
8. 기록 UI: 모델리스 열기/닫기, 이름/상태 필터, 삭제 취소, 테스트 기록 선택 삭제; 여러 개/전체 삭제는 테스트 기록만 있을 때, 송출 중 삭제 제한 확인. 원래 기록 보존.
9. 환경설정: 화면·송출, 재생·단축키, 프리셋, 파일·복구, 고급·진단 다섯 분류, 스크롤, 마커 표시, 설정 즉시 반영 및 닫기 의미, Tab/방향키/포커스.
10. 화면 배율: 가능한 Windows 100/125/150% 또는 Mac 실제 설정에서 프로그램 재실행 및 창 크기 변경, 텍스트와 버튼 겹침/잘림 없는지 확인; 실제 OS/배율 기록. 지원되지 않는 조합 미검사.
11. 파일/프리셋/키: 복사본 TXT 저장/열기, 기존 TXT 호환, 한글 및 서식 유지, 운영/편집 키 설정 및 재실행 유지, 프리셋 사용·관리.
12. 송출: 가능할 때 별도 창/전체화면 화질 및 선명도, F5/F11/더블클릭/Esc, 모니터 선택/가져오기/재실행, 상하좌우 반전, 화면 비율·여백·리딩라인·시작/종료. 장비 미보유 항목 미검사. PHASE09 물리·정량 게이트 별도 유지.
## 보고 형식
OS / 실제 디스플레이 해상도 / 배율 / v0.5.77 / 1~12 각 성공·실패·미검사 / 실패 재현 과정 및 기대 결과, 스크린샷 가능 시 첨부.
PHASE08-05 완료 조건: 실제 UI 및 조작 결과 확인, 발견 문제 수정 및 회귀검사, 미검사 항목 추적 및 필요한 별도 실사용 게이트 완료 전 최종 출시 금지. PHASE09 장시간 8h, 10만 자, FPS/프레임 지연, 반복 100회, 장치 변경·복구, 메모리 및 실제 양 OS/멀티모니터 검증 유지.

## 08-05A 추가 검사 (v0.5.77 패키지 사용)
- 편집창 위 도구가 왼쪽에 모이고 길게 늘어나지 않는지, 좁은 분할에서 스크롤/모든 버튼 접근, 프리뷰 전용에서 숨김 확인.
- 항상 위 버튼/F6을 켠 상태에서 메모장 등 일반 창을 앞으로 띄워도 송출창이 위인지, OFF 후 일반 순서로 복귀하는지 확인. 재생 중 위치/창 크기/모니터 유지, 송출 재실행, 전체화면 전환 후 창모드, 단축키 변경·충돌·재실행 유지. Mac fullscreen Space 차이 기록. OS 전역 단축키 아님.
- 08-05A-R2 v0.5.77 CI 통과; 상단 최신 패키지를 사용한다.


## PHASE08-05A v0.5.75 candidate — 사용자 UI 피드백 (2026-12-17 KST)
- v0.5.74 actual screenshot feedback: undo/redo, font, font size and formatting row spreads across whole window and is inconvenient; concentrate above editor. Add output window always-on-top with ON/OFF shortcut. User did not report all 08-05 items passed.
- Move existing format/color/action controls and mixed status into editor pane, use short typography, spacing/alignment, foreground favorites, shade/background and paste/marker rows; compact non-stretching controls, small undo/redo/alignment buttons. Narrow pane horizontal scroll fallback, not on preview; preview-only hides editing toolbar. Existing selection, formatting, color, document and render semantics retained. Update mixed notice regression assertion to full editor width, DPI probe requires actual scroll reachability and visibility; all old functionality tests retained.
- Add always-on-top toggle near output fullscreen/gather controls. Default OFF per app launch, desired state preserved across output close/reopen within same app session; default F6 editable under Settings > Playback/Shortcuts > Operator keys, same app-focused operator/output scope as existing output keys, no OS-global hook, typing/modal guards retained. Windows native SetWindowPos TOPMOST/NOTOPMOST no move/resize/activation; macOS native NSWindow level, deferred during native fullscreen Space and applied when back to window mode. No output recreation by toggle; macOS cross-Space/system modal visibility not guaranteed. On legacy F6 conflict keep old custom key and leave new binding unassigned, existing operator 13-slot and new 14-slot tables readable, new internal preset table compatible with legacy reads in new app. No changes to portable TXT. Test native pin/unpin and same session, editor ancestor and preview-only hide, old table migration/conflict and extended preset structure.
- Candidate source `f9e3d3d8e9c9bb40912f20b012701ad7febf7e1d`, [run 49944966411](https://github.com/yespick0402/studio-prompter/actions/runs/49944966411) observed in progress. Require full dual OS existing tests, UI_EDITOR_TOOLBAR_PASS, OUTPUT_TOPMOST_PASS, both DPI scales and packages. Last accepted v0.5.74, PHASE08 7/8 (87.5%); after CI require actual new layout and stacking test plus remaining PHASE08 checklist. Actual cross-app window stacking/monitor/physical performance not yet verified. No main/release changes.


## PHASE08-05A-R1 v0.5.76 candidate (2026-12-17 KST)
- User Failure independently verified: v0.5.75 source f9e3d3d8e9c9bb40912f20b012701ad7febf7e1d [run 49944966411](https://github.com/yespick0402/studio-prompter/actions/runs/49944966411). Source-notices and legacy fixtures succeeded; Windows153942662993 and Mac153942663056 compiled, CTest13/13; both log UI_EDITOR_TOOLBAR_PASS pane=1 preview_only=1 and OUTPUT_TOPMOST_PASS native=1 shortcut=1 same_session=1. Both then failed at custom file edit table valid: existing regression fixture assigns F6 to Undo, colliding with newly introduced F6 default pin. Full integration/package/DPI not reached.
- Keep F6 default for fresh settings; preserve legacy custom F6 Undo via shared decodeEditKeysWithPinMigration helper used by startup and internal preset apply, clearing only new pin binding if necessary, with old bindings intact. Explicit 14-slot new operator tables reject conflicts; malformed legacy tables leave both bindings unchanged. Extend regression tests to assert conflict, shared legacy migration, unassigned pin serialization roundtrip, invalid table rejection, then run all original custom F6 Undo/Redo/Paste/menu/persistence tests with consistent live operator table and restore defaults. No editor toolbar/native pin functional changes, no test removed.
- Candidate source `65c2daa908bf71f5889f7372b5646490e5a741f9`, [run 49953642817](https://github.com/yespick0402/studio-prompter/actions/runs/49953642817) observed queued. Require complete dual OS CTest13/13, full GUI, UI_EDITOR_TOOLBAR_PASS, OUTPUT_TOPMOST_PASS, FILE_EDIT_KEYS_PASS, package and both fractional DPI probes. Last accepted v0.5.74, PHASE08 7/8 (87.5%), actual 08-05 user checklist remains open. Physical stacking and monitors not verified. No installation until successful candidate, main/release unchanged.


## PHASE08-05A-R2 v0.5.77 candidate (2026-12-17 KST)
- User Failure independently verified: v0.5.76 source 65c2daa908bf71f5889f7372b5646490e5a741f9 [run 49953642817](https://github.com/yespick0402/studio-prompter/actions/runs/49953642817). Both OS compiled, CTest13/13, UI_EDITOR_TOOLBAR_PASS and OUTPUT_TOPMOST_PASS. Windows153971641292 fully passed GUI850, FILE_EDIT_KEYS_PASS and both DPI scales, package. Mac153971641248 passed native fullscreen entry/exit, gather old-window blanking, native teardown and new session; then failed compound assertion "asynchronous gather preserves live forward clock and preference". No per-condition measurements in old log, exact cause not established; Mac later integration/DPI not reached.
- Avoid redundant native topmost/window-level writes when state already correct (Windows style check, Mac native level check, Qt fallback flag check); particularly avoid normal OFF reapplication during native gather/exit. Add GATHER_CLOCK evidence mode/speed/stalls/position/end/delta/elapsed/bound/target preference/token/pin/notice. Existing exact gather safety conditions, playback stall threshold, timing math and 50ms test tolerance unchanged. Candidate mitigation, not proven root cause. No changes to F6 migration or compact toolbar.
- Candidate source `14e98410e0731fa55b03874cfa4c20311cf1f928`, [run 49954835151](https://github.com/yespick0402/studio-prompter/actions/runs/49954835151) observed in progress. Require full dual OS CTest13/13, GUI, UI_EDITOR_TOOLBAR_PASS, OUTPUT_TOPMOST_PASS, FILE_EDIT_KEYS_PASS, native gather and existing package/DPI gates; if failure inspect GATHER_CLOCK fields before further modifications. Last accepted v0.5.74, PHASE08 7/8 (87.5%). Actual stacking/physical monitors/08-05 checklist open. No main/release changes.


## PHASE08-05A-R2 accepted / PHASE08-05 user validation resumes (2026-12-17 KST)
- User Success independently confirmed in [run 49954835151](https://github.com/yespick0402/studio-prompter/actions/runs/49954835151), source 14e98410e0731fa55b03874cfa4c20311cf1f928. All four jobs succeeded. Windows153975621073 and Mac153975621101 direct logs: PACKAGE_SCRIPT_SYNTAX_PASS, CTest13/13, HISTORY_STORE_PASS53, UI_EDITOR_TOOLBAR_PASS, OUTPUT_TOPMOST_PASS, FILE_EDIT_KEYS_PASS, GUI850/860, PACKAGE_INTEGRATION_PASS, UI_DPI_PASS at 1.25 and 1.5, PACKAGE_DPI_PASS both. Mac GATHER_CLOCK mode=1 speed=10 stalls_before=4 stalls_after=4 delta=85.7156 elapsed_ms=1052 max_delta=99.18 preference_same=1 token_same=1 pin=0. No additional stalls in gather test; not a proof of original intermittent cause or physical stacking.
- Last accepted v0.5.77. Windows artifact 17072055171 and Mac ARM64 artifact 17070964810 verified unexpired; download actual new package, not previous v0.5.74. See PHASE08_USER_TEST_PLAN.md updated active links. User must inspect new compact editor layout and always-on-top against ordinary foreground apps, shortcut/customization, fullscreen/windowed and reopen behavior, plus remaining PHASE08 items. Prior screenshot feedback does not constitute all user passes.
- PHASE08 remains 7/8 (87.5%) until actual UI acceptance; PHASE09 physical monitors/clarity, mixed DPI, 8h/100k/FPS/memory/repeated cycles/hotplug and PHASE10 release gates retained. No main or release change. No new build required until actual feedback.
