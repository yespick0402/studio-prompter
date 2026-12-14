# Studio Prompter PRO 2.0 — 개발 기준서
기준일: 2026-12-11 KST | 상태: 개발 방향 확정, PHASE 01·02 기획 완료 / PHASE 03 핵심 엔진 제작 완료 / PHASE 04 실사용 검증 진행

## 1. 개발 배경 (사용자 요구)
기존 프롬프터의 기능 자체는 만족하지만, 설정이 과도하게 많고 복잡하여 현장에서 빠르고 정확히 사용할 수 없다. 송출 중 끊김, 특정 줄 자간 설정 실패, 특정 빈 줄 간격 미반영 등 불안정성을 경험했다. 기존 HTML 기반 구현이 아닌 독립적인 데스크톱 소프트웨어를 원한다.
기존 결함의 원인이 HTML 자체인지 기존 구현인지는 아직 재현/규명하지 않았다. 기술 전환만으로 해결을 보장하지 않으며, 원인에 해당하는 사례를 회귀 테스트로 검증한다.

## 2. 최종 목표 및 확정 방향
- 방송·촬영·강연·행사에서 안정적이며 빠르고 정확히 조작할 수 있는 오프라인 전문 프롬프터.
- 기존 기능과 사용자 경험은 참고하되, 내부 엔진과 UI를 새로 설계한다. 기존 HTML/CSS/JavaScript 및 Electron/Chromium 엔진을 재사용하지 않는다. 브라우저 엔진에 의존하는 Tauri도 제외한다.
- C++ + Qt 6 + CMake를 기본 기술 방향으로 채택한다. Qt Quick GPU 가속 송출을 지향하고, 편집과 송출은 공통 문서/레이아웃 결과를 사용한다. 구체적 모듈/스레드/프로세스 설계, 버전, 배포 라이선스는 기술 검증 후 확정한다. Qt 사용만으로 끊김 방지가 보장되지는 않는다.
- Windows x64, macOS Apple Silicon ARM64 우선. Intel Mac 및 Windows ARM64는 미확정.
- GitHub Actions로 두 OS 빌드·자동 테스트·설치물 생성. 사용자의 로컬 Python/개발 환경 설치 불필요. 실제 OS/물리 장비 테스트는 사용자가 수행한다.
- 신규 개발과 기존 프로그램을 분리하고, 안정성 우선으로 핵심 엔진 먼저 검증한다.
- 기획 → UI 설계 → 구현 → 자동 빌드/자동 검사 → 실사용 테스트 → 피드백 반영 → 최종 검증 → 사용자 승인 후 배포.
- 제품명 Studio Prompter PRO 2.0은 가칭. 정식 버전/패키지 식별자 및 배포 정책은 추후 확정한다.

## 3. 기존 프로그램 참고 기준
저장소 yespick0402/studio-prompter, main 기준 SHA 65b6b95e92f4c5094dcdb32f22959ffa83f81365, package.json v1.2.7. Electron + electron-builder, index.html 중심 구조. 확인된 마지막 Actions 성공 실행: https://github.com/yespick0402/studio-prompter/actions/runs/44636949389 (2026-11-19).
기존 Mac 빌드 ARM64 DMG/ZIP, Windows x64 portable EXE/ZIP. Mac ad-hoc 서명이며 정식 Apple 공증 없음. 기존 workflow는 main/master push 및 수동 실행. 신규 브랜치 빌드 지원은 별도 구성해야 한다.
기존 소스 및 README는 기능 조사·호환성 검토 용도로만 사용한다.

## 4. 기능 기획 초안 (상세 유지/개선/통합/삭제 여부는 PHASE 01 확정)
상세 조사와 분류 및 제안 정책은 [PHASE01_FEATURE_PLAN.md](PHASE01_FEATURE_PLAN.md)를 참조한다. 사용자 피드백 R1 및 승인된 범위를 반영했다. 미확정 항목은 명시적으로 구분한다.
| 영역 | 조사 및 기획 범위 |
|---|---|
| 대본 | 새 파일, 열기, 저장/다른 이름으로 저장, 파일명/수정 상태, 종료 시 저장 확인, 자동 복구, 기존 TXT/설정 호환 |
| 편집 | 문자/부분 서식, 찾기·바꾸기, Undo/Redo, 붙여넣기, 한글 IME, 선택·커서와 프리뷰 연동 |
| 화면 | 2분할, 편집 전용, 프리뷰 전용, 분할 비율, 독립 송출창 |
| 서식 | 글꼴, 글자 크기·굵기·색상, 자간, 행간, 문단/빈 줄 간격, 정렬, 배경색 |
| 레이아웃 | 상하좌우 여백, 화면 비율/해상도, 시작/종료 위치 |
| 스크롤 | 재생/정지, 일반 속도 0 이상, 보호 단축키 역재생, 속도 증감, 부드러운 가감속, 처음/끝, 보호 단축키 줄 이동, 진행률바, 휠·드래그 |
| 리드선 | 표시 여부, 위치, 색상, 두께, 투명도 |
| 마커 | #마커, 구간 이동, 송출 숨김/표시 |
| 송출 | 모니터 선택, 전체화면/창모드, 모으기/종료, 좌우·상하 반전, 프리뷰 동기화 |
| 시간 | 현재 속도 기준 예상/남은 시간, 처음부터 끝까지 실제 재생 시간, 정지 포함 전체 경과, 수동 이동 구분 |
| 설정 | 단축키 지정/충돌 검사/복원, 프리셋 저장·복제·기본값·가져오기·내보내기, 공장 초기화 |
| 안정성 | 강제 종료 복구, 송출 오류/모니터 변경 처리, 진단, 대본/프리셋 보호 |
| 도움말 | 사용법, 단축키, 버전 정보 |

신규 후보(미확정, 기본 범위에 포함시키지 않음): 리허설 모드, 대본 재생목록, 블루투스 리모컨, 스마트폰 원격제어, 다중 동시 송출, 읽기 기록 관리, 음성 인식 스크롤, DOCX 가져오기. 여러 모니터 중 하나를 선택하는 기능과 여러 화면 동시 송출은 구분한다.

## 5. UI/UX 방향
운영자 화면: 대본 편집 + 실시간 프리뷰, 빠른 재생/정지/속도/진행률/시간 조작, 독립 송출 시작. 프리셋은 우측 상단 설정 안으로 통합하고 중복 관리 버튼 제거. 운영 프리뷰 리드선 옆 Enter 표시 토글(실제 송출 숨김). 송출 화면: 대본 및 필요한 리드선만 표시, 운영 메뉴/팝업/커서 노출 방지.
설정 접근을 3층으로 단순화한다.
- 자주 사용하는 조작: 메인 화면에서 접근(재생, 속도, 글꼴/크기, 자간/행간, 반전, 송출 등 후보).
- 대본별 설정: 여백, 빈 줄, 정렬, 리드선, 색상, 시작/끝 위치.
- 환경설정: 모니터, 단축키, 프리셋, 자동 저장, 가감속 및 고급 항목.
구체적인 배치/기본값/단위/단축키는 PHASE 01~02에서 사용자와 확정한다. PHASE 02는 사용자가 직접 클릭/조작할 수 있는 UI 시안으로 검토한다. 자주 사용하지 않는 옵션은 기본 화면에서 숨기고 유사 기능은 통합한다. 기능 자체를 임의로 삭제하지 않는다.

## 6. 엔진 구조 및 정확성
문서 모델(문자 범위/문단/명시적 빈 줄/마커) → 공통 텍스트 레이아웃(줄바꿈, 문자 위치, 높이, 캐시) → 재생 엔진(단조 시간, 속도, 위치, 이동) → 운영 프리뷰 및 송출 렌더러.
- 글꼴·크기·자간·색상·행간·정렬·빈 줄 간격은 속성별 단일 서식 도구로 조작한다. 전체 적용 시 해당 속성의 기존 부분값도 덮어쓰고, 선택 적용 시 해당 범위만 변경한다. 전체/부분 별도 컨트롤 금지. 한컴 한글 선택 범위 중심 동작 참고; 선택 없으면 전체 대본, 선택 있으면 해당 범위에만 적용(A안 사용자 확정). 자동 줄바꿈과 Enter 문단/빈 줄 구분 및 혼합값 표시 검증.
- 동일 기준 해상도/비율에 대해 프리뷰·송출은 같은 줄바꿈과 문자 배치를 사용한다. 출력 크기/미러링만 별도로 변환한다. 모니터 비율이 다를 때의 표시 정책은 설계 단계 확정.
- 재생 중 위치는 프레임 카운트가 아니라 실제 경과 시간으로 계산한다. 속도 변경 시 현재 위치를 보존한다. 렌더링은 GPU 및 캐시 활용을 목표로 하며, 매 프레임 전체 대본 재레이아웃을 피한다.
- 편집/저장/설정이 송출에 영향을 최소화하도록 불변 레이아웃 스냅샷, 작업 분리, 안전한 갱신 방식을 검토한다. 정지·재생 무관 대본·글꼴·자간·행간 및 모든 변경은 즉시 자동 반영한다. 별도 적용 버튼/정지 대기 금지. 준비된 레이아웃을 자동 갱신하고 읽기 위치 및 재생 상태를 최대 보존하며 실패 시 이전 정상 화면 및 오류 표시. 실제 지연·프레임 품질을 검증한다.
- 한글 IME, 조합문자, 혼합 글꼴, 폰트 대체, 다중 DPI, 모니터 제거/연결, 전체화면, 다양한 주사율을 검증한다.
- 대본은 .txt만 사용하고 전용 프로젝트 확장자는 만들지 않는다. 하단에 사람이 읽고 수정 가능한 설정/부분 서식 메타를 선택적으로 포함; 없는 경우 현재 설정 유지하고 대본만 로드. 프리셋 파일도 TXT 및 기존 JSON 읽기 호환. 버전 스키마, 안전한 저장/복구 및 구버전 가져오기 검증.

## 7. 안정성 목표 (아직 검증되지 않음)
60Hz 기준 60FPS 목표, 프레임 간격/지연/드롭 측정. 연속 송출 8시간 이상, 10만 자 이상 대본, 100회 송출 시작/종료. 속도 변경 및 역방향·정지 시 위치 튐 방지. 자간/행간/빈 줄 전체 및 부분 적용, 연속 빈 줄/자동 줄바꿈/한글 입력, 프리뷰와 송출 레이아웃 일치. 1·2·3대 이상 모니터, FHD/QHD/4K 및 서로 다른 DPI/주사율. 강제 종료 후 복구 및 기존 데이터 보호.
수치는 시험 목표다. 장비/측정 방식/허용 오차/합격 기준은 관련 단계에서 명시하고 실제 결과로 판정한다. 장비가 없어 검증하지 못한 항목은 미검증으로 남기고 사용자에게 알린다.

## 7-A. 사용자 확정 R1
- 전용 프로젝트 파일, 알림 위치 선택, 알림 표시 시간 설정 삭제. 일반 TXT에 프리셋 포함 여부를 선택하고, 프리셋 자체도 사람이 직접 수정 가능한 TXT. 설정 없는 TXT는 현재 설정 유지.
- 프로그램 환경설정은 내부 사용자 프리셋으로 저장하고 기본 지정 및 공장초기화 제공. 별도 환경설정 이전 파일 불필요. 대본 및 저장된 프리셋 삭제하지 않는 초기화.
- 선택 중심 서식 도구 하나, 빈 줄 간격 하나, 전체 설정 후 선택 범위 변경, 전체 다시 적용 시 해당 속성의 부분값 덮어쓰기. 선택 없으면 전체 적용(A안 확정).
- 재생 중 모든 변경 자동 실시간 송출. 스크롤 속도 통합 승인. 기타 기능 분류 승인, 보류 기능은 보류.
- 조작형 UI 시안을 보고 설정 배치 확정. 제품 코드 개발은 PHASE 03 이후.

## 8. 배포와 안전
Qt 라이선스(선택 모듈별 LGPL/GPL/상용 조건), 제3자 의존성 및 폰트 라이선스를 확인하고 배포물에 필요한 고지/소스 제공 방식 등을 마련한다. OS별 서명/공증 여부와 보안 경고를 명시한다. 기존 앱과 신규 테스트 앱의 데이터/설치 경로를 분리한다. 정식 릴리스 전 사용자 승인과 전체 검증을 요구한다.

## 9. PHASE 02 R2 요구 반영
- 선택 문자/문단/빈 줄 범위에만 해당 서식 적용, 미선택 전체 규칙 유지. 선택 문자와 문단 속성 구분.
- 일반 감속/직접 입력/슬라이더는 속도 0 미만 금지. 역재생 및 이전/다음 줄 이동은 기본 조합 단축키 보호; 일반 줄 이동 클릭 버튼 제외. 단축키는 설정에서 단일/조합 지정 및 중복 검증. 구체적인 안전 기본 키와 누름 중 역재생, 해제/포커스 유실 시 0 및 일시정지, 0 이후 명시 재생은 R2 기준으로 구현한다. 사용자의 다음 진행 지시를 기획 진행 승인으로 해석했으며 실제 사용 검사는 미완료.
- [PHASE02_UI_PLAN.md](PHASE02_UI_PLAN.md)의 R2 검토 항목을 참고한다.

## PHASE 04 R1 — Windows 사용자 피드백 (2026-12-11)
- 사용자 Windows 11 Pro, 1920x1080, 60Hz. v0.4.0 사용 중 중앙 정렬 Enter 2회 후 왼쪽 정렬 오류 및 아래 개선 요청 보고. 나머지 체크리스트 개별 PASS 및 실제 FPS/진단, Mac 결과는 미보고. PHASE 04 유지.
- Backspace 처음(편집/입력 필드에서는 문자 삭제 유지); 프리뷰 기준 캔버스 960x540, 비율 고정 및 외부 회색, 실제 송출은 검정 외부, 캔버스 외부 글자 클리핑; Enter 연속 시 현재 문단 정렬/서식 계승(개별 빈 줄 속성은 새 문단에 복사하지 않음).
- 정지 중 프리뷰 드래그/휠 위치 조정, 재생/역재생 중 차단. 정지 중 편집 커서와 프리뷰 읽기 줄을 연동, 편집창 사용자 스크롤 연동, 프리뷰 이동 시 편집 커서 해당 줄로 이동; 재생 중 편집은 송출 위치를 강제 변경하지 않음. 오래된 레이아웃 사용 방지 및 최신 발행 시 커서 반영. 자동 줄바꿈은 공통 송출 레이아웃 기준.
- 이전/다음 줄 이동 두 그룹, 기본 Shift+↑/↓ 1줄 및 Shift+Alt+↑/↓ 10줄. 설정에서 4개 단일/조합 키와 두 그룹 1–100줄 범위, 중복/기존 고정키 충돌 검사, 단일키 경고, 복원 및 테스트 앱 전용 QSettings 저장. 전체 단축키/프리셋은 PHASE 07에서 완성. 정지 중에만 편집 위치 동기화; 명시 줄 이동은 재생 중에도 가능.
- UI는 핵심 엔진 검증용, 최종 디자인 아님. R2 합의 레이아웃 및 실제 제품 UI/UX 개선은 PHASE 05~07에서 적용하고 PHASE 08 사용자 디자인 검토. 임시 줄 이동 설정 버튼은 최종 우측 상단 설정으로 통합. 현재 Lab v0.4.1 R1 양 OS 통합 68/68 PASS(run 48762871998), 사용자 재검증 대기. Qt 6.12.1 유지. 기존 main 변경 금지; 10만 자 전체 스타일 지연 및 실제 GPU FPS는 여전히 미해결/미검증.

## PHASE 04 R2 — 사용자 요구 변경 (2026-12-11)
- R1 v0.4.1 사용자 추가 피드백: Ctrl+왼쪽 보호 역재생 및 음수 속도 변화, Ctrl 해제 후 일반 오른쪽으로 음수 감소→0→양수, 재생 중 편집창 위치 연동, 프리뷰 이동 시 편집창 읽는 줄을 하단 아닌 중앙에 배치. 개별 기존 검사 결과는 아직 미보고.
- R2가 이전 R2 UI/PHASE 04 R1의 hold-to-reverse/키 해제 즉시정지 규칙을 대체한다. 물리 Ctrl+← (macOS Qt MetaModifier 매핑), 2단위 감속; 양수에서 0을 거쳐 음수, -100~100 시험 범위. 키 누름 반복으로 연속 조절, 키 해제 후 역재생 지속. 일반 왼쪽/직접 입력/버튼은 역재생 진입·심화 금지, 일반 오른쪽/+는 음수 완화, 정확히 0에서 즉시 정지, 다음 + 입력으로 정방향 자동 재생(역재생에서 복귀하는 경우). 일반 정지 상태에서 양수 설정만으로 재생하지 않는 이전 규칙 유지. 명시 정지/처음/앱 비활성/긴 지연/문서 시작 도달은 역재생 0 정지. -100 한계, 2단위 및 정확한 0 경유는 시험 구현값.
- 편집창과 프리뷰 읽기 줄 중앙 연동. 재생/역재생 중 약 32ms 간격 편집창 스크롤만 동기화; 편집 커서/선택 유지, 현재 송출 스냅샷의 오프셋을 편집 저널로 매핑. 정지 중 프리뷰 이동은 커서도 이동하고 읽기 줄 중앙으로 스크롤. 문서 양 끝은 스크롤 범위 내 제한(빈 여백 추가하지 않음). 실제 편집/IME 및 프레임 영향은 사용자 검증 필요.
- v0.4.2 시험 패키지 양 OS 통합 76/76 PASS(run 48774252463); 사용자 재검증 대기. 이전 68개 통합 검사 기반으로 역재생 계약 변경에 따른 기존 검사를 수정하고 음수 속도 경계/중앙 스크롤/편집 선택 보존 추가. Qt 6.12.1 유지, main 보존. CI 통과. 10만 자 전체 스타일 지연, 실제 GPU FPS 여전히 미해결. PHASE 04 유지.

## PHASE 04 R3 — 2026-12-14
- 사용자: Mac Ctrl+← OS 데스크톱 전환 단축키 충돌은 어차피 커스터마이징 가능하므로 넘어가자. 이 특정 검사만 PHASE 07 사용자 지정 키 및 충돌 검증으로 이관한다. 다른 물리 장비 테스트/성능 목표 완화 승인으로 해석하지 않는다. v0.4.2의 실제 사용자 검사 결과는 아직 미보고. PHASE 04 유지.
- R3 v0.4.3 성능 패키지 (양 OS 76/76 PASS, run 49176424716): 현재 전체 서식 변경은 모든 줄을 32비트 이미지로 재생성/압축하므로 비용이 큼. 일반 단일색 줄에서 각 alpha 값이 정확히 한 ARGB 값에 대응하는 경우 256-entry palette + 8-bit alpha index lossless compression 사용. 충돌하는 혼합색/동일 alpha 다른 ARGB는 기존 32-bit qCompress level 1 fallback. Pixel exactness preserved (not reduced color precision), no persisted format change. Existing 32MiB per-row and 128MiB snapshot limits, cancellation, old snapshot preservation and generation gates retained. Validate compressed size header and encoding before decode.
- Add all 256 alpha roundtrip, mixed-color fallback, reference raw roundtrip, malformed header/mode rejection, full 100k geometry equivalence and sampled pixel equality against same-input 32-bit reference, benchmark same CI run, retained 76 integration gates and pixel/anchor/selection safety. Report actual timings and cache bytes; no assumed speedup. Need physical FPS/latency; if optimization insufficient, investigate next hot path before phase advance. Qt 6.12.1 unchanged, no main change. CI PASS; physical test pending.

- R3 검증 결과: 동일 입력 캐시 Windows 83.4%, Mac 33.1% 감소. GUI 전체 자간 변경 약 2.73/3.25초. 실제 장비 성능과 즉시 반영 목표 미검증/미달 상태 유지. 상세 수치 STATUS.md 참조.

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

## PHASE 04 R7 accepted / R8 diagnostic and UI direction (2026-12-14)
- R7 source 1cada751743fd8e2f22530ab2e26ff267ec04813; run https://github.com/yespick0402/studio-prompter/actions/runs/49211858659 completed success. Both OS core/package/extracted integration 122/122 PASS. Windows job 151393336495 artifact 16716829675 inner SHA256 65c78a15e0437a241a744621e695747c9c260d09ac074c222bf4a2dbcc8db7c0 evidence 16716907863 core 16716139580; Mac job 151393336519 artifact 16717202502 inner SHA256 3b58c78984aa9b048311f1492605a4765cbafe624bffe93fa17a6e96cb2f69e9 evidence 16717695036 core 16716689985; Qt source 16716582843/notices 16716333553. R7 accepted sample-only. User: "혼합 검출 잘 작동해" confirms mixed detection succeeds; close R6 failure, preserve other previously passed Windows feature tests. No separate R7 physical performance report or Mac physical report.
- User reiterated professional, premium UI, current Lab appears 1998-era; asks whether UI improvement after functionality. Confirm current Engine Lab only functional verification, not product appearance. Implementation direction: PHASE 05 introduce native professional UI foundation alongside editing/file features, PHASE 06–07 maintain cohesive styling, PHASE 08 concentrated final visual polish and user approval. Proposed aesthetic reference professional editing workstation (e.g. Resolve / Final Cut), not copying brands or implying final design approved. Consistent typography, spacing, icons, compact toolbars, panels, coherent settings dialogs, contrast, high-DPI scaling, accessible focus/keyboard states. Do not sacrifice readability, input responsiveness or performance for visual effects. Keep Qt native/no HTML. Preserve approved Phase02 workflow and later user changes. Before product UI changes show concrete design and seek visual approval; no redesign committed in R8.
- Remaining PHASE 04 gate: actual Mac tests, long timer gap source and sustained cadence/global restyle performance. R7 CI long style publish Windows 3407.01ms Mac 2765.08ms; incremental 32.5833ms/120.605ms, hosted runner variation; not physical GPU proof. User requested next step but did not expressly waive these criteria. Do not silently mark phase complete.
- R8 v0.4.8: reduce diagnostic/status label repaints (100ms status, 250ms metrics; fresh snapshot on copy, immediate refresh on >250ms timer gap). Avoid redundant setValue/setText/minimum calls; leave actual 8ms playback/render request timer, 32ms follow interval, safety stop, direction/speed/seek/format policy unchanged. Fixed-size GUI-thread TickTiming measures session maxima of timer gap, measured GUI stages, toolbar refresh and document capture; distinguish >250ms gap according to playing vs paused mode when next tick enters, record last gap and preceding tick stage durations. Existing cumulative long-stop counter retained. This is diagnostic context, not causality or exact time spent in GPU render; other GUI events and scheduling may contribute. No script content, no persistent telemetry. Copy current diagnostic fields. Core deterministic tests for threshold/classification/maxima; extracted integration checks live stage measurements and diagnostic copy. Retain R7 regression. CI pending.

## Product UI direction — user preference 2026-12-14
- 사용자: 전반적으로 프로페셔널하고 고급스러운 UI, 현재 Engine Lab 디자인은 최종 제품에 부적합. 기능 검증용 임시 UI임을 명확히 한다.
- 제품 UI의 기초는 PHASE 05에서 편집 및 파일 관리와 함께 구현한다. PHASE 06~07은 동일한 디자인 시스템을 적용하고 PHASE 08에서 전체 UI 완성도, 시각적 통일성, 사용성, 사용자 피드백 및 디자인 승인 집중 검증.
- 제안: 전문 편집 소프트웨어 수준의 절제된 다크 톤, 정보 계층·여백·일관된 아이콘/상태 표시, 깔끔한 단일 서식 도구, 편집/프리뷰 분할과 하단 재생 제어, 우상단 설정. 특정 제품 외형 복제 아님. 기존 승인 조작 흐름/접근성/가독성 유지, 고 DPI 및 최소 창 크기 검사, 무거운 시각 효과 금지. 실제 제품 시안은 구현 전 제시 및 검토. 현재 확정된 것은 디자인 품질 방향이며 세부 색상/레이아웃은 사용자 승인 전 제안이다.

## PHASE 04 R8 — accepted automated gate (2026-12-14 KST)
- Source 16001c33916bf455cf136bccb09ac0dee69b43ac; run https://github.com/yespick0402/studio-prompter/actions/runs/49213250689 completed success. Qt 6.12.1, Engine Lab v0.4.8. Windows/macOS core CTest PASS including timing threshold, classification and bounded maxima, package manifests before/after extraction PASS, extracted app integration 125/125 PASS and process exit. R8 accepted for sample-only physical tests, not production.
- Windows job 151397861793 artifact 16717762944 (21514206 bytes outer ZIP), manifest 333 entries, inner ZIP SHA256 bb2b04e763874f2008132a1032c83176ce2947fcfe6a8ca0ee6f85b8df522799; integration evidence 16717148746 core logs 16717533925.
- Mac job 151397861765 artifact 16717444340 (34195068 bytes outer ZIP), manifest 393 entries, inner ZIP SHA256 948a0edf26e084936617c380712691cd1d5ef640ea1ed978c63f7a5589167509; integration evidence 16717703259 core logs 16717632148. Qt source 16717473451/notices 16717073839; 30-day retention.
- R8 hosted GUI 100k publish Windows initial 3355.13 ms, incremental 34.0747 ms, whole style 3302.15 ms; Mac 3488.49/220.702/3277.51 ms. 4304 reused blocks in incremental each. Short software frame callback samples Windows 56.9704/86.158 FPS, Mac 12.3315/33.9886 FPS; not physical screen FPS. Mac incremental latency still a concern; no claim R8 faster than R7 across different runners.
- Live diagnostics exercised: Windows max timer gap 3053.14 ms, max measured tick 28.4842 ms, playing gaps 0, paused gaps 1, max toolbar .7765 ms, max capture 5.0212 ms; Mac 653.818 ms /22.6455 ms /0/1 /5.63438 ms /9.34525 ms. Gaps classified by mode when next tick begins, not proof of mode for entire gap or causal attribution. Integration does not constitute sustained physical test; cumulative maxima can include test setup, idle, dialogs and other event handling. Prior safety behavior unchanged. New copy diagnostic assertions PASS; script text excluded in tested path.
- User's R7 mixed detection SUCCESS and all previously reported Windows functional successes retained. No repeated functional checklist for Windows. Next use R8 actual package, sample 100k, same speed/monitor/format, 5min forward playback follow OFF and ON from fresh process each, output visible, copy diagnostics immediately during playback; separately measure part/global edit, report perceived interruption and playing/paused gaps. Mac physical basic functionality/IME/preview-output and same performance checks required; Mac OS Ctrl+Left conflict alone deferred. Actual Mac results and global-style target remain unverified/unmet, no approved performance exception. PHASE 04 still open. Product UI direction already recorded; concrete design review before PHASE 05 product implementation. Main verified unchanged 65b6b95e92f4c5094dcdb32f22959ffa83f81365. Documentation-only acceptance checkpoint.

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

## PHASE 04 R9 accepted / further latency proposal (2026-12-14)
- R9 source 098588d6333813a2c90c71cfd7eab26690c800df; run https://github.com/yespick0402/studio-prompter/actions/runs/49232280307 success. Both OS core, extracted-app 125/125 integration and package integrity PASS. Windows job 151459110480 artifact 16726111635 inner SHA256 dffacf2d014c417905f2c23a78bf923ebcc7bf08bc65f96bd905c10cdf268e3f evidence 16726365639 core 16725956293; Mac job 151459110525 artifact 16726230508 inner SHA256 f0965518aaeaf1e459bbc4f3522f6078d06bc2672bf178bc89844d60fa83ced6 evidence 16725528343 core 16725658342. Qt source 16725801162/notices 16725896754. R9 accepted sample-only, not production.
- Same captured input serial/parallel compact 684.846/373.488ms Windows (~45.5% shorter), 1190.21/995.449ms Mac (~16.4% shorter), 67 parallel batches each; exact geometry, compressed raster bytes and spans equal. One hosted comparison per OS, fixed order, not repeated benchmark. GUI full/incremental/whole-style publish Windows 2540.74/34.3273/1301.89ms, Mac 2531.33/61.1961/1839.82ms; whole style 67 batches, initial fixture 0 batches, incremental 4304 reused. Compared to R8 whole 3302.15/3277.51ms, observed ~60.6%/43.9% lower across different hosted runs, not physical guarantee. Active/paused >250ms gaps 0/1 both, max tick 5.7077/5.58429ms. R9 actual Windows test not yet reported; >1s whole-style investigation target remains open. Mac actual deferred PHASE 09.
- User asks whether faster response is possible. Proposed next architecture (not yet approved or implemented): separate lightweight whole-document line geometry from costly raster generation, pre-render shared current viewport plus forward/reverse lookahead and publish coherently to both surfaces only when new geometry and required raster region ready; generation-tagged bounded worker cache for other pages, prioritize seeks, cancellation/latest-wins, no blank or mixed-revision display. Preserve anchor, reverse, scrolling, accurate timeline/end, decorated/multicolor text, cache bounds; never move heavy rendering into GUI/render callback, retain old complete layout until safe switch and fallback if missing. Stage timings and test true first-visible new frame, full geometry readiness, cache completion separately, including rapid restyles, reverse/seek beyond cache, output reopen, memory, 60Hz cadence. Geometry-only restyles (paragraph/blank height) can reuse existing raster when font/wrap unchanged; color-only paths may reuse exact alpha masks when safe, fallback for complex colors. Candidate targets visible response 100–200ms typical, full update under 1s on 100k sample, not guaranteed or relaxed acceptance. More threads alone not preferred because CPU/render contention. Major cache/snapshot contract change requires user approval before implementation. R9 remains last verified package, existing main unchanged. PHASE 04 remains active.
