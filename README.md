# Still Here

Still Here는 숲속 호숫가 오두막에서 날씨와 시간의 변화를 경험하는 Unreal Engine 프로젝트입니다. 이 저장소는 포트폴리오용 코드와 프로젝트 설정의 일부를 공개합니다. C++ 구현은 [Source/StillHere](Source/StillHere)에서 볼 수 있습니다.

## 프로젝트 열기

- Windows에서 Unreal Engine 5.8과 Visual Studio의 C++ 게임 개발 도구가 필요합니다. Visual Studio 설치 관리자에서 [.vsconfig](.vsconfig)를 가져올 수 있습니다.
- [StillHere.uproject](StillHere.uproject)에서 Visual Studio 프로젝트 파일을 생성한 뒤 `StillHereEditor` 타깃을 사용합니다.
- 이 체크아웃은 코드 열람과 편집을 위한 스냅샷입니다. 원래 플레이 환경을 재현하려면 게임 맵, 원본 프로젝트의 엔진 설정, 맵과 코드가 참조하는 에셋이 필요합니다. 플레이와 패키징에는 전체 프로젝트가 필요합니다.
- 전체 프로젝트를 복원한 경우 에디터 시작 맵은 `/Game/StillHere/Maps/SH_LakesideCabin`, 게임 시작 맵은 `/Game/StillHere/Maps/SH_MainMenu`입니다.

## 에셋과 라이선스

Fab 에셋은 각 [Fab](https://www.fab.com/) 상품 페이지의 라이선스에 따라 확보해야 합니다. 현재 참조 경로는 `/Game/Fab/…`이며, 프로젝트에서 사용하는 주요 서드파티 자료는 [ThirdPartyNotices.txt](Content/StillHere/Legal/ThirdPartyNotices.txt)에 기록되어 있습니다.

저장소에 포함된 Nanum Gothic 글꼴은 [SIL Open Font License 1.1](Content/StillHere/UI/Phone/Fonts/NanumGothic_License.txt)을 따릅니다.
