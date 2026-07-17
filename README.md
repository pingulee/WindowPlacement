# WindowPlacement

지정한 Windows 프로그램의 마지막 일반/최대화 창 위치를 저장하고 다음 실행 때 복원하는
경량 C++17 Win32 유틸리티입니다. .NET이나 외부 런타임을 사용하지 않습니다.

## 빌드

Visual Studio 2022의 **x64 Native Tools Command Prompt**에서 다음을 실행합니다.

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
```

`build\Release\WindowPlacement.exe` 옆에 `config.ini`를 복사한 후 실행합니다.
`state.ini`와 (활성화한 경우) `log.txt`는 실행 파일 폴더에 자동 생성됩니다.

## 설정

```ini
[General]
RestoreDelay=1200
RestoreRetryDelay=1200
SaveDelay=300
PollingInterval=1000
EnableLogging=1

[LeagueAkari]
Enabled=1
ProcessName=LeagueAkari
WindowTitle=League Akari
```

- `ProcessName`: `.exe` 확장자는 생략할 수 있으며 대소문자를 구분하지 않습니다.
- `WindowTitle`: 선택 항목입니다. 지정하면 창 제목에 해당 문자열이 포함되어야 합니다.
- `RestoreDelay`: 앱 자체의 초기 위치 설정이 끝나기를 기다릴 시간(ms)입니다.
- `RestoreRetryDelay`: 즉시 복원 후 앱 초기화가 끝났을 때 위치와 크기를 재적용할 시간(ms)입니다. `0`이면 재적용하지 않습니다.
- `SaveDelay`: 연속 이동/크기 변경을 하나로 합치는 시간(ms)입니다.
- `PollingInterval`: 이벤트 누락을 보완하는 창 검색 간격이며 최솟값은 250ms입니다.

최소화 상태는 저장하지 않습니다. 저장했던 모니터가 사라졌다면 창 크기를 작업 영역에 맞춘 뒤
기본 모니터 중앙으로 복원합니다. 하나의 설정 섹션은 하나의 마지막 위치를 보관하므로 같은
프로그램의 여러 창에 서로 다른 위치가 필요하면 제목 필터가 다른 섹션을 사용하십시오.

## 시작 프로그램

현재 사용자(HKCU)의 시작 프로그램에 등록하거나 해제할 수 있습니다.

```powershell
.\WindowPlacement.exe --install-startup
.\WindowPlacement.exe --remove-startup
```

관리자 권한으로 실행된 다른 프로세스의 창을 제어하려면 WindowPlacement도 관리자 권한으로
실행해야 합니다. 시작 프로그램 등록은 기본적으로 일반 사용자 권한으로 실행됩니다.
