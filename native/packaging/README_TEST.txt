Studio Prompter PRO 2.0 — ENGINE LAB v0.5.80 (PHASE 08-05D)
핵심 엔진 시험 전용. 실제 방송 및 업무 대본 사용 금지. 정식 배포 아님.
Windows x64: ZIP 전체를 풀고 PrompterEngineLab.exe 실행. DLL과 platforms 폴더를 분리하지 마십시오. Qt/개발 환경 설치 불필요. Microsoft Visual C++ v14 x64 런타임이 없는 PC는 Microsoft 공식 재배포 패키지 설치 필요: https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist
macOS: Apple Silicon, macOS 14.4 이상. ZIP 전체를 풀고 PrompterEngineLab.app 실행. ad-hoc 서명(Developer ID/공증 없음). Gatekeeper 경고가 발생할 수 있으며 시스템 보안 기능 전체 해제 금지.
기존 앱 변경 없음. 대본 저장·복구 및 모니터 지정 송출 개발 중. 프리셋과 최종 UI는 후속 단계.
MANIFEST.json은 파일별 SHA-256 및 상대 심볼릭 링크 기록. ZIP SHA-256 별도 제공.
Qt 6.12.1 동적 링크. Qt/제3자 고지와 소스 안내는 QT_NOTICES 및 THIRD_PARTY_NOTICES.txt 참조.

진단 정보 복사 버튼으로 성능 지표를 복사할 수 있습니다. 실제 방송 대신 제공된 시험 대본으로만 검사하십시오.

Backspace 처음, 정지 중 프리뷰 드래그/휠 및 편집 위치 동기화, 줄 이동 설정. UI는 시험용이며 최종 디자인 아님.

Ctrl+왼쪽: 보호된 감속/역재생(-100~100), 키 해제 후에도 역재생 지속, 오른쪽으로 0 정지 후 양수 전환. 재생 중 편집창 중앙 따라가기(커서/선택 보존), 정지 중 프리뷰 이동 시 편집창 중앙 정렬. 문서 시작/끝 스크롤 한계에서는 중앙 정렬 제한.

R3: 정확한 ARGB 색상 복원이 가능한 내부 알파 인덱스 압축; 다색 충돌 시 원본 32비트 방식으로 자동 전환. 대본 파일 형식 변경 없음.

R4: 재생 중 편집창 따라가기 체크 ON/OFF. 기본 ON(실행마다). OFF는 편집창 자동 스크롤만 중단하며 송출/재생/정지 중 동기화에 영향 없음. ON 재개 시 현재 읽는 줄 중앙으로 복귀. 진단에 상태 포함.

R5: 전체 빈 줄 설정만 유지(새 Enter 빈 줄에도 적용), 개별 빈 줄은 줄바꿈을 선택한 뒤 행간 조절. Space 역재생 일시정지/재개 시 음수 유지; 앱 전환 시 재생 유지. Backspace 및 시작 도달/긴 지연 안전 정지 유지. 좌우·상하 반전 독립, 송출창만 적용.

R6: 커서/선택 서식 표시, 혼합 선택 첫 글자 기준 안내, 기울임/밑줄/취소선, 글자 음영/음영 없음, 프롬프터 배경색, 하단 재생바 트랙 클릭 이동. 파일 저장/색상 즐겨찾기/최종 UI 미구현.

R7: 혼합 서식 독립 안내 행, 서로 다른 서식 항목 목록 표시, 동일 선택/커서 상태 안내, 첫 글자 값과 선택/전체 적용 규칙 유지.

R8: 긴 타이머 간격을 재생/정지 상태별 구분, GUI 구간 최대 및 직전 tick 기록, 상태 표시 100ms/진단 250ms 갱신. 기존 재생 타이머/안전 동작 그대로. 진단 복사에는 대본 내용 없음.

R9: 전체 레이아웃 계산 최대 2개 작업 스레드/32문단 배치, 기존 부분 수정 재사용 유지, 완성된 최신 스냅샷만 발행. Mac 실장비 검사는 PHASE 09 이관, 양 OS CI 유지.

R10A: 행간·빈 줄 변경 시 기존 래스터 재사용 및 높이/위치만 재계산; 두 화면의 동일 픽셀 텍스처 재사용. 진단에 재사용 수 기록. 화면 우선/나머지 선행 계산 및 추가 GPU 최적화는 후속 단계.

R10B: 투명 여백만 잘라 압축·GPU 업로드, 원래 좌표/색상 보존, 2픽셀 투명 경계 유지. 혼합색은 기존 정확한 32비트 방식. 글자색 변경 자체의 재계산 생략은 미적용(플랫폼별 안티앨리어싱 검증 필요).

R10B2: 모든 글자 래스터가 바뀌는 대량 변경은 기존 최대 2개 작업 스레드로 정확한 Qt 재렌더링. 일부 기존 글자 재사용 가능 시 기존 부분 수정 경로 유지. 색상 마스크 근사/재계산 생략 미적용. 전체 색상 반영 시간과 양쪽 화면 실제 픽셀 검사 추가. 실장비 성능 미검증.

R10C1: 전체 줄 배치와 문단 범위 래스터 생성 분리 및 현재 화면 범위 우선 계산·조립 핵심 엔진 자동 검사 추가. 아직 실제 GUI 조기 발행/백그라운드 채우기 미연결. 기존 완성 스냅샷만 표시.

R10C2: 대량 서식 변경 시 현재 화면 우선 이미지 발행, 나머지 백그라운드 최대 두 작업 스레드. 미준비 위치 이동 시 두 화면 동일 마지막 정상 화면 유지 후 우선 계산; 전체 위치/타임라인 기준은 완성 스냅샷 발행 때 갱신. 우선 요청·장면 반영·대기 시간 진단. 실제 장비 및 추가 탐색/역재생/연속 변경 검증 후속.

R10C3: 우선 화면이 준비되는 시점에 전체 줄 배치와 재생바/편집 위치도 최신 기준으로 갱신. 동일 세대의 이후 이미지 조립은 위치 재매핑 없이 진행. 미준비 이동은 마지막 정상 화면 유지, 대기 종료까지 측정. staged 재개방·역재생·연속 색상/자간 변경 자동 검사 추가. 실제 장비 미검증.

R10C4: 현재 화면+150px 범위를 먼저 준비하고 넓은 선행 영역은 이후 처리. 작업 스레드에서 우선 화면 압축 해제 후 두 창에서 동일 불변 QImage 공유(뷰당 최대 16MiB, 초과 시 기존 해제 경로 유지). GPU 텍스처는 창별 별도 소유. 준비/해제/업로드 진단 추가. 실제 GPU 최적화와 물리 표시 속도 미검증.

R10C4-R1: 화면 비율과 작은 실제 여백의 자동 검사 판정 분리. 정확한 16:9/2px 좌우·상하 여백/일반 여백과 실제 화면 픽셀을 각각 검사. 시험 후 프리뷰 크기 복원. 엔진 및 캐시 정책 변경 없음.

R10D1: CPU 논리 코어 수의 절반 수준(최대 4개) 및 대본 문단 수 기준 적응형 이미지 작업 스레드. 3~4개 작업 시 배치 16문단, 나머지 32문단, 한 번에 최대 64문단. 현재 화면 우선 및 부분/행간 재사용 유지. 실제 사용 작업 수/배치 진단. 실제 CPU/GPU 성능은 미검증.

R10D2: 글자색만 변경되고 텍스트·글꼴·서식 구간·문단 속성이 완전히 일치할 때 기존 줄 배치 재사용, 이미지 전체는 정확한 Qt 방식으로 재생성 및 줄 정보 대조. 다른 변경은 기존 계산. 진단 영역 84px 고정 높이/스크롤/전체 복사 유지. 실제 성능 및 물리 GPU 미검증.

PHASE 05-01: 정식 UI 기초 개발용. 다크 테마, 상단 파일·설정·송출, 편집/프리뷰 전용/분할, 진단 별도 창, 좌우 정렬 추가. 파일 버튼/찾기 비활성(후속 구현). 기존 엔진 및 앱 시험용 식별자 유지. 10만 자 시험 대본 및 진단 복사는 진단 창 안에 있음. 실제 방송 금지.

PHASE 05-02A: 찾기/바꾸기 편집 패널, 대소문자, 이전/다음 순환, 줄바꿈 검색(\n), 역슬래시(\\), 선택한 검색 결과만 변경 또는 모두 바꾸기. 일괄 변경은 한 번 Undo/Redo, 10,000건/100만 UTF-16 한계 초과 시 전체 변경 취소. 전체 서식 Undo 및 독립 확대/붙여넣기는 후속. 실제 방송 금지.

PHASE 05-02A-R1: 줄바꿈 무시 기본 ON. Enter/강제 줄바꿈을 건너 단어 검색, 원본 범위 선택, 띄어쓰기 유지. 정확한 줄바꿈 검색은 \n. 암묵적으로 줄바꿈을 건넌 결과의 바꾸기/모두 바꾸기는 변경 전 전체 취소; 명시적으로 \n을 검색할 경우 변경 가능. 일반 결과 개별 변경은 기존 지원.

PHASE 05-02B1: 실행 취소/다시 실행 버튼, Qt native history에 전체 기본 글꼴과 전역 빈 줄 설정 포함, 기존 문자/문단 변경·검색 일괄 변경과 동일 기록 사용. 배경색 및 송출 환경설정 history와 안전 붙여넣기/독립 확대는 후속. 실제 방송 금지.

PHASE 05-02B1-R1: Qt 첫 문단 초기 문자 서식도 전체 글꼴과 함께 native undo 기록에 포함. 빈 문서/글자색만 변경/기존 첫 문단 서식 보존 회귀 검사 추가. 기존 실패 검사는 유지.

PHASE 05-02B2: 기본 텍스트 붙여넣기, 별도 서식 유지 버튼(지원 문자 속성만), 원본 텍스트 일치 검증 및 불가 시 순수 텍스트, 이미지 단독 및 과다 입력 거부, 배경색 native undo/redo 및 레이아웃 미재계산. 실제 방송 금지.

PHASE 05-02C: 편집창 50/75/100/125/150/175/200% 독립 배율(기본 100%). 표시 변환만, 대본/프리뷰/송출/Undo 변경 없음. 실제 한글 IME 후보창 및 혼합 DPI는 사용자 검사 필요. 실제 방송 금지.

PHASE 05-03B: 독립 TXT 코덱 자동 검사 후보. 실제 열기/저장 UI는 아직 비활성화. 기존 파일 변환과 실제 문서 연결은 다음 단계. 사용자 테스트 불필요.

PHASE 05-03C1: 기존 TXT 전체 설정 변환 자동 검사 후보. HTML 부분 서식 변환과 파일 UI 미구현. 기존 원본에 쓰지 않음. 사용자 테스트 불필요.

PHASE 05-03C2: 기존 HTML 부분 서식을 허용 목록 파서로 해석하는 자동 검사 후보. 실제 편집기 및 파일 UI 미연결. 기존 원본에 쓰지 않음. 사용자 테스트 불필요.

PHASE 05-03C3: 명시적 CP949/EUC-KR 읽기와 실제 Chromium DOM 기반 기존 저장 코드 검증. 앱 실행에 Python/Chrome 추가 설치 불필요. 실제 파일 UI는 아직 비활성화.

PHASE 05-03D1: 실제 QTextDocument 읽기 전용 캡처와 분리 문서 복원 자동 검사 후보. 실제 편집창 교체 및 저장/열기 버튼은 아직 연결하지 않음.

PHASE 05-03D2: live editor memory-only capture/validated replacement, undo-aware global baseline and signal rebinding. File actions remain disabled until 05-04; no user test required.

PHASE 05-03D3: canonical native recapture, independent full row geometry/pixel comparison, actual preview/output pixel comparison, pure UTF8 export contract. File buttons remain disabled until 05-04.

PHASE 05-04A: isolated bounded real filesystem reads, content-hash conflict detection, QSaveFile atomic commit with direct-write fallback disabled. File actions still disabled until lifecycle/controller gates; no user files touched by automated tests.

PHASE 05-04B: file menu/new/open/save/save-as/plain export, guarded destructive actions and clean signature, protected imported original. Actual lifecycle tests use isolated QTemporaryDir, no user data; native dialog interactions remain physical-test work. Recovery not implemented yet; manually save important documents.

PHASE 05-04C1: isolated recovery store, native payload and header checksum, atomic checkpoint, exclusive QLockFile writer, explicit discard. Tests use QTemporaryDir only. Live timer/startup recovery not connected until C2; manual saves remain necessary.

PHASE 05-04C2: normal launch uses an exclusive app-local recovery slot and a 10-second changed-document timer. Startup restore/discard/cancel, source protection, successful-save and confirmed replacement cleanup. Integration uses isolated temporary paths and accelerated real timer; --integration and --smoke never access the user recovery folder. Actual killed-process/relaunch and recovery cost evidence remain C3; physical tests remain 05-05/09.

PHASE 05-04C3: packaged child process real timer checkpoint, force-kill and fresh process restore; stale lock and original sentinel verified. Recovery cost and frame callbacks sampled on 100k mixed text, follow off/on. Metrics are diagnostic, not physical FPS acceptance; synchronous capture/validation/I/O unchanged pending measured evidence.

PHASE 05-04C4: recovery value extraction stays on document owner thread, encoding/hash/validation/file I/O move to a single async writer. New edit revisions cannot be acknowledged by stale completion; guarded cleanup drains writer. Reset frame meters for separate equal 1500ms windows; report GUI capture, worker encode and I/O separately. Physical FPS not certified.

PHASE 06-01B: Qt monitor inventory, automatic secondary preference, explicit safe choice, local preference persistence. Logical dimensions and scale, not asserted physical pixels. Missing/ambiguous/weak remembered targets require confirmation. Monitor menu disabled while test output is active. Existing test window is still windowed and not routed to selection; actual output routing/fullscreen next 06-01C. Earlier notes are historical.

PHASE 06-01C1: selected QScreen native window routing, initial movable window on one monitor/fullscreen on multiple, explicit fullscreen/window toggle and saved normal size/geometry request. Pinned target loss or screen mismatch hides/closes output and pauses; no automatic reroute. Existing integration starts windowed, new explicit native fullscreen transition and simulated target-loss checks. Physical taskbar/Dock, multi-monitor/hotplug and native transition behavior still pending. F5/F11/Esc/double-click/gather next 06-01C2. Historical notes superseded.

PHASE 06-01C2: app-local F5 start/stop, F11 and left double-click fullscreen/window toggle, Esc close output only; input/modal guards, no held-key repetition. Gather deliberately closes old output and opens one new windowed session on operator screen, preserving playback and next-start monitor preference. Brief output interruption possible; no automatic routing. Actual multi-monitor/hotplug/DPI tests pending. Historical notes superseded.

PHASE 06-02B: internal portable geometry value and opt-in metadata v2 codec, legacy conversion tests. Live editor/file/recovery still uses metadata v1; v2 is rejected by the existing live controller until all geometry fields can be preserved and rendered. No new settings UI or output geometry behavior yet. Do not use internal v2 fixtures as work documents.

PHASE 06-02C1: opt-in shared layout geometry, asymmetric horizontal wrap, vertical safe-area/lead/start/end calculations, priority and raster reuse. Actual Surface rendering and live document settings remain classic pending C2/D. New offscreen layout tests include ~100k input. Do not use internal v2 fixtures as work documents.

PHASE 06-02C2: configured geometry through internal controller, shared actual preview/output safe-area clip, lead coordinate/style/opacity and independent flips; paint-only lead changes do not start layout. Actual GUI pixel regression runs with opt-in geometry then restores classic mode. User-facing settings, TXT v2 live storage, undo and recovery activation remain pending PHASE06-02D; current live app uses classic geometry and v1 files.

PHASE 06-02D1: 내부 문서 모델의 송출 설정 보존/복원 검사. 일반 파일 및 복구 경로는 기존 형식 유지, 실제 설정 UI는 후속 단계. 실제 방송 금지.

PHASE 06-02D2A: 내부 송출 설정 native Undo/Redo 회귀 검사. 저장·복구와 연결 전에는 실제 사용자 조작을 활성화하지 않음.

PHASE 06-02D2B: 송출 설정 Qt 위젯 구현 및 자동 검사. TXT v2 파일/복구 경로 연동 전 일반 사용자는 조작할 수 없음.

PHASE 06-02D3A: 복구 저장소의 명시적 TXT v2 지원 및 구버전 복구 데이터 호환 검사. 실제 사용자 설정 활성화는 아직 보류.

PHASE 06-02D3B1: 실제 문서 파일/복구 컨트롤러의 TXT v2 선택 경로 자동 검증. 일반 실행에서는 기존 형식 유지. 사용자 설정 활성화는 후속.

PHASE 06-02D3B2: 일반 실행에서 TXT v2 및 화면·송출 설정 활성화. 기존 v1/일반 TXT/레거시 가져오기 지원. v2 설정 포함 TXT는 기존 클래식 엔진에서 열 수 없으므로 필요한 경우 순수 TXT 내보내기 사용. 실방송 금지, 물리 장비 검증은 별도.

PHASE 06-02D4A: 신규 송출 설정이 적용된 10만 자 대본의 실제 두 창 픽셀, 편집/레이아웃/복구 성능 측정. CI는 소프트웨어 렌더러이며 물리 GPU 및 실제 주사율 검증은 별도.

PHASE 06-02D4B1: 저코어 CPU 렌더링 병렬 처리 후보. 64문단 파동 상한 및 4레인 최대 유지, 실제 성능 검토 전 개선 확정 아님.

PHASE 06-02D4B2: 최초 줄바꿈·행 위치 계획의 제한 병렬 처리와 동일 입력 순차 비교. 성능 개선 여부는 CI 측정 후 판단.

PHASE 06-02D4B2-R1: Mac의 줄바꿈 계획은 순차 계산으로 복원, 글자 이미지 생성 병렬화 유지. Windows 기존 병렬 계획 유지. 실제 장비 및 성능 목표 검증 별도.

PHASE 06-03A: 대본 마커 인식 및 번호 입력 상태 모델 독립 검증. 사용자 조작/렌더링 연동은 후속 단계.

PHASE 06-04B: 송출 중 OS 절전 방지 요청, 종료 시 해제, 전원/세션 중단 안전 종료.

PHASE 07-01A: 운영 단축키 설정 — 재생/속도/역재생/처음/송출/전체화면/줄 이동, 중복 및 예약키 확인, 기본 복원. Esc 긴급 종료와 숫자+Enter 마커는 고정. 표준 파일·편집 키 사용자 지정 후속. 실제 OS 키 충돌 및 실장비 검증은 미완료.

PHASE 07-01B: 파일·편집 단축키 설정, 새 파일/열기/저장/다른 이름 저장/찾기/Undo/Redo/잘라내기/복사/일반 붙여넣기/전체 선택. 대본 입력 보호를 위해 Ctrl/Cmd 조합 또는 기능키, 기본값 복원, 운영키 충돌 검사. 실제 OS/IME 검증 별도.

PHASE 07-02A: 사용자 프리셋 내부 저장 모델 및 무결성 테스트 추가. 실제 관리 화면/적용/기본 시작/공장 초기화/TXT 및 기존 JSON 입출력은 후속 단계. 기존 기능 및 사용자 데이터 변경 없음.

PHASE 07-02B1: settings > presets > user preset manager. Save current global settings and same-platform keys; rename, duplicate, confirmed overwrite/delete, set/clear default reference. Applying presets, startup defaults and factory reset are pending B2. No script content or positional formatting stored.

PHASE 07-02B2A: native preset rebasing and in-place format transaction engine. Existing manager remains unchanged; live apply/startup/reset controller and UI follow B2B after CI. No change to saved catalog schema.

PHASE 07-02B2B: confirmed apply and factory reset, safe stopped/no-output guard, same-platform local keys, startup named default before recovery. Factory reset retains catalog and startup designation; clear designation separately to keep factory defaults on next launch. Document formatting and geometry/background share one native Undo; environment/key preferences are not document Undo. Foreign/absent shortcut tables keep current local keys.

PHASE 07-02C1: portable preset TXT codec and legacy v1.2.7 JSON migration engine; UI import/export and source/destination protection integration follow C2. Native export never includes local shortcuts. Legacy mapping produces conversion warnings; not all old settings have native equivalents.

PHASE 07-02C2: actual preset manager TXT export and TXT/legacy JSON import. Export creates only a new .txt file; no overwrite of any existing file. Duplicate import names require a new unique name, review and explicit confirmation; legacy conversion warnings shown in review details. No automatic apply/default/key changes. Integration uses isolated paths instead of native file picker; physical picker and actual old Electron exports pending.

PHASE 07-03: reading estimates use current native layout distance / steady speed; reverse estimates to beginning, zero or pending layout unknown. Actual moving time includes forward/reverse, excludes pause/zero/drag/long stall. Wall elapsed includes pauses until natural forward end; final eased tick clipped. Full run requires start at zero, no manual seek/document change; partial sessions labeled. Go Start/new file/replay reset. Not microphone measurement. Native UI update throttled. Physical stopwatch and integrated user tests pending.

PHASE 07-03-R1: fixed-height two-line reading display keeps preview dimensions independent of changing text. Exact D3 roundtrip captures require same settled viewport density, three stable native grabs and report window/image size, DPR, render serial and per-surface exact match. No pixel tolerance or disabled HD renderer. Verify both OS.

PHASE 07-03-R2: explicit document epoch invalidates scene identity even if Qt coalesces clear/new snapshots. Deterministic sorted text layer then Enter marker layer, exact crop-origin-based texture reuse coordinates; normal edits retain cache. Exact comparisons retained, Enter bitmap/coordinates and epoch checked; mismatch logs pixel bounds/count/max channel delta.

PHASE 07-03-R3: roll back R2 text/marker layering and base crop-origin reuse changes after both OS distant-seek regression. Isolate explicit document epoch reset only on previous R1 Surface code; keep full pixel gate and diagnostics, add cropped texture equality and capture state, capture both positions before asserting. Normal large-document seek/cache structure restored; both OS CI required.

PHASE 07-03-R4: paint-only device-aligned lead rectangle in item coordinates, whole physical pixels within canvas, one-pixel minimum for a visible clipped subpixel line. Stored half-pixel thickness, logical lead/start/end, opacity, mirroring and text pipeline unchanged. Test Mac 592x298 fractional preview, standard output, Retina, custom mirror, edge and invalid geometry; exact two-position and return-to-start captures. Both OS CI pending.

PRE-PHASE08-F1 v0.5.68: new/save-as/plain export suggests local yyyyMMdd_HHmmss_first line.txt, safe basename, editable dialog, ordinary Save retains bound path. Zero-width marker projection core only (live renderer unchanged until next gate). Human-readable TXT metadata pending. See docs/v2/PRE_PHASE08_FEEDBACK_PLAN.md.

PRE-PHASE08-F2A v0.5.68: opt-in zero-width reading geometry in shared layout, staged raster, source row intervals, jumpable marker-only row, bounded annotation label metadata, native 2x glyph reconstruction and reuse tests. Live activation/annotation renderer/insertion policy deferred F2B after CI; existing live marker behavior unchanged.

PRE-PHASE08-F2B v0.5.68: live zero-width body layout, marker annotations in existing gutter (elided/omitted if insufficient), body-safe insertion, exact actual native pixel comparison left/center/right and number jump/undo/visibility. Source TXT unchanged. Physical retest pending.

PRE-PHASE08-F3B: normal TXT Save/Save As writes Korean editable V3; open supports V1/V2/V3 and legacy. Plain export, recovery, preset format and canonical digest unchanged. Native picker and physical Notepad review still require user test.

PRE-PHASE08-F3B-R1: explicit cross-platform Qt import-review widget, plain text warning, default and Escape No, only explicit Yes imports. Independent review/cancel state diagnostics; canonical codec and rendering untouched. CI pending.

PHASE08-01A: approved A-R3 native chrome foundation only. New color picker/favorites, clock fields and history are later stages. UI_CHROME_PASS and existing tests required. Actual monitor/visual/DPI checks remain pending.

PHASE08-03A: local history value/store and isolated core tests only. Live history and deletion UI are not connected until 08-03B. No actual broadcast use.

PHASE08-03B: actual local playback history, nonmodal history window, asynchronous single worker and confirmed selected/all deletion. Candidate CI and physical testing pending. Test documents only.

PHASE08-03B-R1: correct C++ nested history task/result type declaration order; no change to behavior or tests.

PHASE08-04: five settings categories with scrollable content and accessible fields; extracted package isolated Qt 1.25/1.5 scale probes. Actual monitor and OS accessibility testing remains pending.

PHASE08-04-R1: explicit accessible name on graphics-proxy-owned editor; null-safe DPI probe and immediate diagnostics/evidence. Existing scale and geometry assertions preserved.

PHASE08-04-R2: repair Windows PowerShell DPI report regex and remove duplicate tail; preflight native packaging script syntax on both runners. DPI and all other gates unchanged.

PHASE08-05A: compact editor-local scrollable toolbar, native output always-on-top with default F6 and customizable shortcut. On macOS native fullscreen Space, pin applied on windowed return; OS-global hotkeys not registered. Physical stacking tests pending.

PHASE08-05A-R1: preserve legacy F6 Undo through shared startup/preset migration; explicit newer conflicts remain rejected. No change to editor layout or native pin implementation.

PHASE08-05A-R2: avoid redundant native output level writes, especially on normal OFF gather/fullscreen teardown path. Log gather position, elapsed, speed, mode, stall and target evidence. Unchanged timing/safety gate.

PHASE 08-05B: HEX 우측 견본을 즐겨찾기 칸으로 끌어 놓고 적용. 취소 시 기존 색/즐겨찾기 유지. 글자색 6칸, 음영 4색+고정 없음(툴바), 배경 즐겨찾기 없음. 편집창 B/I/U/S 토글, 정렬 아이콘 및 좌/우 방향 되돌리기/다시 실행 아이콘. 자동 검증 후 사용자 확인. 서식 단축키·속도 2단계/0 유지 및 설정 통합은 다음 소단계.

PHASE 08-05C: 굵게 Ctrl/Cmd+B, 기울임 Ctrl/Cmd+I, 밑줄 Ctrl/Cmd+U, 취소선 Ctrl/Cmd+Shift+X (사용자 지정 가능). 속도 1 기본 2, 속도 2 기본 5, 두 번째 감속/가속 기본 Shift+왼쪽/오른쪽. 보호 역방향 감속 및 +/- 버튼은 속도 1 조절량 사용. 재생 도중 속도 0은 움직임만 멈추고 회차 유지, 가속하면 자동 재개. 명시적 일시정지/안전 정지와 구별. 구형 설정을 읽되 기존 키 충돌 시 신규 기본 키만 미지정. 환경설정 내부 통합은 후속 단계.

PHASE 08-05D: 환경설정의 재생·단축키, 프리셋, 고급·진단을 같은 창 안에 표시합니다. 단축키는 양쪽 표를 함께 검증해 적용하고, 미적용 변경은 닫으면 폐기합니다. 프리셋 적용/초기화 후 설정창을 유지하면서 현재 값을 다시 표시합니다. 이름 입력·파일 선택·위험 작업 확인은 유지합니다. 하단 진단 버튼은 환경설정 고급·진단으로 이동합니다.
