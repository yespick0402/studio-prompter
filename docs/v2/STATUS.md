# 개발 진행 현황 / 이어서 작업하기
기준일: 2026-12-11 KST
현재 단계: PHASE 03 — 핵심 엔진 제작 (A 완료 / B: 비동기·압축 캐시·계측 구현 및 CI 검증)
프로젝트: Studio Prompter PRO 2.0 (가칭)
개발 브랜치: v2-development
기존 기준: main 65b6b95e92f4c5094dcdb32f22959ffa83f81365 (v1.2.7, Electron)
정식 2.0 배포: 없음
신규 C++/Qt: native/ 첫 엔진 소스, Windows x64 / Mac ARM64 빌드 및 코어 자동검사 PASS; 패키지 미제공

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
| 03 핵심 엔진 | 진행 중 | PHASE03_ENGINE_PLAN.md, native/ 및 전용 CI; 03A 양 OS 빌드·코어 테스트 PASS; 03B 비동기/캐시/가감속/계측 소스 작성, 새 CI 결과 대기 |
| 04 엔진 실검증 | 미착수 | 실제 결함 원인/성능 미측정 |
| 05 편집 | 미착수 | |
| 06 송출 | 미착수 | |
| 07 부가 기능 | 미착수 | |
| 08 통합·피드백 | 미착수 | |
| 09 안정성 | 미착수 | |
| 10 정식 배포 | 미착수 | |

## 다음 작업 (순서)
1. PHASE 03B 신규 CI 결과와 10만 자 시험 지표 확인 및 실패 수정. 실제 프레임/GUI 검증은 패키징 후.
2. 엔진 테스트 앱 패키징 및 Qt/제3자 라이선스 조건 확인 후 사용자 검사 가능한 산출물 제공. PHASE 03 통과 조건 확인 후 PHASE 04 실사용 검증.
3. 실제 사용자 UI/엔진 검증 결과를 기록하고 다음 단계 진행. 기존 main 유지.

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
