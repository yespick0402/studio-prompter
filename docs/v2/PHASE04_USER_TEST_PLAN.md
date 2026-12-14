# PHASE 04 — physical device test plan (user test pending)
Use only v0.4.8 R8 artifacts from accepted run 49213250689 recorded in STATUS. Both OS integration 125/125 PASS, sample-only physical testing. All earlier packages superseded. R2/R5/R6/R7 latest policies apply. Mac OS Ctrl+Left conflict deferred to PHASE 07 only.
This is the engine lab, not the final R2 UI, no file save/recovery, no real broadcast. Test only sample scripts. Keep existing v1.2.7 unchanged.
Windows x64: download Actions artifact, extract outer ZIP then inner ZIP, keep DLLs and plugins beside EXE. Use official Microsoft VC runtime if needed. macOS Apple Silicon 14.4+: extract outer ZIP then inner ZIP, run .app. Ad-hoc signed, not notarized, do not globally disable OS protection. Verify checksum against recorded inner ZIP SHA256 and source commit. No local development tools/Python.
Test approach: report OS version, machine model, displays and resolution/refresh rate, scale, test duration and actual observed symptoms. Test 60 Hz if available first, other modes separately. Use the built-in sample and 100k sample (replaces current text after confirmation). Use diagnostics copy during forward playback, not while stopped. Start with normal playback 30-60 s on each window, then at least 5 min with output visible. Initial proposed criteria: no visible persistent jitter, text disappearing, unintended jumps/stops, wrong formatting, missed latest edit; callback avg FPS near monitor refresh on 60 Hz (target 60, investigate <57), p95 interval ideally <=20 ms, report max and late counts rather than hide; software-hosted metrics do not prove physical cadence. Record edit publish latency, investigate small text/partial edit >100ms and global 100k edit >1s; thresholds are proposed investigation triggers, not user-approved relaxation of 60FPS/instant-update goal. 8h and 100 cycles are PHASE 09.
## User checklist (same for Windows and Mac)
1. Launch engine lab
2. Initial Korean/English text visible in preview
3. Output test window open and same text/line wraps
4. Preview Enter toggle / output unaffected
5. Whole character spacing with no selection
6. Selected word spacing
7. Selected word font, size, weight and color
8. Whole spacing reapply while keeping other individual properties
9. Selected paragraph line spacing
10. Whole blank spacing, explicit individual blank selection and zero spacing
11. Play and pause
12. Positive speed acceleration/deceleration
13. Zero speed immediate stop
14. Ctrl+left protected signed reverse, key release retains negative speed; right slows through zero into forward
15. Reverse focus loss stop
16. Shift+up/down visual line movement
17. Plain arrow keys do not move by line; editor typing safe
18. Live text insertion during playback
19. Live partial font/spacing/line/blank change during playback
20. Live global style change during playback
21. Reading location preservation after edit before current read line
22. Rapid edit latest revision reflected
23. Output left-right flip and lead line
24. 100k sample load, play, edit one character
25. 100k whole style change during playback
26. Five minutes output, copy diagnostics
27. Output close/reopen five times
28. Close app during layout calculation
Report actual results; failure reproduction and copied diagnostics without personal content. No claim of final UI or file functions. If user reports blocker, remain in PHASE 04 and fix/retest before PHASE 05.

## 확정 테스트 파일 및 실행 안내 (한국어)
- Actions: https://github.com/yespick0402/studio-prompter/actions/runs/49213250689
- Windows x64: https://github.com/yespick0402/studio-prompter/actions/runs/49213250689/artifacts/16717762944
- Apple Silicon Mac: https://github.com/yespick0402/studio-prompter/actions/runs/49213250689/artifacts/16717444340
- GitHub 로그인 후 Artifacts에서 해당 OS만 다운로드. 바깥 ZIP을 풀면 안쪽 ZIP과 SHA-256 파일, 통합 보고서가 있음. 안쪽 ZIP도 풀고 Windows는 PrompterEngineLab.exe, Mac은 PrompterEngineLab.app 실행. Windows DLL 및 Mac 앱 번들은 분리하지 않는다. macOS Gatekeeper/Windows SmartScreen 경고 시 실제 표시 내용을 먼저 보고하고 전체 보안 해제 금지. 테스트용 앱, 실제 방송/업무 대본 금지. 저장 미구현.
- 진단 정보 복사 버튼: 재생 중 (일시정지하지 말고) 클릭하여 이 대화에 붙여넣는다. 60Hz 테스트부터 권장. R3 CI 초기/전체 서식 반영 약 2.7~3.3초, 개별 문자 변경 발행 21~118ms; 실기기 반영·GPU FPS 확인 필요.
- Windows / Mac 결과를 각각 기록: OS 버전, 모니터 수·해상도·주사율, 증상 및 진단.
```text
1. 앱 실행 및 기본 대본 표시
2. 송출 테스트창 열기 및 동일 줄바꿈
3. Enter 표시 전환 및 송출 미표시
4. 미선택 전체 자간
5. 선택 단어 자간
6. 선택 영역 글꼴·크기·굵기·색상
7. 전체 자간 재적용 및 다른 부분 서식 유지
8. 선택 문단 행간
9. 전체 빈 줄 간격
10. 개별 빈 줄 선택 및 0 간격
11. 재생·일시정지
12. 양수 속도 가감속
13. 속도 0 즉시 정지
14. Ctrl+← 음수 속도 조절 및 해제 후 유지, → 0 경유 정방향 전환
15. 역재생 중 포커스 상실 정지
16. Shift+↑/↓ 줄 이동
17. 일반 방향키 줄 이동 방지 및 편집 중 키 입력
18. 재생 중 대본 수정
19. 재생 중 부분 서식 수정
20. 재생 중 전체 서식 수정
21. 현재 읽는 줄 이전 대본 수정 시 위치 유지
22. 빠른 연속 수정 시 최신 내용 반영
23. 좌우 반전·리드선
24. 10만 자 대본 로드 및 재생
25. 10만 자 재생 중 한 글자 수정
26. 10만 자 재생 중 전체 자간 변경
27. 5분 연속 송출 및 진단 정보 복사
28. 송출 테스트창 5회 열기·닫기
29. 대본 계산 중 프로그램 종료
```

## PHASE 04 R1 — Windows 사용자 피드백 (2026-12-11)
- 사용자 Windows 11 Pro, 1920x1080, 60Hz. v0.4.0 사용 중 중앙 정렬 Enter 2회 후 왼쪽 정렬 오류 및 아래 개선 요청 보고. 나머지 체크리스트 개별 PASS 및 실제 FPS/진단, Mac 결과는 미보고. PHASE 04 유지.
- Backspace 처음(편집/입력 필드에서는 문자 삭제 유지); 프리뷰 기준 캔버스 960x540, 비율 고정 및 외부 회색, 실제 송출은 검정 외부, 캔버스 외부 글자 클리핑; Enter 연속 시 현재 문단 정렬/서식 계승(개별 빈 줄 속성은 새 문단에 복사하지 않음).
- 정지 중 프리뷰 드래그/휠 위치 조정, 재생/역재생 중 차단. 정지 중 편집 커서와 프리뷰 읽기 줄을 연동, 편집창 사용자 스크롤 연동, 프리뷰 이동 시 편집 커서 해당 줄로 이동; 재생 중 편집은 송출 위치를 강제 변경하지 않음. 오래된 레이아웃 사용 방지 및 최신 발행 시 커서 반영. 자동 줄바꿈은 공통 송출 레이아웃 기준.
- 이전/다음 줄 이동 두 그룹, 기본 Shift+↑/↓ 1줄 및 Shift+Alt+↑/↓ 10줄. 설정에서 4개 단일/조합 키와 두 그룹 1–100줄 범위, 중복/기존 고정키 충돌 검사, 단일키 경고, 복원 및 테스트 앱 전용 QSettings 저장. 전체 단축키/프리셋은 PHASE 07에서 완성. 정지 중에만 편집 위치 동기화; 명시 줄 이동은 재생 중에도 가능.
- UI는 핵심 엔진 검증용, 최종 디자인 아님. R2 합의 레이아웃 및 실제 제품 UI/UX 개선은 PHASE 05~07에서 적용하고 PHASE 08 사용자 디자인 검토. 임시 줄 이동 설정 버튼은 최종 우측 상단 설정으로 통합. 현재 Lab v0.4.1 후보. Qt 6.12.1 유지. 기존 main 변경 금지. 양 OS 통합 회귀 CI 결과 대기; 10만 자 전체 스타일 지연 및 실제 GPU FPS는 여전히 미해결/미검증.

## R1 재검사 항목
1. Backspace 처음 이동 및 편집 중 문자 삭제
2. 프리뷰 송출 비율 및 회색 외부 영역, 글자 잘림
3. 중앙 정렬 후 Enter 연속 2회 이상 및 새 문단
4. 정지 중 프리뷰 드래그 및 휠
5. 재생 중 프리뷰 드래그 및 휠 차단
6. 정지 중 편집 커서/스크롤과 프리뷰 연동
7. 정지 중 프리뷰 이동과 편집창 연동
8. 재생 중 편집 시 읽기 위치 유지
9. Shift+↑/↓ 1줄 이동
10. Shift+Alt+↑/↓ 10줄 이동
11. 두 그룹 키 및 줄 수 변경, 중복 거부, 재실행 유지, 기본값 복원
12. 기존 29개 검증 중 미검사 및 실패 항목, 실제 FPS 및 10만 자 반영 지연

- R1 initial run 48759857086: macOS compile/core/manifests passed; integration failed at actual rendered text pixels after new clipping node. Suspected missing rectangular clip geometry, added QSGGeometry + explicit dirty flag and retained real pixel test; failure not waived. Strengthened paused wheel and ten-row test fixtures (no end clamp), and paused content edit follow even when cursor offset unchanged. New candidate awaits dual-platform CI. Initial package not accepted.

## PHASE 04 R1 retry 2
- Initial Windows run 48759857086 failed at output reopen pixel check; Mac failed initial text pixels. Clip-geometry retry run 48760339916 Windows compiled, core/manifest PASS and new 16:9/outside, Enter inheritance, paused caret and preview sync, wheel lock, two shortcut groups, custom keys/count, Backspace, 100k tests passed, then failed output reopen pixel check. No package accepted. Mac retry status separately tracked. Exact reopen root cause not yet proven.
- Reopen correction: destroy closed QQuickWindow and create a new window/surface/frame meter with a new session ID on next open. Initial/reopen pixel tests require exposed windows and wait for actual pixels within existing bounded timeout; retain generation/texture checks and five-cycle test, add new-session assertions and app-local mouse drag/playing lock tests. No bypass, no change to main. Window recreation is a lab implementation decision; production monitor/window restoration later.
- Windows previous retry metrics initial publish 6640.49 ms, incremental 20.46 ms, whole style 6898.05 ms. Failed run, not accepted performance. Whole-document delay still open. New CI results pending.

- Retry 2 source 8a906c4c47f1078f8dc9a34dc5575395922fdc5a, CI https://github.com/yespick0402/studio-prompter/actions/runs/48761254764 observed pending/pending; queued behind preceding run. Previous 48760339916 jobs: source-notices completed/success; build (macos-15, clang_64, mac-arm64) in_progress/pending; build (windows-2022, win64_msvc2022_64, windows-x64) completed/failure. Only retry 2 or a newer verified candidate may be used; no new package accepted at this checkpoint. Next action: inspect both OS actual integration logs, fix any failures, record checksums/artifacts and provide R1 user test only once both pass. Do not advance PHASE 05. Mac user and Windows physical FPS/long document delay remain open. Main verified unchanged.

## PHASE 04 R1 retry 3 — color-aware rendered pixel gate
- Retry 1 (48760339916) both OS failed output reopen pixels, after all preceding checks passed. Retry 2 (48761254764) both OS failed same pixel check even though new native window/session assertion passed. Qt source, compile, core and package manifests PASS; both new drag/playing lock tests PASS. No packages accepted. Windows 100k publish 6641.05 ms / incremental 18.08 ms / whole style 6795.86 ms; Mac 5773.56 / 57.46 / 5058.13 ms. Long full changes still not meeting goal.
- Code inspection: old probe requires >30 pixels with R,G,B all >100, rejecting saturated colors. QTextEdit setPlainText retains current char format if cursor is at start (Qt docs https://doc.qt.io/qt-6/qtextedit.html#plainText-prop); earlier selection tests set red and reset caret at start. Hypothesis, not confirmed until pixel diagnostics: inherited red may explain failure. Do not assume native window recreation resolved actual rendering.
- Keep real initial white-pixel gate unchanged. For long-document and reopened output require actual snapshot glyph pixels at matching positions/colors against a reference composed from visible row images, exclude letterbox/lead, require >30 expected and matching pixels and >=55% sample match with per-channel tolerance for resampling. Require same snapshot generation, fresh exposed native window, five cycles. Add pre-close 100k pixel gate and explicit red-only fixture including actual render and reopen; verify white count and colored glyph matches. Log expected/matched/white/actual bright counts and position/generation/exposure. This is stricter about placement/color than prior generic white threshold, not removing evidence or skipping failed cases. Reference uses same raster data, not an independent text shaping oracle. No product behavior change in this commit; real performance/physical GPU tests remain.

- Retry 3 source acb12e7d518f7079341be3ee775581792d8b3b55; CI https://github.com/yespick0402/studio-prompter/actions/runs/48762871998. Observed source-notices completed/success; build (macos-15, clang_64, mac-arm64) in_progress/pending; build (windows-2022, win64_msvc2022_64, windows-x64) in_progress/pending. Qt source job PASS. No native package accepted until both full integration reports pass. Next inspect PIXELS expected/matched/white/actual_bright logs: verify whether previous failures were color-only false negatives or actual blank/misplaced rendering; correct actual bug if mismatch persists. Preserve previous rejected runs and 5-cycle checks. Main verified unchanged. No user action now; PHASE 04 remains open.

## PHASE 04 R1 retry 3 — automated gate PASS (2026-12-11 KST)
- Accepted for physical sample-only testing: Engine Lab v0.4.1, Qt 6.12.1, source acb12e7d518f7079341be3ee775581792d8b3b55; CI https://github.com/yespick0402/studio-prompter/actions/runs/48762871998 completed success. Both OS core regression, extracted package integrity and 68/68 integration checks PASS. No formal release and no PHASE 04 completion.
- Windows x64 job 149907257502: manifest 333 entries, package artifact 16511462581 (21481210 bytes outer ZIP), evidence 16511737264, core logs 16511935039. Inner ZIP SHA256 7d7db199e861e728378467710bf1dbae39cdc9d39e7955454489b97e71b72c26.
- Mac ARM64 job 149907257462: manifest 393 entries, package artifact 16511791645 (34160449 bytes outer ZIP), evidence 16510374492, core logs 16511806573. Inner ZIP SHA256 70a0facafb6bf28978638d1c91a98a03a15f92c46b679328dfa4ec323903072e. Source artifact 16510844251; Qt notices 16509299553. Artifact retention 30 days.
- Color-probe evidence supports the previous false-negative hypothesis: 100k reference and actual had zero white pixels; before close Windows matched 4080/5415 and Mac 7300/8257 (tolerance-based check). After each of 5 fresh native window sessions Windows matched 5415/5415, Mac 8257/8257. Saturated red-only test before and after reopen Windows 3325/3325, Mac 6895/6895, zero white pixels. These are sampled expected bright glyph pixels matched within tolerance, not full image byte equality. Old white-only criterion would reject these renders. Earlier clipping defect separately corrected; cannot retrospectively prove all earlier runs were visually correct. Fresh native window recreation retained.
- Integrated R1: exact 16:9 frame, distinct letterbox, consecutive Enter alignment, paused caret/preview navigation, actual app-local wheel and drag/playing locks, default 1/10 rows, custom key/count, duplicate/fixed-key rejection, Backspace, prior engine regressions, 100k anchor preservation, output lifecycle and exit PASS. Settings UI/save/restart and physical input, actual GPU, scroll/caret subjective feel still require user verification. Color test compares same snapshot raster reference, not independent shaping.
- Current hosted software metrics: Windows 100k initial publish 5144.3 ms, incremental 11.0419 ms, whole style 5291.85 ms, preview/output callback fps 66.9852/91.2797. Mac initial 5913 ms, incremental 31.1386 ms, whole style 5979.22 ms, preview/output callback fps 12.0767/27.6885. 4304 reused blocks each. Full restyle still >5s in this fixture, not meeting immediate update goal. Different formatting from 03D (inherited red and larger style) and runner variation prevent direct like-for-like comparison. No claim physical FPS or total key-to-screen latency. Need physical performance data, optimize and retest before PHASE 05 if goals unmet.
- Next: Windows and Mac physical test with v0.4.1 accepted packages (supersede v0.4.0). User feedback and copy diagnostics. Do not advance PHASE 05 until PHASE 04 gate met; do not relax targets. Existing main unchanged 65b6b95e92f4c5094dcdb32f22959ffa83f81365. No source code changes in this documentation checkpoint.

## R1 사용자 재검사 (기존 미검사 항목도 계속 검증)
```text
1. Backspace 처음 이동
2. 편집 중 Backspace 글자 삭제
3. 프리뷰 송출 비율 및 외부 영역 구분
4. 중앙 정렬 상태에서 연속 Enter 입력
5. 정지 중 프리뷰 드래그
6. 정지 중 프리뷰 휠
7. 재생 중 드래그 및 휠 차단
8. 편집창 커서 이동 시 프리뷰 동기화
9. 편집창 스크롤 시 프리뷰 동기화
10. 프리뷰 이동 시 편집창 동기화
11. 재생 중 편집 시 읽기 위치 유지
12. Shift+↑/↓ 1줄 이동
13. Shift+Alt+↑/↓ 10줄 이동
14. 줄 이동 단축키 변경
15. 줄 이동량 변경
16. 단축키 중복 검사
17. 프로그램 재실행 후 설정 유지
18. 단축키 기본값 복원
19. 송출창 5회 닫기 및 다시 열기
20. 빨간 글자 송출 및 재개방
21. 재생 중 전체·부분 서식 변경
22. 10만 자 대본 재생 중 한 글자 수정
23. 10만 자 대본 재생 중 전체 자간 변경
24. 5분 연속 송출 및 진단 정보 복사
25. 기존 PHASE 04 체크리스트 미검사 항목
```

## PHASE 04 R2 — 사용자 요구 변경 (2026-12-11)
- R1 v0.4.1 사용자 추가 피드백: Ctrl+왼쪽 보호 역재생 및 음수 속도 변화, Ctrl 해제 후 일반 오른쪽으로 음수 감소→0→양수, 재생 중 편집창 위치 연동, 프리뷰 이동 시 편집창 읽는 줄을 하단 아닌 중앙에 배치. 개별 기존 검사 결과는 아직 미보고.
- R2가 이전 R2 UI/PHASE 04 R1의 hold-to-reverse/키 해제 즉시정지 규칙을 대체한다. 물리 Ctrl+← (macOS Qt MetaModifier 매핑), 2단위 감속; 양수에서 0을 거쳐 음수, -100~100 시험 범위. 키 누름 반복으로 연속 조절, 키 해제 후 역재생 지속. 일반 왼쪽/직접 입력/버튼은 역재생 진입·심화 금지, 일반 오른쪽/+는 음수 완화, 정확히 0에서 즉시 정지, 다음 + 입력으로 정방향 자동 재생(역재생에서 복귀하는 경우). 일반 정지 상태에서 양수 설정만으로 재생하지 않는 이전 규칙 유지. 명시 정지/처음/앱 비활성/긴 지연/문서 시작 도달은 역재생 0 정지. -100 한계, 2단위 및 정확한 0 경유는 시험 구현값.
- 편집창과 프리뷰 읽기 줄 중앙 연동. 재생/역재생 중 약 32ms 간격 편집창 스크롤만 동기화; 편집 커서/선택 유지, 현재 송출 스냅샷의 오프셋을 편집 저널로 매핑. 정지 중 프리뷰 이동은 커서도 이동하고 읽기 줄 중앙으로 스크롤. 문서 양 끝은 스크롤 범위 내 제한(빈 여백 추가하지 않음). 실제 편집/IME 및 프레임 영향은 사용자 검증 필요.
- v0.4.2 시험 후보. 이전 68개 통합 검사 기반으로 역재생 계약 변경에 따른 기존 검사를 수정하고 음수 속도 경계/중앙 스크롤/편집 선택 보존 추가. Qt 6.12.1 유지, main 보존. CI 미확정. 10만 자 전체 스타일 지연, 실제 GPU FPS 여전히 미해결. PHASE 04 유지.

## R2 재검사
1. Ctrl+← 양수 감속 및 0 경유 음수 진입
2. Ctrl+← 반복 음수 속도 증가
3. Ctrl 해제 후 역재생 유지
4. 일반 → 음수 감소 및 0 정지, 추가 → 정방향 재생
5. 일반 ←/직접 입력 역재생 진입·심화 방지
6. 역재생 정지/포커스 상실/처음 도달 안전 정지
7. 재생·역재생 중 편집창 읽는 줄 중앙 동기화
8. 재생 중 편집 커서/선택 보존
9. 정지 중 프리뷰 드래그/휠 시 편집창 중앙
10. 정지 중 편집창 스크롤과 리드선 연동
11. 기존 R1 미검사 및 실제 성능

- R2 preflight follow-up: Qt official docs confirm macOS physical Control uses MetaModifier and arrow events can also include KeypadModifier (https://doc.qt.io/qt-6/qt.html#KeyboardModifier-enum). Normalize incidental keypad flag on arrow shortcuts including configured keys/collision checks; preserve all actual modifier distinctions. Test protected auto-repeat and unmodified right carrying keypad flag. Force integration follow fixture scrollbar to top before playback, while preserving the selected text, to verify real automatic scroll. macOS system shortcuts may intercept Ctrl+Left before app receives it; physical test required. Prior R2 candidate 7341437ff66b37789103dab88476e4a6cf88e7d9 superseded; only latest dual-OS CI may be accepted.

## PHASE 04 R2 CI checkpoint
- Playback.hpp exact Git blob a00ed04296a8746fd34b2542a2137d4d982b980e independently reproduced in analysis container, g++ C++17 -O2 -Wall -Wextra -Wpedantic -Werror: 20/20 PASS (signed positive/negative crossing including odd steps, protected entry/deepening, reverse slowdown, 0 immediate stop, forward recovery, speed cap, focus/stall/start/reset safety, ordinary positive paused). No user local environment required. This is not native Qt GUI evidence.
- Superseded source 7341437ff66b37789103dab88476e4a6cf88e7d9 run https://github.com/yespick0402/studio-prompter/actions/runs/48774053754. Mac job 149945462932 completed/success, integration 76/76 including signed reverse, center and selection retention. Observed jobs source-notices completed/success; build (macos-15, clang_64, mac-arm64) completed/success; build (windows-2022, win64_msvc2022_64, windows-x64) completed/success. This candidate is not accepted for download; normalization/real key repeat enhancement is later.
- Latest source 241751e81f3baf7486b5987cb1e3a0f9f91dbfd9, run https://github.com/yespick0402/studio-prompter/actions/runs/48774252463; source-notices in_progress/pending. Verify both OS full reports and package checks before accepting new v0.4.2 artifacts; record actual hashes, IDs and replace current download references. Until then no additional user test. PHASE 04 not complete. Main unchanged.

## PHASE 04 R2 — accepted automated gate (2026-12-11 KST)
- Latest source 241751e81f3baf7486b5987cb1e3a0f9f91dbfd9; CI https://github.com/yespick0402/studio-prompter/actions/runs/48774252463 completed success. Qt 6.12.1, Engine Lab 0.4.2. Both platforms core CTest PASS, package manifest before/after extraction PASS, extracted executable integration 76/76 PASS and successful exit. Approved for physical sample-only tests, not final production release.
- Windows job 149947260054; artifact 16518645470 (21484382 bytes outer ZIP), manifest 333 entries; inner ZIP SHA256 54dc98240ce8c62fc9fcd88c0fcb38e09d182a41e72306cf877731158fde9a86; integration evidence 16518041087, core logs 16518390757.
- macOS job 149947259984; artifact 16517613586 (34164522 bytes outer ZIP), manifest 393 entries; inner ZIP SHA256 d106cdbbe39552ea9028ba7e1392378c3d0871de0e8c3242ef66d4efa7b90d3d; integration evidence 16517932841, core logs 16516974729. Qt source 16516764736, notices 16517782301, 30-day retention.
- Confirmed protected signed reverse, magnitude increase including synthetic auto-repeat/keypad modifier, modifier release retains negative speed, ordinary left cannot deepen, right slows/zero/forward, deactivation stops; centered paused preview and actual playing editor scrollbar movement preserving selection; earlier R1 regression and colored glyph reopen checks retained. Real keyboard/OS shortcut conflicts (Mac Ctrl+Left may switch Spaces), IME, subjective scroll behavior and reverse-direction physical following remain user tests. Centering limited by scrollbar range at document ends. 
- Hosted software-rendered 100k publish timings Windows full 5141.24 ms, incremental 17.2121 ms, whole style 5300.75 ms; Mac full 5166.21 ms, incremental 53.2805 ms, whole style 5683.83 ms. Reused 4304 blocks each. Short callback samples Windows preview/output 67.2174/92.301 fps, Mac 13.045/27.5059 fps; not physical screen FPS. Global style latency still >5s and target 60FPS/real-time not established. Do not relax goals or advance PHASE 05 without physical verification and resolution or explicitly approved exception.
- User test next: download only accepted 0.4.2 packages, supersede 0.4.1/earlier candidate. Use sample scripts, current R2 checklist and earlier untested R1 items, copy diagnostics during playback. No changes to main (65b6b95e92f4c5094dcdb32f22959ffa83f81365), no code change in this checkpoint.

## R2 current user checklist
1. Ctrl+← 음수 속도 진입
2. Ctrl+← 반복 입력 시 역재생 가속
3. Ctrl 해제 후 역재생 유지
4. → 입력 시 역재생 감속
5. 속도 0 즉시 정지
6. → 추가 입력 시 정방향 재생
7. 일반 ← 역재생 진입 및 가속 방지
8. 역재생 중 Space 정지
9. 역재생 중 Backspace 처음 이동
10. 정방향 재생 중 편집창 위치 동기화
11. 역재생 중 편집창 위치 동기화
12. 재생 중 편집 커서 및 선택 영역 유지
13. 프리뷰 휠 이동 시 편집창 중앙 동기화
14. 프리뷰 드래그 시 편집창 중앙 동기화
15. 편집창 스크롤 시 프리뷰 리드선 동기화
16. 기존 R1 미검사 항목
17. 10만 자 대본 재생 중 전체 자간 변경
18. 5분 연속 송출 및 진단 정보 복사

## PHASE 04 R3 — 2026-12-14
- 사용자: Mac Ctrl+← OS 데스크톱 전환 단축키 충돌은 어차피 커스터마이징 가능하므로 넘어가자. 이 특정 검사만 PHASE 07 사용자 지정 키 및 충돌 검증으로 이관한다. 다른 물리 장비 테스트/성능 목표 완화 승인으로 해석하지 않는다. v0.4.2의 실제 사용자 검사 결과는 아직 미보고. PHASE 04 유지.
- R3 v0.4.3 성능 후보: 현재 전체 서식 변경은 모든 줄을 32비트 이미지로 재생성/압축하므로 비용이 큼. 일반 단일색 줄에서 각 alpha 값이 정확히 한 ARGB 값에 대응하는 경우 256-entry palette + 8-bit alpha index lossless compression 사용. 충돌하는 혼합색/동일 alpha 다른 ARGB는 기존 32-bit qCompress level 1 fallback. Pixel exactness preserved (not reduced color precision), no persisted format change. Existing 32MiB per-row and 128MiB snapshot limits, cancellation, old snapshot preservation and generation gates retained. Validate compressed size header and encoding before decode.
- Add all 256 alpha roundtrip, mixed-color fallback, reference raw roundtrip, malformed header/mode rejection, full 100k geometry equivalence and sampled pixel equality against same-input 32-bit reference, benchmark same CI run, retained 76 integration gates and pixel/anchor/selection safety. Report actual timings and cache bytes; no assumed speedup. Need physical FPS/latency; if optimization insufficient, investigate next hot path before phase advance. Qt 6.12.1 unchanged, no main change. CI pending.

## R3 CI checkpoint (2026-12-14)
- Source 96876bf55fc454b8dbe85226d59ce1d0ef519cdf; run https://github.com/yespick0402/studio-prompter/actions/runs/49176424716. Observed source-notices completed/success; build (macos-15, clang_64, mac-arm64) in_progress/pending; build (windows-2022, win64_msvc2022_64, windows-x64) in_progress/pending. Source/notice artifacts qt-6.12.1-corresponding-source 16702835082; qt-license-notices 16701978861. Main verified unchanged. No Qt SDK in analysis container; no independent Qt execution claimed.
- Next inspect CODEC_METRICS in both CTest logs, all regression/geometry/pixel assertions, full package integration metrics including indexed/raw row counts, package hash and 76 checks. Compare same-input reference against compact (reference timer includes capture; compact worker does not, disclose). Benchmark is one hosted run per OS, not real GPU performance. If no meaningful benefit or errors, revise codec or investigate remaining layout/raster costs; do not accept an unverified package. v0.4.2 remains last accepted sample-only package, R3 candidate not yet accepted. Mac OS shortcut conflict only is deferred by user to PHASE 07.

## PHASE 04 R3 — accepted automated gate (2026-12-14 KST)
- Source 96876bf55fc454b8dbe85226d59ce1d0ef519cdf; run https://github.com/yespick0402/studio-prompter/actions/runs/49176424716 completed success. Qt 6.12.1, Engine Lab 0.4.3. Both OS CTest PASS (including all 256 alpha values, exact mixed-color raw fallback, malformed mode/size rejection, 100k all row geometry and sampled raster equality against raw reference), package manifests before/after extraction PASS, extracted application 76/76 integration PASS. Accept for sample-only physical tests. No production release.
- Windows job 151279117232; artifact 16701942531 (21485306 bytes outer ZIP), 333 manifest entries, inner ZIP SHA256 3c3b5b2311fdce1e12f3e56279fdd309ad8425c246152444d0faedc2a8fb9bbd; integration report 16701718300, core logs 16702580658.
- Mac job 151279117202; artifact 16701714351 (34165933 bytes outer ZIP), 393 manifest entries, inner ZIP SHA256 167720c373e0802f405e5c48e0795d92f6231ed2a23878e4d1d1b6bad02f9662; integration report 16702880202, core logs 16701489020. Qt source artifact 16702835082, notices 16701978861. 30-day package/source retention.
- Same-input CTest CODEC_METRICS 100034 UTF-16 units: Windows reference_ms 2164.15 vs compact_worker_ms 849.901, reference_bytes 20015308 vs compact_bytes 3319540 (83.4% reduction), indexed_rows 6446/raw_rows 0; Mac 2240.93 vs 1504.29, 35292350 vs 23602939 bytes (33.1% reduction), indexed_rows 4304/raw_rows 0. Reference timer includes capture, compact worker excludes capture; fixed order, single hosted run per OS. Not a controlled multi-run speedup or process memory measurement. No reduction in color precision. All row geometry and sampled pixels matched, exact synthetic codec fixtures passed.
- Extracted GUI integration 100k publish: Windows initial 2747.37 ms, one-character incremental 20.7189 ms, whole style 2731.08 ms (prior R2 5300.75 ms, observed 48.5% shorter), initial compressed 31510021 bytes, 6456 indexed/0 raw rows; Mac initial 2879.09 ms, incremental 118.411 ms, whole style 3252.92 ms (prior 5683.83 ms, observed 42.8% shorter), initial compressed 41559041 bytes, 6456 indexed/0 raw rows. 4304 reused blocks. R3 incremental publication slower than R2 in both runs, especially Mac (53.2805 -> 118.411 ms), investigate on physical device; no broad improvement claim. Whole style remains multi-second, not instant; user latency/FPS target not met/verified. Hosted short software callback samples Windows preview/output 74.4941/94.5209 fps; Mac 13.3714/24.3239 fps. Not physical monitor FPS. Cross-run comparisons subject to runner variation. Further optimization required if physical test confirms delay; profile layout shaping/drawing/compression/decoding and UI capture/publication separately.
- User decision: defer only Mac Ctrl+Left desktop switching conflict to PHASE 07 shortcut customization. No broader physical validation exemption. User has not reported R2 actual tests. R3 supersedes v0.4.2 for sample testing. Ask actual Windows and Mac results for remaining R1/R2 behavior, forward/reverse, centered editor, 100k edit and whole formatting during playback, 5-minute diagnostics. Phase 04 remains open; do not claim 60FPS or instantaneous changes and do not advance to Phase 05 without gate or explicit exception. Main unchanged 65b6b95e92f4c5094dcdb32f22959ffa83f81365.

## R3 current physical test checklist
1. 기존 R1 프리뷰 비율/정렬/정지 중 드래그 및 휠
2. Ctrl+← 역재생 및 음수 속도 조절(Windows)
3. → 0 경유 정방향 재생
4. 정방향·역방향 재생 중 편집창 중앙 추적 및 선택 영역 유지
5. 정지 중 프리뷰 이동과 편집창 중앙 연동
6. 재생 중 부분 서식 변경 및 색상 정확성
7. 10만 자 시험 대본 로드 및 재생
8. 10만 자 재생 중 한 글자 수정
9. 10만 자 재생 중 전체 자간 변경
10. 송출창 5회 재개방
11. 5분 연속 송출 및 진단 정보 복사
12. 이전 PHASE 04 미검사 항목(Mac OS Ctrl+← 충돌 제외)

## PHASE 04 R3 Windows physical feedback / R4 request (2026-12-14)
- User reports R3 v0.4.3 checklist 1–9 SUCCESS: preview ratio/center alignment, signed Ctrl+Left reverse, Right through zero forward, playing centered editor sync, paused preview/editor center sync, live partial formatting, 100k load/play, live single-character change and whole spacing change. Item 10 output close/reopen unclear; explain close only separate output window with X and click 송출 테스트창 again, repeat five times, keep editor/app open. Item 12 asks list of unreported checks. Item 11 supplied diagnostics after 5-minute playback; no claim other manual items passed. Prior known Windows 11 Pro, 1920x1080 60Hz; exact machine/display count unreported.
- User supplied exact diagnostic:
```text
Engine Lab 0.4.3 · Qt 6.12.1 · windows
레이아웃 249/249 반영됨 · 위치 29736.8/509085.0 · 긴 정지 1
문서 복사 5.4 ms · 계산 1966.3 ms · 변경→반영 1976.9 ms · 압축 캐시 21.4 MiB · 재사용 문단 0
프리뷰: 60.1 FPS · p95 17.9 ms · 최대 20.3 ms · 지연 0/240 (주사율 60 Hz) | 송출: 60.1 FPS · p95 18.1 ms · 최대 20.6 ms · 지연 0/240 (주사율 60 Hz)
```
- Real Windows callback FPS target achieved in reported rolling sample (240 intervals ~4 seconds at 60Hz), not proof of every frame throughout five minutes. p95 within proposed 20ms, late 0/240. Cumulative 긴 정지 1 means at least one timer interval >250ms triggered safety pause during app session; cannot determine if it occurred during the five-minute run. Recheck start/end stall count and visible interruption, do not treat as zero. Latest layout published; last whole update ~1.98s (still >1s investigation trigger, not instant), no claim one-character timing from this report. Mac actual device result not reported; Mac OS Ctrl+Left conflict alone deferred to PHASE 07.
- R4 v0.4.4 new user request: switch editor scroll following on/off during playback, so operator can edit freely. Native checkable control above editor, default ON each launch (session only, final persistence/preset policy later); OFF stops automatic editor scroll during forward/reverse and explicit playback line/timeline navigation but leaves preview/output playback, speed, live document updates unchanged. ON immediately centers current read line without altering editor caret/selection or playback position; stopped preview/editor sync unchanged even when OFF. State included in copy diagnostics. No automatic mode switching. Add GUI checks for default, OFF playback continuity and manual scroll retention, explicit line movement protection, selection retention, ON recenter/continuity, paused sync with OFF. Keep all prior R3 core and 76 integration checks; CI pending. Qt 6.12.1 and main unchanged. No PHASE 04 completion yet.

## R4 remaining physical checks (previously unreported + new toggle)
1. 송출 테스트창만 X로 닫고 송출 테스트창 버튼으로 다시 열기 5회
2. 프리뷰 Enter 표시 켜기/끄기 및 실제 송출창 미표시
3. 선택 단어 글꼴·크기·굵기·색상·자간 적용 및 비선택 영역 유지
4. 전체 자간 재적용 시 부분 자간 덮어쓰기 및 다른 서식 유지
5. 선택 문단 행간과 전체/개별 빈 줄 간격(0 포함)
6. 중앙 정렬 후 Enter 연속 2회 이상 새 문단 정렬 유지
7. Backspace 처음 이동 및 편집 중 글자 삭제
8. Shift+↑/↓ 1줄 및 Shift+Alt+↑/↓ 10줄 이동
9. 줄 이동 키/이동량 변경, 중복 거부, 재실행 유지, 기본값 복원
10. 재생 중 프리뷰 드래그/휠 차단
11. 역재생 중 Space/Backspace 및 포커스 상실 안전 정지
12. 읽는 위치 앞 대본 수정 시 읽기 위치 유지 및 연속 수정 최신 반영
13. 송출창 좌우반전 및 리드선
14. 레이아웃 계산 중 앱 종료
15. 재생 중 따라가기 OFF 후 편집창 자유 스크롤 및 대본 수정, 송출 지속
16. 따라가기 ON 복귀 시 현재 읽는 줄 중앙 및 편집 선택 유지
17. 역재생 중 따라가기 ON/OFF 및 정지 중 양방향 동기화 유지
18. 5분 연속 재생 전후 긴 정지 횟수/진단 복사(실제 끊김 여부 포함)

## R4 CI checkpoint (2026-12-14)
- Source 64983d1082c8f9ef0e631f978e22877c5c2558b9, run https://github.com/yespick0402/studio-prompter/actions/runs/49179642267. Observed source-notices completed/success; build (windows-2022, win64_msvc2022_64, windows-x64) queued/pending; build (macos-15, clang_64, mac-arm64) queued/pending. Main verified unchanged. Do not distribute unverified v0.4.4 until both native integration reports and package integrity pass. v0.4.3 remains accepted for sample tests. Next inspect new follow toggle assertions (9 added; expected 85 checks if all run), check prior regressions, record artifacts/hashes and remaining physical tests. Windows R3 results recorded, Mac OS Ctrl+Left conflict deferred only; 1.98s latest full update and cumulative stall 1 remain open.

## PHASE 04 R4 accepted CI and Windows physical feedback / R5 (2026-12-14)
- R4 source 64983d1082c8f9ef0e631f978e22877c5c2558b9 run https://github.com/yespick0402/studio-prompter/actions/runs/49179642267 both OS CTest, extracted package and 85/85 integration PASS. Windows job 151289384764 artifact 16703418139, inner SHA256 6a3371dfc8d7b48e62bc07d1edcbf1a5fc20425850bc4ef480af642df9897f88, evidence 16703458644, core logs 16703174314; Mac job 151289384797 artifact 16703393306, inner SHA256 76dbe6e28ba5d56586dae52bac5b87e36804598542be75d95d9b051cfed76b6f, evidence 16703204868, core logs 16703383100. Qt source 16703895472/notices 16704055123. R4 accepted retrospectively for sample testing; user reported running v0.4.4.
- User R4 checklist: 1–6, 9–17, 19, 21–24, 26–33 SUCCESS; 7 individual blank control to be deleted by user; 8 alignment SUCCESS but new Enter blank gap inconsistent, fix; 18 reverse Space pause SUCCESS but preserve negative speed and resume same negative; 20 other app switch stop SUCCESS but user now requests NO stop on switch; 23 horizontal flip SUCCESS, add vertical flip; 25 clarification needed, not tested; 34 diagnostic provided. Do not repeat unrelated already passed tests unless regression detected.
- Exact Windows v0.4.4 diagnostic:
```text
Engine Lab 0.4.4 · Qt 6.12.1 · windows
레이아웃 16/16 반영됨 · 위치 11885.1/509085.0 · 긴 정지 0
재생 중 편집창 따라가기: OFF
문서 복사 4.1 ms · 계산 1833.2 ms · 변경→반영 1842.7 ms · 압축 캐시 21.4 MiB · 재사용 문단 1
프리뷰: 58.1 FPS · p95 18.5 ms · 최대 50.0 ms · 지연 5/240 (주사율 60 Hz) | 송출: 58.1 FPS · p95 18.5 ms · 최대 50.4 ms · 지연 5/240 (주사율 60 Hz)
```
- Compared with R3 rolling sample 60.1 FPS / 0 late / stall 1, R4 sample 58.1 FPS / 5 late (2.08%) / stall 0. Near 60 and p95 <=20ms, but latest ~50ms max indicates intermittent long frames. No >=250ms safety stall in current reported session. Single rolling 240-interval sample, not entire 5min; cannot attribute change to follow OFF or establish sustained cadence. Latest publish 1.843s, above proposed 1s investigation threshold; not instant. Real Mac device tests still open, only Mac OS shortcut conflict deferred.
- R5 v0.4.5 replaces R1/R2 individual blank and reverse focus/pause policies per latest user. Remove individual blank button and per-block BlankFactor property/API. Global factor stored on document, independent of selection and persistent across new Enter and setPlainText in running app; explicitly invalidates snapshot revision, only blank blocks' cache keys change on blank-factor adjustment. Blank height uses global default font metrics × global blank factor × paragraph row factor, so selected text's local font does not unintentionally change base gap. Adjust individual gap by selecting its newline/paragraph and using existing row factor 0.5–5; no separate per-blank setting and no-selection rule unchanged. Global 0 still supported. Native editor uses its own layout; common preview/output exact blank geometry is the target, no final editor layout change. Existing file/preset storage not implemented.
- Space/play button pauses preserving negative speed, next Space resumes reverse at same speed. While reverse is explicitly paused, speed adjustment preserves pause; active reverse recovery still goes through exact zero then positive on Right. Backspace/start boundary and >250ms stall safety retain zero-negative stop behavior. Remove WindowDeactivate/applicationStateChanged stop; switching apps/windows does not itself pause forward or reverse, no global hotkeys added.
- Independent vertical flip checkbox beside horizontal; both combine, only output transformed, preview normal. Existing QSG flipY supported, wired to UI; expected colored glyph coordinates checked for Y, X+Y, X, restore.
- Add core and actual GUI regression: global blank with selection, local row factor, global zero, new consecutive Enter and new script, Space reverse preserve/resume, window deactivation retains reverse, Backspace/stall safety, four orientation pixel cases. Retain R4 follow/codec/output lifecycle checks; intentional obsolete expectations replaced. CI pending. Explain remaining exit test: use 100k sample, change whole character spacing then immediately close main window using X while status shows calculation; wait for app exit, reopen and verify normal launch. No real data (save absent). If calculation ends before close, retry; existing automatic test starts worker then exits, no need repeat unrelated features.
- Main unchanged, Qt 6.12.1. PHASE 04 not complete: R5 CI, affected user tests, actual Mac and performance diagnosis remain. Do not assume user approved delay/FPS exception.

## R5 focused physical checks
1. 전체 빈 줄 설정 변경 후 연속 Enter 2회 이상 및 새 빈 줄 간격 일치
2. 글자 선택 상태에서 전체 빈 줄 설정 적용
3. 선택한 빈 줄의 줄바꿈에 행간 적용 및 다른 빈 줄 유지
4. 역재생 중 Space 일시정지 시 음수 속도 유지
5. Space 재입력 시 동일 음수 속도로 역재생
6. 역재생 중 다른 프로그램 전환 및 복귀 시 재생 유지
7. 역재생 중 Backspace 처음 이동 및 안전 정지
8. 상하반전, 좌우반전, 두 반전 동시 적용 및 원래 화면 복귀
9. 반전 중 프리뷰 정상 방향 유지
10. 10만 자 전체 자간 변경 계산 중 메인 프로그램 X 종료 및 다시 실행
11. 5분 재생 후 진단 및 체감 끊김

## R5 CI checkpoint (2026-12-14)
- Source 137a2de78d049422ecc482de325f4d3e0ffa3d53; run https://github.com/yespick0402/studio-prompter/actions/runs/49192056820. Observed source-notices completed/success; build (macos-15, clang_64, mac-arm64) in_progress/pending; build (windows-2022, win64_msvc2022_64, windows-x64) in_progress/pending. Qt source verified, main verified unchanged. No R5 package accepted until both native extracted-app integration and core regression and integrity checks pass. R4 remains last verified sample test package. Next inspect actual new policy assertions, especially global blank/new Enter, signed pause/resume and all flip pixel probes; record hashes and artifacts before providing R5 test. R4 Windows successes are retained, 25 exit test clarification and changed behavior only require focused retesting, actual Mac/performance still open.

## PHASE 04 R5 accepted CI / Windows user feedback and R6 (2026-12-14)
- R5 source 137a2de78d049422ecc482de325f4d3e0ffa3d53 run https://github.com/yespick0402/studio-prompter/actions/runs/49192056820; source notices and both OS core/extracted-app/package CI success, integration 98/98 each. Windows job 151329499097 artifact 16709340038 evidence 16708213437 core logs 16708412804; Mac job 151329499080 artifact 16709350139 evidence 16709121433 core logs 16708069765; source 16708537773/notices 16708597330. R5 accepted sample-only, user reports v0.4.5. Windows R5 1–12 SUCCESS (including prior exit during calculation pending test now passed); item 4 requests accurate cursor format display, 13 diagnostics supplied. Prior successful unrelated tests retained.
- Exact user Windows diagnostics:
```text
Engine Lab 0.4.5 · Qt 6.12.1 · windows
레이아웃 36/36 반영됨 · 위치 2477.6/339440.4 · 긴 정지 1
재생 중 편집창 따라가기: ON
문서 복사 10.4 ms · 계산 15.7 ms · 변경→반영 38.2 ms · 압축 캐시 21.4 MiB · 재사용 문단 1716
프리뷰: 57.4 FPS · p95 18.4 ms · 최대 54.0 ms · 지연 8/240 (주사율 60 Hz) | 송출: 57.4 FPS · p95 18.6 ms · 최대 50.6 ms · 지연 9/240 (주사율 60 Hz)
```
- Rolling 240 interval metrics not whole 5min: 57.4 FPS near 60 and just above proposed investigate <57, p95 <20ms; late 3.33%/3.75%, max ~50–54ms, cumulative safety stall 1. Need diagnose actual stutter/time of stall, compare follow ON/OFF under identical conditions, not claim causal effect. Latest 38.2ms edit with 1716 reused paragraphs is incremental, not directly comparable with R4 full 1842.7ms. R5 hosted whole-style Windows 3326.96ms Mac 3274.74ms; physical global latency open. Mac physical tests open; Mac OS Ctrl+Left conflict alone deferred to PHASE 07.
- R6 v0.4.6 user request: toolbar reflects actual cursor settings including font family, size, weight, character/paragraph spacing, foreground, italic, underline, strike, text highlight. Current cursor format resolved with document defaults; selected range displays first selected character/paragraph; mixed selection explicitly labeled (not per-field mixed sentinel in this lab). Display updates coalesced from cursor/selection/currentCharFormat/document signals, block toolbar signals so observing does not reformat/revise/seek. No selection still means apply changed property to entire document; selection means affected characters/paragraphs only. Global blank remains independent. Exact requested style display not font fallback availability. Default prompt foreground white, no highlight. New italic/underline/strike and highlight/clear highlight via existing QTextCharFormat selective patch; prompt canvas background separate global color, opaque, default black, both preview/output, outside letterbox colors retained. No layout rebuild for prompt background. New controls live during playback. File/preset persistence and final UI later.
- Timeline request interpreted as click on the bottom slider track (not clicking on the moving glyph canvas); native slider absolute left-click + existing drag, valueChanged seeks, periodic programmatic updates signal-blocked; preserves playback direction/speed and follow policy, updates both surfaces immediately. No new canvas click-seek, paused wheel/drag rules unchanged.
- Core tests new decorations/selected highlight/clear and actual row pixels; GUI tests display at formatted/unformatted cursor and mixed selection, read-only revision, selected paragraph values, new style controls, real preview/output highlight pixels, clear, background color actual pixels and no rebuild, real timeline click while paused and playing. Existing R5 tests retained. QColorDialog automated modal interaction not exercised; direct color application uses same document/background path. Default settings session-only. CI pending. Keep PHASE 04 until core performance and real device gate met; no approval to skip. Main unchanged, Qt 6.12.1.

## R6 focused user test
1. 커서 위치에 따른 글꼴·크기·굵기·자간·행간·글자색 표시
2. 여러 서식이 섞인 선택 범위 혼합 안내
3. 커서 이동만으로 대본 서식이 바뀌지 않음
4. 선택 영역 기울임·밑줄·취소선 적용 및 해제
5. 선택 영역 글자 음영 적용 및 제거
6. 프롬프터 배경색 변경 및 프리뷰/송출 동일 반영
7. 정지 중 재생바 트랙 클릭 및 드래그 이동
8. 재생 중 재생바 트랙 클릭 후 재생 지속
9. 재생 중 문자 서식/음영/배경색 변경
10. 5분 송출 진단 및 체감 끊김

## R6 CI checkpoint (2026-12-14)
- Source 2c4936c6f331187d723b1af9ffdeedd6bb1117ac; run https://github.com/yespick0402/studio-prompter/actions/runs/49196731222. Observed source-notices in_progress/pending. Main verified unchanged. R5 last accepted sample package. R6 not yet accepted: check both OS compilation/core/integration, exact cursor format and signal blocker behavior, actual highlight pixels (QTextLine::draw implementation must be verified by CI), background pixels and track click tests. Existing automated select helper refreshes toolbar synchronously for deterministic test setup; separately test queued user updates if necessary. Mixed selection shows first value and warning, not per-property mixed sentinel; user actual dialogs and focus behavior remain physical tests. No claim new version passed. User already passed R5 1–12; preserve results; only changed functionality and performance/actual Mac checks remain. R5 rolling 57.4 FPS and stall 1 require further profiling; no approved exception.

## PHASE 04 R6 accepted CI / Windows user feedback and R7 (2026-12-14)
- R6 source 2c4936c6f331187d723b1af9ffdeedd6bb1117ac run https://github.com/yespick0402/studio-prompter/actions/runs/49196731222; both OS source/core/extracted package/integration success 115/115 each. Windows job 151344699463 artifact 16709929179 inner SHA256 2e638bb0d7109b534e8130cbcdf902f7f415682b43daa8dea14928b41d671b6b evidence 16710995952 core 16710831450; Mac job 151344699456 artifact 16711081960 inner SHA256 3c5cd8eaedb6979ddec61064687202b70f820537347f56372e0784e9d93ed14d evidence 16710922797 core 16710468481; Qt source 16710054303/notices 16710298107. R6 accepted for sample-only testing; user reports actual v0.4.6 Windows.
- R6 user checklist 1–5,7–17 SUCCESS; 6 mixed formatting notice FAIL (needs clear notice); 18 diagnostic supplied. Prior successful R5 tests retained. R6 test only proved nonempty label and first value, with synchronous refresh helper; did not prove real queued selection signals or that text fits. Original label shared a crowded horizontal row. Exact physical failure cause unknown; improve visibility and detection together rather than claim proven clipping.
- Exact Windows diagnostic:
```text
Engine Lab 0.4.6 · Qt 6.12.1 · windows
레이아웃 51/51 반영됨 · 위치 46288.2/559993.5 · 긴 정지 2
재생 중 편집창 따라가기: OFF
문서 복사 4.0 ms · 계산 14.8 ms · 변경→반영 33.5 ms · 압축 캐시 24.4 MiB · 재사용 문단 3428
프리뷰: 59.6 FPS · p95 17.6 ms · 최대 33.8 ms · 지연 2/240 (주사율 60 Hz) | 송출: 59.6 FPS · p95 17.9 ms · 최대 33.7 ms · 지연 2/240 (주사율 60 Hz)
```
- Latest rolling sample near 60 FPS, p95 under 20ms, late 2/240 each (0.83%), incremental publish 33.5ms with 3428 reused paragraphs. Cumulative long safety stall 2 remains unresolved (not necessarily occurred in the 5-min test). R6 hosted whole-style Win 2743.68ms Mac 2668.79ms, incremental Win 27.4293ms Mac 62.4823ms; real global delay and Mac physical tests remain open. No causal claim about follow OFF or version improvement due to differing conditions; no performance exception approved.
- R7 v0.4.7: move notice to dedicated full-width two-line word-wrapped area with clear text plus high-contrast warning style, keep stable minimum height, show normal selection/caret states rather than empty label. List actual differing properties separately (family, size, spacing, row, bold, italic, underline, strike, foreground, highlight). Typed comparisons replace combined color string/early exit, preserve first selected character values and existing property-only apply rule, no document mutation from refresh. Paragraph rows included even for empty paragraphs; glyph styles compare actual overlapping text fragments. No per-control mixed sentinel; display exact mixed attributes in notice. Tests exercise queued selection path without synchronous refresh helper, named mixed fields, visibility and fitting geometry, reversed range, uniform and cleared selection, paragraph-only and decoration/highlight differences, unchanged revision. Prior 115 integration checks retained with stronger mixed assertion. No UI redesign or performance optimization outside this issue. CI pending.
- Next only test R7 affected notice, plus outstanding performance evidence/Mac physical gate. Keep PHASE 04 until gate or explicit exception, no main change. Qt 6.12.1.

## R7 focused user test
1. 글자 크기·굵기·글자색이 다른 문장을 함께 선택했을 때 혼합 서식 안내 및 다른 항목 표시
2. 자간만 다른 글자 선택 시 자간 표시
3. 행간만 다른 문단 선택 시 행간 표시
4. 음영·기울임·밑줄·취소선 차이 표시
5. 동일한 서식의 문장 선택 시 동일 서식 안내
6. 선택 해제 시 혼합 안내 사라짐 및 커서 실제값 표시
7. 혼합 선택 상태에서 한 가지 서식만 변경하고 나머지 서식 유지
8. 혼합 안내 영역 잘림 없음

## R7 CI checkpoint (2026-12-14)
- Source 1cada751743fd8e2f22530ab2e26ff267ec04813, run https://github.com/yespick0402/studio-prompter/actions/runs/49211858659; observed source-notices completed/success; build (windows-2022, win64_msvc2022_64, windows-x64) in_progress/pending; build (macos-15, clang_64, mac-arm64) in_progress/pending. Main verified unchanged. R6 accepted sample package; user reports mixed notice failure despite CI success. R7 not accepted until both platform compilation/core/extracted app integration and package integrity pass. Inspect named attribute, queued signal, full-width geometry, reversed/uniform/cleared selection tests, and previous regression reports. Then provide verified artifacts and focused mixed notice checks; no claim physical fix yet. Windows remaining performance and Mac physical test gates stay open.

## PHASE 04 R7 accepted / R8 diagnostic and UI direction (2026-12-14)
- R7 source 1cada751743fd8e2f22530ab2e26ff267ec04813; run https://github.com/yespick0402/studio-prompter/actions/runs/49211858659 completed success. Both OS core/package/extracted integration 122/122 PASS. Windows job 151393336495 artifact 16716829675 inner SHA256 65c78a15e0437a241a744621e695747c9c260d09ac074c222bf4a2dbcc8db7c0 evidence 16716907863 core 16716139580; Mac job 151393336519 artifact 16717202502 inner SHA256 3b58c78984aa9b048311f1492605a4765cbafe624bffe93fa17a6e96cb2f69e9 evidence 16717695036 core 16716689985; Qt source 16716582843/notices 16716333553. R7 accepted sample-only. User: "혼합 검출 잘 작동해" confirms mixed detection succeeds; close R6 failure, preserve other previously passed Windows feature tests. No separate R7 physical performance report or Mac physical report.
- User reiterated professional, premium UI, current Lab appears 1998-era; asks whether UI improvement after functionality. Confirm current Engine Lab only functional verification, not product appearance. Implementation direction: PHASE 05 introduce native professional UI foundation alongside editing/file features, PHASE 06–07 maintain cohesive styling, PHASE 08 concentrated final visual polish and user approval. Proposed aesthetic reference professional editing workstation (e.g. Resolve / Final Cut), not copying brands or implying final design approved. Consistent typography, spacing, icons, compact toolbars, panels, coherent settings dialogs, contrast, high-DPI scaling, accessible focus/keyboard states. Do not sacrifice readability, input responsiveness or performance for visual effects. Keep Qt native/no HTML. Preserve approved Phase02 workflow and later user changes. Before product UI changes show concrete design and seek visual approval; no redesign committed in R8.
- Remaining PHASE 04 gate: actual Mac tests, long timer gap source and sustained cadence/global restyle performance. R7 CI long style publish Windows 3407.01ms Mac 2765.08ms; incremental 32.5833ms/120.605ms, hosted runner variation; not physical GPU proof. User requested next step but did not expressly waive these criteria. Do not silently mark phase complete.
- R8 v0.4.8: reduce diagnostic/status label repaints (100ms status, 250ms metrics; fresh snapshot on copy, immediate refresh on >250ms timer gap). Avoid redundant setValue/setText/minimum calls; leave actual 8ms playback/render request timer, 32ms follow interval, safety stop, direction/speed/seek/format policy unchanged. Fixed-size GUI-thread TickTiming measures session maxima of timer gap, measured GUI stages, toolbar refresh and document capture; distinguish >250ms gap according to playing vs paused mode when next tick enters, record last gap and preceding tick stage durations. Existing cumulative long-stop counter retained. This is diagnostic context, not causality or exact time spent in GPU render; other GUI events and scheduling may contribute. No script content, no persistent telemetry. Copy current diagnostic fields. Core deterministic tests for threshold/classification/maxima; extracted integration checks live stage measurements and diagnostic copy. Retain R7 regression. CI pending.

## R8 focused performance test (after accepted CI)
1. 10만 자 대본 동일 속도 5분 재생, 따라가기 OFF, 진단 복사
2. 동일 조건 따라가기 ON, 진단 복사
3. 재생 중 부분 수정 및 전체 자간 변경, 진단 복사
4. 긴 정지 발생 시 실제 재생 중이었는지 및 체감 끊김 보고
5. Mac 실장비 기본 재생·서식·송출 및 동일 진단(Mac OS Ctrl+Left 충돌 제외)

## PHASE 04 R8 — accepted automated gate (2026-12-14 KST)
- Source 16001c33916bf455cf136bccb09ac0dee69b43ac; run https://github.com/yespick0402/studio-prompter/actions/runs/49213250689 completed success. Qt 6.12.1, Engine Lab v0.4.8. Windows/macOS core CTest PASS including timing threshold, classification and bounded maxima, package manifests before/after extraction PASS, extracted app integration 125/125 PASS and process exit. R8 accepted for sample-only physical tests, not production.
- Windows job 151397861793 artifact 16717762944 (21514206 bytes outer ZIP), manifest 333 entries, inner ZIP SHA256 bb2b04e763874f2008132a1032c83176ce2947fcfe6a8ca0ee6f85b8df522799; integration evidence 16717148746 core logs 16717533925.
- Mac job 151397861765 artifact 16717444340 (34195068 bytes outer ZIP), manifest 393 entries, inner ZIP SHA256 948a0edf26e084936617c380712691cd1d5ef640ea1ed978c63f7a5589167509; integration evidence 16717703259 core logs 16717632148. Qt source 16717473451/notices 16717073839; 30-day retention.
- R8 hosted GUI 100k publish Windows initial 3355.13 ms, incremental 34.0747 ms, whole style 3302.15 ms; Mac 3488.49/220.702/3277.51 ms. 4304 reused blocks in incremental each. Short software frame callback samples Windows 56.9704/86.158 FPS, Mac 12.3315/33.9886 FPS; not physical screen FPS. Mac incremental latency still a concern; no claim R8 faster than R7 across different runners.
- Live diagnostics exercised: Windows max timer gap 3053.14 ms, max measured tick 28.4842 ms, playing gaps 0, paused gaps 1, max toolbar .7765 ms, max capture 5.0212 ms; Mac 653.818 ms /22.6455 ms /0/1 /5.63438 ms /9.34525 ms. Gaps classified by mode when next tick begins, not proof of mode for entire gap or causal attribution. Integration does not constitute sustained physical test; cumulative maxima can include test setup, idle, dialogs and other event handling. Prior safety behavior unchanged. New copy diagnostic assertions PASS; script text excluded in tested path.
- User's R7 mixed detection SUCCESS and all previously reported Windows functional successes retained. No repeated functional checklist for Windows. Next use R8 actual package, sample 100k, same speed/monitor/format, 5min forward playback follow OFF and ON from fresh process each, output visible, copy diagnostics immediately during playback; separately measure part/global edit, report perceived interruption and playing/paused gaps. Mac physical basic functionality/IME/preview-output and same performance checks required; Mac OS Ctrl+Left conflict alone deferred. Actual Mac results and global-style target remain unverified/unmet, no approved performance exception. PHASE 04 still open. Product UI direction already recorded; concrete design review before PHASE 05 product implementation. Main verified unchanged 65b6b95e92f4c5094dcdb32f22959ffa83f81365. Documentation-only acceptance checkpoint.

## Current R8 physical test instructions (supersede earlier package references)
- Windows: https://github.com/yespick0402/studio-prompter/actions/runs/49213250689/artifacts/16717762944
- Mac ARM64: https://github.com/yespick0402/studio-prompter/actions/runs/49213250689/artifacts/16717444340
- Fresh app for each follow OFF/ON run; use 100k sample, same monitor(s), speed 10, output visible, same text format, no edits during first two 5-minute runs. Copy diagnostics while still playing. Separately change one character and whole spacing during playback and copy each diagnostic after layout settles. Record visible interruption and device/refresh rate. Do not use production scripts.

## PHASE 04 R8 Windows physical evidence / R9 (2026-12-14)
- User R8 Windows diagnostics supplied for 5-min follow OFF and ON, live one-character edit, live whole tracking change. Existing Windows functional checks complete within reported scope, do not repeat. Mac physical testing explicitly postponed by user ("맥은 나중에 완성되고 테스트할게."); defer to PHASE 09 completed-product verification, retain Windows/macOS automated CI throughout. Mac real-device checks (including IME, displays, FPS, file and settings flows) are deferred, not passed. Earlier Mac OS Ctrl+Left customization implementation remains PHASE 07. No approval to waive final real-device checks or remaining Windows performance concern.
- Exact R8 Windows reported metrics, all 60Hz, layout latest:
  - OFF: layout 5/5, position 8266.3/509085.0, copy 7.3ms, compute 19.2ms, publish 39.5ms, cache 21.4MiB, reused 3428; preview/output 59.6/59.6 FPS, p95 17.7/17.6ms, max 40.7/40.7ms, late 2/240 each; active/idle >250ms gaps 0/0, max gap 172.4ms, max GUI tick 21.8ms, stage maxima playback .2/layout 21.7/follow 2.8/request .5/UI 1.0ms, toolbar .2/capture 7.3ms.
  - ON: layout 3/3, position 29752.1/509085.0, copy 3.1ms, compute 1909.3ms, publish 1920.5ms, cache 21.4MiB, reused 0; preview/output 59.8/59.8 FPS, p95 18.0/17.9ms, max 28.9/29.0ms, late 1/240 each; active/idle gaps 0/0, max gap 172.4ms, max tick 3.4ms, stage maxima .1/3.1/2.8/.5/.8ms, toolbar .2/capture 3.1ms.
  - One-character edit ON: layout 7/7, position 9552.1/509085.0, copy 4.0ms, compute 14.4ms, publish 24.2ms, cache 21.4MiB, reused 3428; preview/output 59.8/59.8 FPS, p95 17.8/17.8ms, max 31.8/31.6ms, late 1/240 each; active/idle gaps 0/0, max gap 172.4ms, max tick 21.8ms, stage maxima .2/21.7/2.8/.5/1.0ms, toolbar .2/capture 7.3ms.
  - Whole tracking ON: layout 17/17, position 7663.5/354825.0, copy 3.7ms, compute 1707.7ms, publish 1743.8ms, cache 19.0MiB, reused 0; preview/output 59.2/59.1 FPS, p95 17.5/17.5ms, max 54.1/54.1ms, late 3/240 each; active/idle gaps 0/0, max gap 172.4ms, max tick 23.2ms, stage maxima .2/23.2/2.8/.5/1.0ms, toolbar 4.4/capture 7.3ms. User perceived approximately 3 seconds until prompt reflects whole tracking.
- All four samples cumulative long stop 0, near-60 FPS rolling 240 intervals, p95 below 20ms. No evidence of material follow-related performance penalty in these samples, but differing positions/revisions and accumulated maxima mean not a controlled comparison. No continuous five-minute FPS log; no subjective no-stutter claim beyond supplied diagnostics. Whole-style latency remains >1s investigation threshold, user reports ~3s, not solved. The measured 1743.8ms is internal change-to-publication, not guaranteed visual end-to-end.
- R9 v0.4.9 performance candidate: at most two simultaneous layout lanes for fresh large layout (>=256 blocks, hardware_concurrency >=2, incompatible previous snapshot), process bounded pairs of 32-block slices, each lane owns independent Qt value data/QTextLayout/QImage, merge in original block order with sequential y accumulation. Existing compatible previous snapshot/partial edit stays serial reuse; no new concurrent GUI/render calls. Retain cancellation, generation checks, row/cache bounds, existing published layout until entire new snapshot completes. No persistent extra cache; transient batch memory and CPU/thread creation overhead may increase, measure before acceptance. If async thread creation fails, serial fallback; worker calculation errors still propagate. Qt official threading references https://doc.qt.io/qt-6/threads-modules.html and https://doc.qt.io/qt-6/qtextlayout.html support independent image painting and reentrant layout instances. No claims of measured speedup before CI.
- New same captured 100k input serial compact vs parallel compact benchmark, exact all row geometry/encoded raster bytes and paragraph spans equality, existing serial full ARGB reference/sampled raster comparison retained, incremental reuse stays serial, integration prior 125 checks retained. Record actual LANE_METRICS and whole-style publish times per OS, parallel batch count and active/idle gaps. Reject if regressions or meaningful slowdown, investigate alternative if benefit insufficient. User retest focused on whole-style latency, actual playback. Qt6.12.1 and main unchanged. PHASE 04 stays open for Windows whole-style optimization or explicit exception; Mac physical gate deferred by user to PHASE 09. PHASE 05 product UI design review and native editing/file work next after this gate.

## R9 집중 검사 (CI 통과 후)
1. Windows 10만 자 시험 대본 재생 중 전체 자간 변경, 실제 프롬프터 반영 시간 및 진단 복사
2. 동일 대본 한 글자 수정 및 진단 복사
3. 재생 지속 여부 및 실제 끊김 체감
- Mac 실장비 검사는 PHASE 09로 이관, 현재 자동 검사 유지.

## PHASE 04 R9 accepted / further latency proposal (2026-12-14)
- R9 source 098588d6333813a2c90c71cfd7eab26690c800df; run https://github.com/yespick0402/studio-prompter/actions/runs/49232280307 success. Both OS core, extracted-app 125/125 integration and package integrity PASS. Windows job 151459110480 artifact 16726111635 inner SHA256 dffacf2d014c417905f2c23a78bf923ebcc7bf08bc65f96bd905c10cdf268e3f evidence 16726365639 core 16725956293; Mac job 151459110525 artifact 16726230508 inner SHA256 f0965518aaeaf1e459bbc4f3522f6078d06bc2672bf178bc89844d60fa83ced6 evidence 16725528343 core 16725658342. Qt source 16725801162/notices 16725896754. R9 accepted sample-only, not production.
- Same captured input serial/parallel compact 684.846/373.488ms Windows (~45.5% shorter), 1190.21/995.449ms Mac (~16.4% shorter), 67 parallel batches each; exact geometry, compressed raster bytes and spans equal. One hosted comparison per OS, fixed order, not repeated benchmark. GUI full/incremental/whole-style publish Windows 2540.74/34.3273/1301.89ms, Mac 2531.33/61.1961/1839.82ms; whole style 67 batches, initial fixture 0 batches, incremental 4304 reused. Compared to R8 whole 3302.15/3277.51ms, observed ~60.6%/43.9% lower across different hosted runs, not physical guarantee. Active/paused >250ms gaps 0/1 both, max tick 5.7077/5.58429ms. R9 actual Windows test not yet reported; >1s whole-style investigation target remains open. Mac actual deferred PHASE 09.
- User asks whether faster response is possible. Proposed next architecture (not yet approved or implemented): separate lightweight whole-document line geometry from costly raster generation, pre-render shared current viewport plus forward/reverse lookahead and publish coherently to both surfaces only when new geometry and required raster region ready; generation-tagged bounded worker cache for other pages, prioritize seeks, cancellation/latest-wins, no blank or mixed-revision display. Preserve anchor, reverse, scrolling, accurate timeline/end, decorated/multicolor text, cache bounds; never move heavy rendering into GUI/render callback, retain old complete layout until safe switch and fallback if missing. Stage timings and test true first-visible new frame, full geometry readiness, cache completion separately, including rapid restyles, reverse/seek beyond cache, output reopen, memory, 60Hz cadence. Geometry-only restyles (paragraph/blank height) can reuse existing raster when font/wrap unchanged; color-only paths may reuse exact alpha masks when safe, fallback for complex colors. Candidate targets visible response 100–200ms typical, full update under 1s on 100k sample, not guaranteed or relaxed acceptance. More threads alone not preferred because CPU/render contention. Major cache/snapshot contract change requires user approval before implementation. R9 remains last verified package, existing main unchanged. PHASE 04 remains active.

## R9 verified packages
- Windows https://github.com/yespick0402/studio-prompter/actions/runs/49232280307/artifacts/16726111635
- Mac https://github.com/yespick0402/studio-prompter/actions/runs/49232280307/artifacts/16726230508 (physical testing deferred)

## PHASE 04 R10 — approved optimization program / R10A (2026-12-14)
- User explicitly approved all six additional optimization methods proposed after R9: current viewport first, ahead/behind precompute, property-specific work, raster reuse, GPU rendering expansion, additional parallel lanes. Approval includes investigating the viewport-prioritized architecture; no separate approval needed for these agreed optimizations. Does not waive performance goals, correctness, native C++/Qt, final UI review, or final Mac physical testing. R9 remains verified fallback.
- Implement in small independently tested steps, not one risky rewrite:
  - R10A (v0.4.10, current source candidate): property-specific vertical geometry and exact row raster reuse; preserve GPU textures across generations at the same row index only if compressed raster bytes, width and raster height match. Update rectangle positions; discard changed textures, keep separate window ownership, clear Enter marks on generation change. Never reuse solely on row index, color/size guess or hash. Existing visible-range lookahead remains. This is GPU resource reuse, not full new GPU text rasterization.
  - R10B: further property-specific exact color/raster handling, eliminate unnecessary compression/decompression/texture churn where safe. Profile real bottlenecks, use exact pixel reference and mixed-color/decorations/alpha fallback. No promise that arbitrary foreground change can be recolored exactly.
  - R10C: whole-document geometry separated from raster readiness, prioritize current viewport and ahead/behind prefetch with generation-tagged bounded worker cache. Both surfaces switch coherently only when all necessary pixels ready. Explicit seek/reverse/edit/cancel/reopen tests and safe fallback; no blank, mixed-generation frame, incorrect end/timeline, or expensive synchronous GUI/render-thread rasterization. Measure first new visible frame vs full geometry/cache readiness separately. Further GPU-native paths only if actual benefit and exact rendering validated.
  - R10D: evaluate bounded adaptive parallelism beyond two lanes against R9/R10 single/two-lane references; reserve capacity for GUI/render, no unbounded workers, record total latency, peak memory, real frame timing and cancellation. Use only proven useful configuration. Revisit exact stage split/order as findings warrant, no silent feature omission.
- R10A implementation: store exact natural line height in Row; separate raster-equivalent comparison from full content. For compatible previous canvas/font/codec, same number of blocks and otherwise identical block content/style, changes to rowFactor/blankFactor reuse existing raster (blank rows remain raster-free). Recompute heights from original naturalHeight and accumulate y in original row order; preserve offsets/line breaks/Enter placement, logical anchor and complete latest-generation publication. Ordinary unchanged reuse remains; font/color/character/align changes fall back to normal path. No persistent new cache, GPU node references prior snapshot until next generation is applied; transient old/new references may coexist, validate memory in later stress tests.
- Added 100k geometry-only vs full fresh serial reference exact all row offsets/heights/y/spans/raster bytes and cache extent checks, mixed formatting and zero blank reuse check, extracted GUI full row and blank setting with actual pixel and both-window texture reuse assertions. GEOMETRY_METRICS same-input benchmark; no claim of speedup before CI. Prior 125 integration checks retained. Diagnostics include geometry-only block count and texture reuse per window. No actual viewport-first publishing yet; no additional lanes beyond R9 yet.
- Targets remain proposed visible response 100–200ms, full 100k build <1s, single edit/eligible color <50ms, row spacing <100ms, near refresh cadence and no playing long gaps. R10A addresses vertical spacing, not yet global tracking latency. CI pending. Mac actual deferred PHASE 09 per explicit request, both OS CI always required. Windows prior successes remain. Keep PHASE 04 until validated performance or explicit exception, no main change.

## R10A focused tests (after CI acceptance)
1. 10만 자 재생 중 전체 행간 변경 및 진단 복사
2. 10만 자 재생 중 전체 빈 줄 간격 변경 및 진단 복사
3. 기존 글자 색상·음영·장식·읽기 위치 유지, 프리뷰 및 송출 일치
4. 전체 자간 및 한 글자 수정 회귀 확인

## PHASE 04 R10A accepted / R10B sparse exact texture candidate (2026-12-14)
- User reports success and asks next. Interpreted as CI success, independently verified; no new physical performance evidence claimed. R10A source 92a3c564f46ed65fdb15bbd02f4d71d8772c4211 run https://github.com/yespick0402/studio-prompter/actions/runs/49234209275 completed success; both OS CTest, exact geometry comparisons, extracted-app 129/129 and package integrity PASS. Windows job 151465399030 artifact 16726921940 inner SHA256 23c88e44964240ba93e057d6d3414385ee110f0da2193022fe007f2c4d47c4f3 evidence 16726617673 core 16726637476; Mac job 151465399120 artifact 16726855810 inner SHA256 a7d7bbac0a45d85d56e998235e5099ea78d2cd79763a2e89c8ba47617d338750 evidence 16726970628 core 16726826354; Qt source 16726845944/notices 16726162606. R10A accepted sample-only fallback.
- Same captured input GEOMETRY_METRICS geometry reuse / fresh serial: Windows 3.7857/1100.12 ms, Mac 30.2468/2359.47 ms, 4305 blocks reused each. Exact all rows/spans/encoded raster bytes; mixed/zero blank test PASS. Actual extracted GUI row-spacing publication Windows 26.2753ms (worker15.8325), Mac45.86ms (worker26.4012); 4305 geometry blocks; same-index textures reused 3/3 and 4/4. Both satisfy proposed 100ms row-spacing target in this hosted test, not physical proof. Whole tracking publication still 1713.54/2715.12ms, incremental34.499/95.7269ms, initial3288.72/4026.44ms; cross-run variation, no claim tracking improvement in R10A. Active/idle long gaps 0/1 and 0/2. Physical Windows final performance pending; Mac physical deferred PHASE 09.
- R10B v0.4.11 candidate: exact sparse row codec C wrapping existing A/R compressed payload, big-endian validated crop origin and dimensions. Only omit pixels whose original premultiplied ARGB is exactly zero, preserve two-pixel transparent border where available, use crop when area <=75% of full row; noncompact reference/large or entirely transparent rows unchanged. No color precision reduction, original full image reconstructs by byte copy, invalid bounds/short/nested crop rejected. QSG uploads only cropped texture at correct original x/y; prior exact texture reuse keeps crop rectangle and adjusts y, not full width. Full logical row geometry/anchor/visible range unchanged. Existing compact palette and complex multicolor raw fallback both supported. Report count of cropped rows. No persisted script format change.
- Tests: exact synthetic alpha and mixed-color crop reconstruction/guard, malformed/nested/truncated rejection; same captured 100k input single-lane compact uncropped vs cropped benchmark and every row decoded pixel equality, unchanged geometry, reduced cumulative texture upload area. Preserve R10A geometry/texture and all prior actual GUI regression/pixel tests. CROP_METRICS compares worker time, compressed cache bytes and theoretical sum of texture pixel bytes (not actual peak GPU memory or bandwidth). CI pending; reject performance regression or correctness failures.
- Foreground-only recoloring shortcut intentionally not enabled: exact raster equivalence across Qt platform font antialiasing and decorated/color-glyph combinations not established. Keep normal exact recolor path until eligible mask handling can be proven, no claim <50ms color target. R10B remains open for further safe color optimization. R10C viewport-first coherent publication and ahead/behind worker prefetch, R10D adaptive lanes still pending. User approved all six optimizations previously; preserve goals without repeated intermediate physical tests. Qt6.12.1, main unchanged, PHASE 04 active. Next verify new CI, record evidence, continue approved optimizations only after gate.

## R10B verification
- Check exact crop reconstruction, all-row pixel reference, existing GUI probes and same-index texture reuse; actual performance testing consolidated after subsequent optimization stages. R10A accepted Windows artifact 16726921940 / Mac 16726855810 in run 49234209275.

## R10B accepted / R10B2 verification (2026-12-14)
- R10B v0.4.11 run 49236063695 both OS 129/129, CTest/manifest/actual rendered software integration PASS. Accepted fallback artifact Windows 16726869159/Mac 16727665856; inner checksums in STATUS. Not an instruction to repeat physical tests.
- R10B2 v0.4.12: check all-row foreground serial vs bounded lanes including unchanged geometry, incremental partial color reuse, whole foreground publication and actual pixels in both windows. Preserve all previous regression probes; record COLOR_METRICS and GUI color timing. No physical user test yet, combine with later R10C/D changed-path Windows tests. Mac physical PHASE 09. Do not call <50ms color target passed without measurement.

## R10B2 accepted / R10C1 verification
- Run 49240739514 both OS 131/131, exact foreground metrics and package integrity PASS; accepted sample fallback, SHA256 and artifact IDs in STATUS. No new user test requested.
- R10C1 require whole geometry/priority coverage, exact out-of-order raster assembly with same-plan identity and bounds, cancellation and incomplete rejection, mixed-format reference and 131 GUI regressions. Record STAGED_METRICS (core only), actual viewport publication/navigation/first-frame checks in C2+. Windows final consolidated physical test; Mac physical PHASE 09.

## R10C1 accepted / R10C2 verification
- v0.4.13 run 49241737638 both OS 131/131 and staged exact core PASS; accepted sample fallback checksums in STATUS. C2 candidate requires existing regressions plus immutable partial view, actual early tracking/color publication and pixel probes in both surfaces, distant seek coherent hold and eventual latest pixels. Record first request, first pixel probe (including overhead), complete latency and hold duration. Reverse, rapid revision and reopen during active staged work further C coverage before physical Windows consolidated test. Mac physical PHASE 09.

## R10C2 accepted / R10C3 verification
- Run 49243158172 both OS 137/137; actual priority pixel probes before full completion, distant seek and package integrity PASS. Evidence/checksums in STATUS. C3 require earlier logical geometry/timeline and journal, staged reopen, seek/reverse, rapid color/spacing supersession and final latest pixels/style, retain all prior regressions. Report first request/pixel/full and complete hold timing; actual display/GPU remains unverified. No intermediate physical request, Mac PHASE 09.

## R10C3 accepted / R10C4 verification
- Run 49245148641 both OS 149/149, staged reverse/reopen/rapid changes PASS. Checksums and metrics in STATUS. C4 require exact decoded QImage and origin, immutable/bounded/zero-budget fallback and cancel, both scene graphs actually upload prepared images plus prior regression checks. Record priority geometry/raster/decode, first request/pixels, full calculation and holds. Physical GPU not verified; no intermediate user test.

## R10C4 failure / R1 verification
- Windows 49246559320 fails legacy aspect/margin assertion after core and canvas ratio PASS. R1 checks actual geometry with dimensions logged, exact ratio match, narrow 2px horizontal/vertical and larger bars, real letterbox pixel fixture and size restoration. Preserve remaining C4 tests and both OS gates. No new physical test requested.

## R10C4-R1 accepted / R10D1 verification
- Run 49248092449 both OS 157/157, near-aspect geometry and actual decoded upload PASS. D1 require policy CPU/work-size bounds, exact serial/capped two/adaptive geometry and pixel results, live lane/wave bounds and prior tests. Record ADAPTIVE_METRICS and actual lane count; no >2-lane physical claim on low-core CI. No intermediate physical request. STATUS evidence.

## R10D1 accepted / R10D2 verification
- Run 49253987627 attempt 2 both OS 158/158; 2/1 actual lanes, no >2 real lane proof. D2 require exact reused foreground geometry/fresh raster versus serial, rejected incompatible edits and cancellation, fixed scrollable diagnostics/full copy, existing regressions. Report foreground reuse count, preparation and first/full timings. Physical Windows consolidated later, Mac PHASE 09.

## CURRENT: PHASE 04 R10 consolidated Windows physical test (2026-12-14 KST)
- Supersedes earlier package download instructions. Engine Lab v0.4.19 source 933b378d64ed0fda3c45e0cb86388c22aee8a58e, run 49266151063 both OS 160/160. Windows x64 https://github.com/yespick0402/studio-prompter/actions/runs/49266151063/artifacts/16741121563 ; inner ZIP SHA256 c81286f57fcae47e7dd48f206b876dd54c948def7681f2e5341c4dca094d87dc. Outer ZIP and inner ZIP both extract; run PrompterEngineLab.exe with adjacent DLL/platform files intact. No Qt or development environment install. Sample only, unsaved scripts, no broadcast. Do not disable OS security. Mac real device explicitly deferred PHASE 09.
- Same Windows monitor(s)/refresh and speed 10 as R8 if possible; report changed configuration, CPU/GPU, resolution/Hz and optional task-manager memory/GPU observations (not dedicated peak telemetry). Fresh process per 5-min run, built-in 100k sample, wait complete, output open and visible, forward playback with follow OFF then ON, no edits in these two runs. Copy diagnostics while still playing at end of each. Diagnostics cumulative gap maxima and rolling FPS, not continuous 5min trace. Separately use follow ON and live edits with output visible, report perceived change delay/visible interruption, copy diagnostics after each update reaches latest complete layout before next edit. No text selection for whole color/tracking/row/blank; ensure actual color changes. Eligible foreground reuse may be zero if format run boundaries change. First request/scene timing is not physical scanout. Do not time whole calculation by stopwatch; use change-to-publication diagnostics and note perceived first visible delay.
- Focused checklist (not a repeat of prior broad functional tests):
1. Fresh app, 100k sample initial load, output visible, copy diagnostics after complete.
2. Fresh process 100k, follow OFF, speed 10, five minutes playback and copy diagnostics while playing.
3. Fresh process 100k, follow ON, speed 10, five minutes playback and copy diagnostics while playing.
4. Live single character edit, correct reading anchor, copy diagnostics after complete.
5. Live entire foreground change with no selection, both surfaces correct color and copy diagnostics after complete.
6. Live entire tracking change with no selection, both surfaces wrap/position correct and copy diagnostics after complete.
7. Live entire row factor change with no selection, copy diagnostics after complete.
8. Live entire blank factor change with no selection, copy diagnostics after complete.
9. Rapid successive whole color/tracking edits, seek to distant position and reverse/forward, no wrong/blank/mixed frame, report any hold/jump; copy diagnostics after latest complete.
10. Output close/reopen during a large change, latest coherent frame, no crash; copy diagnostics after complete.
11. Optional Task Manager memory/CPU/GPU observation during 100k playback and global update, report device configuration and perceived responsiveness. No requirement to install measurement tools.
- User report all results, diagnostic copies per specified case; include not tested/failed honestly. Compare to R8 Windows 59.6–59.8 FPS, active gaps 0, perceived global tracking ~3s. Targets unchanged: single and eligible color ~50ms, row/blank ~100ms, visible tracking ~100–200ms, full <1s, near actual monitor rate, no active long gap, coherent correct position/pixels. Physical display scanout cannot be established by current diagnostics alone. No automatic acceptance on CI or subjective responsiveness alone; review discrepancies. Keep PHASE 04 active.
