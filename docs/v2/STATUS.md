# 개발 진행 현황 / 이어서 작업하기
기준일: 2026-12-14 KST
현재 단계: PHASE 04 — R3 자동검사 완료 / 실제 장비 성능·기능 검증 대기
프로젝트: Studio Prompter PRO 2.0 (가칭)
개발 브랜치: v2-development
기존 기준: main 65b6b95e92f4c5094dcdb32f22959ffa83f81365 (v1.2.7, Electron)
정식 2.0 배포: 없음
신규 C++/Qt: Qt 6.12.1 Engine Lab v0.4.3; 양 OS 코어/패키지/통합 76/76 PASS; 실장비 검증 대기

## 확정된 사항
- 기존 기능은 참고하고 UI/내부 엔진은 새로 설계한다. C++ + Qt 6 + CMake 방향, 웹 브라우저 엔진 미사용.
- 설정 단순화, 송출 안정성, 자간 및 빈 줄 간격 정확성, 프리뷰/송출 공통 레이아웃이 핵심.
- Windows x64 / macOS ARM64 우선. GitHub Actions 중심으로 자동화, 사용자 실사용 테스트 및 피드백 이후 최종 배포.
- 기존 앱과 main을 보존한다. 신규 브랜치에서 개발 기록 및 소스를 분리한다.

## 단계 현황
| 단계 | 상태 | 증거/비고 |
|---|---|---|
| 01 기능 기획 | 완료 | 사용자 R1 기능 범위 승인 및 R2 A안 확정; PHASE01_FEATURE_PLAN.md |
| 02 UI·UX | 기획 완료 | R2 이후 사용자 다음 진행 지시, R2 구현 기준 채택; 개별 사용자 실검증 미보고 |
| 03 핵심 엔진 | 완료 | 03A–D 양 OS CI, 패키지 및 통합 검사 36/36 PASS; run 48750682947 |
| 04 핵심 엔진 실사용 검증 | R3 사용자 테스트 대기 | v0.4.3 양 OS 76/76 PASS, run 49176424716; 전체 스타일 지연 개선, 실장비 성능 미검증 |
| 05 편집 | 미착수 | |
| 06 송출 | 미착수 | |
| 07 부가 기능 | 미착수 | |
| 08 통합·피드백 | 미착수 | |
| 09 안정성 | 미착수 | |
| 10 정식 배포 | 미착수 | |

## 다음 작업 (순서)
1. 확정 v0.4.3 패키지(run 49176424716)로 Windows·Mac 실제 GPU, R1/R2 미검사 동작, 10만 자 부분/전체 변경 및 5분 진단 검사. Mac OS 단축키 충돌 검사만 PHASE 07 이관.
2. 실측 결과 및 지연 원인 분석, 필요 최적화와 재검증. 전체 서식 여전히 수 초, Mac 부분 반영 지연 관찰. 60FPS 미검증.
3. PHASE 04 통과 조건 충족 또는 명시적 예외 승인 후 PHASE 05 진입. 기존 main 유지.

## 결정·변경 기록
- 2026-12-11: 기존 프로그램은 기능 만족도가 높지만 설정 복잡성, 송출 끊김 및 부분 서식 오류가 있어 신규 엔진/화면 재개발 방향을 합의했다. 최종 목표와 단계별 검증 계획을 GitHub에 저장하도록 요청받았다.
- 2026-12-11: 기존 main 보존을 위해 v2-development 브랜치에 문서를 분리하는 방식을 선택했다. 개발 문서만 저장하며 기존 소스와 빌드 설정은 그대로 둔다.

- 2026-12-11: PHASE 01 정적 소스 조사와 상세 기능 기획안 작성. 기존 테스트 선언 24개 확인, 실행하지 않음. main CI 성공 기록 유지. 사용자 승인 전 제안으로 보관. 신규 실행 코드 및 CI 변경 없음.

- 2026-12-11 R1: 사용자 요청대로 전용 프로젝트 파일 폐지, TXT 선택적 하단 설정/프리셋 TXT, 설정 없는 TXT 현재 설정 유지, 단일 서식 도구 및 전체 적용 시 부분값 덮어쓰기, 빈 줄 조작 하나, 모든 변경 실시간 반영, 내부 사용자 프리셋/기본값/공장초기화, 알림 설정 제거, 조작형 UI 시안 요청을 반영. 한컴 공식 도움말 조사 완료. 선택 없음 정책만 확인 대기.

- 2026-12-11 R2: 사용자 A안 최종 승인. 선택 없으면 전체, 선택 있으면 해당 범위. PHASE 01 완료, PHASE 02 시작.

- 2026-12-11 PHASE 02 R1: 조작형 HTML 시안과 UI 설계서 제작. 브라우저 자동 검증(HTML 직접 주입)에서 전체/부분 자간, 개별 빈 줄, 재생, 별도 출력창 실시간 대본 동기화, TXT 저장 옵션/일반 TXT 가져오기, 세션 내 프리셋 저장/기본 지정 통과. file:// 접근은 검사 환경 정책에 의해 차단되어 실제 로컬 파일 실행 및 프리셋 영구 보관은 사용자 확인 필요. C++/Qt 제품 코드 및 Actions 변경 없음.

- PHASE 02 R2: 사용자 프리셋/관리 통합, 선택 범위 서식, 프리뷰 Enter 토글, 역재생/줄 이동 안전 조합 및 단축키 지정 요구 반영. R2 브라우저 자동 검사 PASS 및 Git blob 일치 검증. 안전 정책(hold-to-reverse, 0 일시정지/명시 재생, 단일 보호 키 확인)은 제안이며 실제 사용자 검토 대기. file:// 환경 제한 및 실제 OS/장비 미검증. 제품 소스/CI 변경 없음.

- 2026-12-11: 사용자의 '다음 진행해줘'를 R2 기획 진행 승인으로 해석. PHASE 02 종료(개별 실사용 결과 없음). PHASE 03A 시작. C++/Qt 6 네이티브 첫 소스와 CI 정의 작성. 실제 빌드/검사/패키징 결과 별도 기록.

## 이슈 / 미확정
- 끊김과 부분 자간/빈 줄 오류는 사용자 보고이며, 정확한 발생 조건과 원인 재현은 미완료.
- 구체 UI/TXT 메타 스키마/기본값/Qt 모듈·버전·라이선스/서명·공증/Intel Mac 등 지원 범위 미확정. 기존 기능 분류 및 주요 정책은 R1 승인.
- 기존 main Actions 성공은 신규 엔진의 증거가 아님. 신규 CI 양 OS 빌드/코어 테스트 성공; 패키징·실제 화면/성능/실사용 안정성 확인 대기.
- 공개 GitHub 저장소이므로 실제 사용자 대본, 개인정보, 인증정보, 비밀 키를 커밋하지 않는다.

## 이후 작업 시 기록할 항목
날짜 / 단계 ID / 사용자 요구·결정 / 변경 파일과 커밋 SHA / 자동 검사와 CI 링크 / 사용자 테스트 결과 / 미검증 및 차단 문제 / 다음 단계 및 진입 조건.


## PHASE 03A first CI / local playback evidence
- Source commit: b9ec43e260b174ad6d39e70eb587a23a2449638f.
- CI run: https://github.com/yespick0402/studio-prompter/actions/runs/48741245253 . Branch push triggered automatically; observed jobs:
- build (windows-2022, win64_msvc2022_64, windows-x64): completed/success; engine_tests 1/1 PASS, 100%, 0.05 sec; artifact 16499710204.
- build (macos-15, clang_64, mac-arm64): completed/success; ARM64 runner verified; PrompterEngineLab built; engine_tests 1/1 PASS, 100%, 1.01 sec; artifact 16499536527.
- Local Linux g++ C++17 isolated playback header compiled with -Wall -Wextra -Wpedantic -Werror; git blob 22c47e7be2139272e5e6a34c63a6c8079e5d210b matches the repository. 12/12 assertions PASS (elapsed time, speed change, zero limit, negative input, explicit restart, reverse, release, stall, end, beginning, NaN, reverse boundary). This is not the Qt or platform test result.
- No executable package has been distributed. The CI workflow in 03A uploads test logs only. Dual-OS compile and offscreen core tests PASS. PHASE 03A complete. Standalone package/compliance, async layout, memory scaling and real GUI/performance verification remain outstanding. PHASE 03 is not yet complete.

## PHASE 03B 구현 기록
- 03A 기준 commit 12b5380afff4e003ca8c8177090dd4286d280af1. 최신 레이아웃 작업 한 개, 취소 및 버전 일치 검사, 변경되지 않은 문단 압축 이미지 재사용, 실제 발행 시점 읽기 위치 매핑, 0/정지 안전 우선 가감속, frameSwapped 계측, 10만 자 시험 대본 버튼 및 자동 검사 추가. CI 결과 확인 전 통과 선언 금지. 배포 없음.

## PHASE 03B — CI results / checkpoint (2026-12-11)
- Source commit: 187195f4f28ba303de8c90c6181e5969a9c05b60.
- CI: https://github.com/yespick0402/studio-prompter/actions/runs/48745146484. Both Windows x64 and macOS ARM64 jobs completed successfully; compile and engine_tests 1/1 PASS on each. Verbose logs show 34 check labels on each OS, including the 03A regression set, easing/zero/reverse safety, row decode and reuse, offset remap, visible-range search, async cancellation/completion, 100k text layout and incremental update.
- Windows job 149846797625: CTest 2.33 s; 100,034 UTF-16 units, 8,599 visual rows, raw-equivalent bytes 1,089,116,160, compressed raster bytes 20,008,862; full worker 2,184.68 ms; incremental after one character insertion 2.3311 ms, 4,304 reused blocks.
- macOS job 149846796868: CTest 3.88 s; 100,034 UTF-16 units, 6,457 visual rows, raw-equivalent bytes 793,313,280, compressed raster bytes 35,264,379; full worker 2,867.05 ms; incremental after one character insertion 4.96979 ms, 4,304 reused blocks.
- Test-log artifacts: [{"name":"v2-engine-test-logs-mac-arm64","id":16501261943,"size":1438,"expired":false},{"name":"v2-engine-test-logs-windows-x64","id":16499973734,"size":1180,"expired":false}].
- Independent local C++17 g++ test: Git blob 9b2c958b5dde5d9745564319f0ffb75e89298e7b matches fetched playback.hpp; 12/12 PASS with -O2 -Wall -Wextra -Wpedantic -Werror (time partition invariance, gradual startup, deceleration, zero, negative, explicit restart, reverse, release, stall, end/start bounds, NaN). No local Qt SDK; Qt platform tests are from CI.
- Raw-equivalent is a calculated sum of uncompressed row pixels, not measured prior process RAM. Compressed bytes exclude document, metadata, dual snapshots, decoded visible row textures and Qt overhead. Worker timings exclude GUI capture, editor work, scene graph upload and actual presentation; single-run CI observations, not guaranteed live response. Full relayout still takes seconds, so full-font/spacing changes on 100k text and continuous editing need actual performance validation and possible additional optimization. Different platform font fallback/metrics explain possible differing rows; cross-platform exact layout is not asserted.
- frameSwapped instrumentation implemented but not exercised by offscreen core tests; physical display/60FPS not established. Latest-revision publication and live GUI behavior need integration/physical tests. Current frame meter ignores idle gaps >1s and reports rolling intervals; stalls separately counted. 
- Minor known packaging/UI corrections: CMake project and bundle build version 0.2.0 but macOS short version string remains 0.1.0; diagnostics and METRICS output contain literal backslash-n in a few labels/logs. Correct with 03C before delivering a package, and retest. No standalone binaries distributed; Qt license/security/deployment review and app smoke test still pending.
- PHASE 03B implementation and automated engine gate PASS. Next 03C package preparation, version/diagnostic cleanup, Qt license review, deployment validation; then 03D integrated smoke/automated gate before PHASE 04 real user test. Do not claim PHASE 03 or final product complete. Main unchanged at 65b6b95e92f4c5094dcdb32f22959ffa83f81365.

## PHASE 03C implementation
- Qt 보안 공지/공식 배포 문서 검토. 6.12.1로 갱신, macOS 14.4+ 최소 지원 변경(시험 기준), Windows x64 유지. Lab 0.3.0. Qt source/notice artifact, Windows/macOS ZIP, SHA-256, 추출 후 구조/서명/기본 실행 검사 workflow 구성. 결과 대기, 배포 완료 아님. PHASE03C_PACKAGING.md 참조.

## 03C initial CI evidence
- Source commit cc5fcfcb4c2691454d0448a72aa8d49762eb2335. CI https://github.com/yespick0402/studio-prompter/actions/runs/48748228788.
- source-notices job 149857162969 completed/success; exact Qt source SHA-256 PASS, 297 extracted notice files. Artifacts: corresponding source 16501642054 (444373322 bytes); license notices 16501537487 (925907 bytes). 30-day retention, not a permanent source hosting solution for public distribution.
- Observed matrix status: build (macos-15, clang_64, mac-arm64) in_progress/pending; build (windows-2022, win64_msvc2022_64, windows-x64) in_progress/pending. Package and launch results not yet confirmed at this checkpoint.
- Qt 6.12 documented minimum macOS 14.4; actual package deployment target and compatibility need check. No production release or main changes.

## 03C R1 retry — confirmed initial failures and corrections
- Initial run 48748228788: source verification PASS; Windows SDK installation failed before compilation with aqt 3.3.0 requesting nonexistent nested qt6_6121/qt6_6121/Updates.xml. Qt repository changed Windows layouts since 6.11. Upstream fix PR https://github.com/miurahr/aqtinstall/pull/1000 merged; inspected pinned upstream commit 4c759852b1108cc801d8e24979136b895b5155d4 metadata.py confirms win64_msvc2022_64 -> msvc2022_64 mapping for Qt >=6.11. Use install-qt-action's documented aqtsource pinned to that commit for retry, retain checksum verification and exact Qt 6.12.1; no downgrade or insecure hash bypass.
- Initial macOS: Qt 6.12.1 compile and CTest PASS, macdeployqt and ad-hoc codesign verify PASS. Dependency inspection falsely rejected otool universal Mach-O architecture header (path to libqcocoa.dylib itself). Fix otool to inspect arm64 slice and only indented dependency lines; still reject actual external paths. Add explicit deployment target 14.4 and vtool build metadata logging. No package published from first run.
- Retry same gates; first failed run evidence retained. No user action or production release.

- Retry commit 8b2f270d78b1dd80327539032984ec38c927f2f3; Actions run https://github.com/yespick0402/studio-prompter/actions/runs/48748812722. Local synthetic dependency filter check PASS: architecture header, @rpath and system dependency paths accepted; external runner SDK dependency rejected. Real package validation still required.

- Local CI-only package_checks.py exact Git blob f60e70add44b6514509440f955e34b558959afc2: synthetic package manifest creation/readback PASS on both simulated package layouts; expected rejection PASS for tampered DLL, wrong PE machine architecture and absolute escaping symlink. These are checker tests, not actual packaged binaries or real OS launches.
- R1 source-notices succeeded, artifacts 16502359046 (Qt source) and 16502304306 (notice set). Observed R1 matrix: build (windows-2022, win64_msvc2022_64, windows-x64) in_progress/pending Configure Windows; build (macos-15, clang_64, mac-arm64) in_progress/pending Upload verified test package. Follow current Actions run before claiming 03C completed.

## PHASE 03C final R1 checkpoint — PASS (2026-12-11)
- Source/packaging commit 8b2f270d78b1dd80327539032984ec38c927f2f3; verified successful run https://github.com/yespick0402/studio-prompter/actions/runs/48748812722.
- Qt 6.12.1 source job PASS, exact official source SHA256 cedb7a6dd4aec5d1c9d03df46028a523c9a274869528a6f3041667f47d14966f and 297 notice files. Source artifact 16502359046 (444373322 bytes), notices 16502304306 (925907 bytes). 30-day source and package artifact retention; permanent source access/per-component redistribution review before formal public release.
- Windows x64 job 149859876750: Qt 6.12.1 install and compile success; engine_tests 100% PASS, 100034 UTF-16 units, full worker 2720.55 ms, incremental 2.5085 ms, reused blocks 4304. Manifest 333 entries before/after unzip, PE x64 and version checks, package-local software-backed process launch PASS. Artifact 16503110607 (21443211 bytes outer artifact). Inner ZIP SHA-256 2e2f2f47557c752e18084f55e84cb43531dfb7cc9a22e58662ca2ff45052b71c. Test log artifact 16502603908.
- macOS ARM64 job 149859877013: compile and engine_tests 100% PASS; 100034 UTF-16 units, full worker 2486.93 ms, incremental 9.11117 ms, reused blocks 4304. ARM64, vtool minos 14.4, dependencies/RPATH scan, ad-hoc codesign, manifest 393 entries before/after unzip, ZIP checksum, package-local software-backed process launch PASS. Artifact 16501788640 (34120953 bytes outer artifact). Inner ZIP SHA-256 d4c71afb6ee758172d8dffab560164040211a1078077af9b23324f481293bfb1. Test log artifact 16502776338.
- App version 0.3.0, separate engine-lab identifier. Windows unsigned and Microsoft VC runtime may require official installer; Mac ad-hoc signed, no notarization. Qt 6.12.1 update and macOS min 14.4 chosen for this lab; no actual macOS 14.4 device test. No final release.
- Both packages uploaded after checks, not user acceptance. Smoke only verifies short process launch/exit on hosted runners with software backend, does not prove initialized scene graph, correct displayed text, GPU performance or clean user machines. PHASE 03C completed. Next 03D integrated state/scene graph verification per PHASE03D_INTEGRATION_PLAN.md, then package/readback and PHASE 04 actual user test after gate. No manual user action now.
- Main unchanged: 65b6b95e92f4c5094dcdb32f22959ffa83f81365.

## PHASE 03D 구현
- Lab 0.4.0, Qt 6.12.1 유지. 추출된 실제 앱에서 --integration 보고서 및 실패 exit code 검증, 장면 그래프 렌더 세대/텍스처/Enter 표시와 grabWindow 문자 픽셀 검사, 위젯 서식/재생, 최신 결과/오류 보존, 10만 자, 반복 송출창/종료 및 프레임 콜백 검증 추가. 실패 시 보고서 보관. GPU 및 실제 장비는 PHASE 04. CI 결과 대기. 사용자 자료 저장 없음.

- Source candidate 9c287b9e526eb10115c56f327bd7188a4db479e1 / run 48750617241 superseded before acceptance: code review found report/stream lifetime would end before event loop; fixed in 524f504d70e2057949dc892c90eb2373299b87ab / run 48750682947. Also require fresh render serial and visible pixel evidence after each output reopen rather than relying on cached counters. Use only the latter candidate (or subsequent corrected run) as evidence; never distribute superseded artifacts. CI runs serialized.

- Superseded run 48750617241 completed/failure on both platforms. Both compile/core tests and extracted package manifests passed; Mac integration process SIGSEGV, Windows report lacked INTEGRATION_PASS. The pre-existing report/stream lifetime defect was found by code review before run completion and corrected in R1; crash stack not captured, so exact crash causation not asserted. No packages from this run accepted. R1 run 48750682947 source-notices PASS, matrix now started. Integration results still pending.

## PHASE 03D R1 — completed automated integration gate (2026-12-11 KST)
- Accepted source commit 524f504d70e2057949dc892c90eb2373299b87ab; CI https://github.com/yespick0402/studio-prompter/actions/runs/48750682947 completed/success. Version 0.4.0, Qt 6.12.1, Windows x64 QPA windows and macOS ARM64 QPA cocoa; software scene graph explicitly verified. Qt exact source and notices passed; source artifact 16503342667, notice artifact 16503660981, same 30-day retention. No production release.
- Windows job 149867186227: core regressions PASS, 333 manifest entries verified pre/post ZIP extraction, executable architecture/version PASS, actual packaged application integration 36/36 PASS and successful process exit. Package artifact 16504290421 (21459251 bytes outer ZIP), evidence 16504530187, core logs 16502759298. Inner ZIP SHA256 480253b68c27ced5a5fb1e87a34002c34600216d07a16db97ca21057ca10ffe4.
- macOS job 149867186298: core regressions PASS, 393 manifest entries verified pre/post extraction, ARM64/macOS min 14.4/dependencies/ad-hoc signature PASS, actual packaged app integration 36/36 PASS and successful process exit. Package artifact 16503373105 (34137393 bytes outer ZIP), evidence 16503865848, core logs 16503492473. Inner ZIP SHA256 6fa1add3c3b3f92424cf88d49bfc1a1ec993204df21de89d2966aa0e4d46d787.
- Both: actual scene graph textured rows/current snapshot generations and nonempty bright text pixels from grabWindow; preview-only Enter markers; selected character spacing/size/weight/color, selected paragraph/explicit blank, overwrite only changed property; positive playback, live edit, zero stop, app-local synthetic protected reverse/release/deactivate/row seek; stale result ignored and injected error retains existing snapshot; rapid edits latest; 100k publish and incremental reused blocks 4304 plus logical read anchor; whole spacing change; five output close/reopen with fresh render and pixel evidence; callback samples; clean exit with pending layout. Pixel checks are not pixel-for-pixel identity and injected failure is not a real OS worker fault. No physical-key/IME/device tests yet. Whole style 100k test executed stopped, not while playing; that live workload remains for PHASE 04.
- Measured integration metrics (one hosted run; publication measured after last contentsChanged, not key-to-screen/scanout): Windows initial full worker 3421.2 ms, publish 3434.51 ms, compressed 30557437 bytes; incremental worker 3.1246 ms, publish 18.6711 ms; whole-style worker 3465.66 ms, publish 3474.85 ms; callbacks preview 42 / output 43, avg 74.2775 / 75.5794 fps. Mac initial full worker 2387.29 ms, publish 2398.32 ms, compressed 38973616 bytes; incremental worker 7.96275 ms, publish 47.7808 ms; whole-style worker 2540.93 ms, publish 2555.59 ms; callbacks preview 10 / output 16, avg 16.1621 / 25.8194 fps. These are short rolling software callback samples, not physical display FPS. Mac below 60, Windows above 60 does not prove refresh cadence. Long whole-document restyle still 2.6–3.5 s and is a performance concern, not accepted as meeting immediate update. Investigate in PHASE 04, optimize and retest before PHASE 05 if needed. No relaxed goal or exception approved.
- PHASE 03 automated scope completed (03A–D); PHASE 04 now awaiting user physical tests on both OS. Accepted artifacts only from run 48750682947. App lab not final R2 UI, no file save/recovery, configurable shortcuts/presets, full monitor selection/fullscreen, or real production use. Windows unsigned, official VC runtime may be needed; Mac ad-hoc signed/no notarization, ARM64 macOS 14.4+. Existing main unchanged 65b6b95e92f4c5094dcdb32f22959ffa83f81365. User data not modified. Before formal release review permanent corresponding source/third-party notices and signing. 

## PHASE 04 R1 — Windows 사용자 피드백 (2026-12-11)
- 사용자 Windows 11 Pro, 1920x1080, 60Hz. v0.4.0 사용 중 중앙 정렬 Enter 2회 후 왼쪽 정렬 오류 및 아래 개선 요청 보고. 나머지 체크리스트 개별 PASS 및 실제 FPS/진단, Mac 결과는 미보고. PHASE 04 유지.
- Backspace 처음(편집/입력 필드에서는 문자 삭제 유지); 프리뷰 기준 캔버스 960x540, 비율 고정 및 외부 회색, 실제 송출은 검정 외부, 캔버스 외부 글자 클리핑; Enter 연속 시 현재 문단 정렬/서식 계승(개별 빈 줄 속성은 새 문단에 복사하지 않음).
- 정지 중 프리뷰 드래그/휠 위치 조정, 재생/역재생 중 차단. 정지 중 편집 커서와 프리뷰 읽기 줄을 연동, 편집창 사용자 스크롤 연동, 프리뷰 이동 시 편집 커서 해당 줄로 이동; 재생 중 편집은 송출 위치를 강제 변경하지 않음. 오래된 레이아웃 사용 방지 및 최신 발행 시 커서 반영. 자동 줄바꿈은 공통 송출 레이아웃 기준.
- 이전/다음 줄 이동 두 그룹, 기본 Shift+↑/↓ 1줄 및 Shift+Alt+↑/↓ 10줄. 설정에서 4개 단일/조합 키와 두 그룹 1–100줄 범위, 중복/기존 고정키 충돌 검사, 단일키 경고, 복원 및 테스트 앱 전용 QSettings 저장. 전체 단축키/프리셋은 PHASE 07에서 완성. 정지 중에만 편집 위치 동기화; 명시 줄 이동은 재생 중에도 가능.
- UI는 핵심 엔진 검증용, 최종 디자인 아님. R2 합의 레이아웃 및 실제 제품 UI/UX 개선은 PHASE 05~07에서 적용하고 PHASE 08 사용자 디자인 검토. 임시 줄 이동 설정 버튼은 최종 우측 상단 설정으로 통합. 현재 Lab v0.4.1 후보. Qt 6.12.1 유지. 기존 main 변경 금지. 양 OS 통합 회귀 CI 결과 대기; 10만 자 전체 스타일 지연 및 실제 GPU FPS는 여전히 미해결/미검증.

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

## PHASE 04 R2 — 사용자 요구 변경 (2026-12-11)
- R1 v0.4.1 사용자 추가 피드백: Ctrl+왼쪽 보호 역재생 및 음수 속도 변화, Ctrl 해제 후 일반 오른쪽으로 음수 감소→0→양수, 재생 중 편집창 위치 연동, 프리뷰 이동 시 편집창 읽는 줄을 하단 아닌 중앙에 배치. 개별 기존 검사 결과는 아직 미보고.
- R2가 이전 R2 UI/PHASE 04 R1의 hold-to-reverse/키 해제 즉시정지 규칙을 대체한다. 물리 Ctrl+← (macOS Qt MetaModifier 매핑), 2단위 감속; 양수에서 0을 거쳐 음수, -100~100 시험 범위. 키 누름 반복으로 연속 조절, 키 해제 후 역재생 지속. 일반 왼쪽/직접 입력/버튼은 역재생 진입·심화 금지, 일반 오른쪽/+는 음수 완화, 정확히 0에서 즉시 정지, 다음 + 입력으로 정방향 자동 재생(역재생에서 복귀하는 경우). 일반 정지 상태에서 양수 설정만으로 재생하지 않는 이전 규칙 유지. 명시 정지/처음/앱 비활성/긴 지연/문서 시작 도달은 역재생 0 정지. -100 한계, 2단위 및 정확한 0 경유는 시험 구현값.
- 편집창과 프리뷰 읽기 줄 중앙 연동. 재생/역재생 중 약 32ms 간격 편집창 스크롤만 동기화; 편집 커서/선택 유지, 현재 송출 스냅샷의 오프셋을 편집 저널로 매핑. 정지 중 프리뷰 이동은 커서도 이동하고 읽기 줄 중앙으로 스크롤. 문서 양 끝은 스크롤 범위 내 제한(빈 여백 추가하지 않음). 실제 편집/IME 및 프레임 영향은 사용자 검증 필요.
- v0.4.2 시험 후보. 이전 68개 통합 검사 기반으로 역재생 계약 변경에 따른 기존 검사를 수정하고 음수 속도 경계/중앙 스크롤/편집 선택 보존 추가. Qt 6.12.1 유지, main 보존. CI 미확정. 10만 자 전체 스타일 지연, 실제 GPU FPS 여전히 미해결. PHASE 04 유지.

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
