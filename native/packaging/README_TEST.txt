Studio Prompter PRO 2.0 — ENGINE LAB v0.4.6 (PHASE 04 R6)
핵심 엔진 시험 전용. 실제 방송 및 업무 대본 사용 금지. 정식 배포 아님.
Windows x64: ZIP 전체를 풀고 PrompterEngineLab.exe 실행. DLL과 platforms 폴더를 분리하지 마십시오. Qt/개발 환경 설치 불필요. Microsoft Visual C++ v14 x64 런타임이 없는 PC는 Microsoft 공식 재배포 패키지 설치 필요: https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist
macOS: Apple Silicon, macOS 14.4 이상. ZIP 전체를 풀고 PrompterEngineLab.app 실행. ad-hoc 서명(Developer ID/공증 없음). Gatekeeper 경고가 발생할 수 있으며 시스템 보안 기능 전체 해제 금지.
기존 앱 변경 없음. 시험 앱은 대본 저장·복구·프리셋·완전한 UI 미구현.
MANIFEST.json은 파일별 SHA-256 및 상대 심볼릭 링크 기록. ZIP SHA-256 별도 제공.
Qt 6.12.1 동적 링크. Qt/제3자 고지와 소스 안내는 QT_NOTICES 및 THIRD_PARTY_NOTICES.txt 참조.

진단 정보 복사 버튼으로 성능 지표를 복사할 수 있습니다. 실제 방송 대신 제공된 시험 대본으로만 검사하십시오.

Backspace 처음, 정지 중 프리뷰 드래그/휠 및 편집 위치 동기화, 줄 이동 설정. UI는 시험용이며 최종 디자인 아님.

Ctrl+왼쪽: 보호된 감속/역재생(-100~100), 키 해제 후에도 역재생 지속, 오른쪽으로 0 정지 후 양수 전환. 재생 중 편집창 중앙 따라가기(커서/선택 보존), 정지 중 프리뷰 이동 시 편집창 중앙 정렬. 문서 시작/끝 스크롤 한계에서는 중앙 정렬 제한.

R3: 정확한 ARGB 색상 복원이 가능한 내부 알파 인덱스 압축; 다색 충돌 시 원본 32비트 방식으로 자동 전환. 대본 파일 형식 변경 없음.

R4: 재생 중 편집창 따라가기 체크 ON/OFF. 기본 ON(실행마다). OFF는 편집창 자동 스크롤만 중단하며 송출/재생/정지 중 동기화에 영향 없음. ON 재개 시 현재 읽는 줄 중앙으로 복귀. 진단에 상태 포함.

R5: 전체 빈 줄 설정만 유지(새 Enter 빈 줄에도 적용), 개별 빈 줄은 줄바꿈을 선택한 뒤 행간 조절. Space 역재생 일시정지/재개 시 음수 유지; 앱 전환 시 재생 유지. Backspace 및 시작 도달/긴 지연 안전 정지 유지. 좌우·상하 반전 독립, 송출창만 적용.

R6: 커서/선택 서식 표시, 혼합 선택 첫 글자 기준 안내, 기울임/밑줄/취소선, 글자 음영/음영 없음, 프롬프터 배경색, 하단 재생바 트랙 클릭 이동. 파일 저장/색상 즐겨찾기/최종 UI 미구현.
