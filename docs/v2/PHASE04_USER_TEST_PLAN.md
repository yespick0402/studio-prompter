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
