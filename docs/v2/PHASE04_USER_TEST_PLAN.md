# PHASE 04 — physical device test plan (user test pending)
Use only v0.4.0 artifacts from the accepted run 48750682947 recorded in STATUS. 03D dual-platform gate passed; authorized for sample-only user tests.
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
14. Shift+left hold reverse, release immediate stop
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
- Actions: https://github.com/yespick0402/studio-prompter/actions/runs/48750682947
- Windows x64: https://github.com/yespick0402/studio-prompter/actions/runs/48750682947/artifacts/16504290421
- Apple Silicon Mac: https://github.com/yespick0402/studio-prompter/actions/runs/48750682947/artifacts/16503373105
- GitHub 로그인 후 Artifacts에서 해당 OS만 다운로드. 바깥 ZIP을 풀면 안쪽 ZIP과 SHA-256 파일, 통합 보고서가 있음. 안쪽 ZIP도 풀고 Windows는 PrompterEngineLab.exe, Mac은 PrompterEngineLab.app 실행. Windows DLL 및 Mac 앱 번들은 분리하지 않는다. macOS Gatekeeper/Windows SmartScreen 경고 시 실제 표시 내용을 먼저 보고하고 전체 보안 해제 금지. 테스트용 앱, 실제 방송/업무 대본 금지. 저장 미구현.
- 진단 정보 복사 버튼: 재생 중 (일시정지하지 말고) 클릭하여 이 대화에 붙여넣는다. 60Hz 테스트부터 권장. 초기/전체 서식 변경 지연 03D CI 약 2.4~3.5초, 개별 문자 변경 발행 19~48ms; 실기기 반영·GPU FPS 확인 필요.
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
14. Shift+← 누름 역재생 및 해제 정지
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
