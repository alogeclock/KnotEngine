# Knot Engine

[한국어](#한국어)

KnotEngine is a Windows x64 3D engine and level editor built with C++20, Direct3D 11, and Dear ImGui.

## Features

- **World editing** — World, Level, and Node hierarchies with components and parent-child transforms. Save and load maps as `.kmap` files. Open a version 1 map to have its positions converted from centimeters to meters.
- **Level editor** — Hierarchy, reflection-based Inspector, and Content panels. Edit nodes and component properties with Undo/Redo, and move, rotate, or scale nodes with the transform gizmo. Use up to four perspective or orthographic viewports with single and box selection.
- **Rendering** — A dedicated render thread with up to two frames in flight. The D3D11 renderer supports static mesh rendering with unlit materials, frustum culling, screen-size-based LOD selection, and automatic instancing for compatible opaque draws. It also supports shader hot reload and a per-frame render graph. The scene BVH supports asynchronous viewport picking.
- **Asset pipeline** — Import GLB files in the background from the Content panel. The importer writes static mesh, material, and supported base-color texture assets as `.kasset` files, with optional static mesh LOD generation. The Asset Registry resolves references by persistent asset ID.
- **Reflection and diagnostics** — The build generates C++ type, property, and function metadata for Engine and Editor. The editor provides a log console and CPU and GPU profiling views.

## Getting started

Install Visual Studio 2022 with the v143 C++ build tools and a Windows SDK. The repository includes Python, and the project generator prepares CMake, vcpkg, and the package dependencies.

Run these commands in Command Prompt from the repository root after cloning.

```bat
GenerateProjects.bat
BuildEngine.bat
```

`GenerateProjects.bat` generates `KnotEngine/Build/VS2022-x64/KnotEngine.sln` and opens Visual Studio. Use `--no-open` to generate without opening Visual Studio. Both batch scripts accept `--no-pause` for unattended runs.

`BuildEngine.bat` defaults to Development. Pass `Debug`, `Development`, `Shipping`, or `All` to choose a build configuration or build all three. Start the **Editor** project in Visual Studio or run `KnotEngine/Bin/x64/<Configuration>/Editor.exe`. The build copies runtime `Content` next to the executable. Logs are written to the debugger Output window and to `Saved/Logs/KnotEngine.log` relative to the executable.

## Engine conventions

KnotEngine uses a left-handed coordinate system with **+X Forward**, **+Y Right**, and **+Z Up**. World distances are in **meters** and angles are in **degrees**. D3D uses Reversed-Z with near depth 1 and far depth 0. The default depth format is `D32_FLOAT`, with a clear value of 0 and a `GreaterEqual` comparison.

`Engine.dll` owns the world, object and reflection systems, and rendering interfaces. `Renderer.dll` implements those rendering interfaces using D3D11. `Editor.exe` provides the editor UI and starts the engine.

See the [development conventions](Docs/Conventions.md), [module architecture](Docs/Modules.md), [rendering architecture](Docs/Rendering-Architecture.md), and [asset pipeline](Docs/Asset-Pipeline-Architecture.md). The [world execution roadmap](Docs/World-Architecture-Roadmap.md) describes planned changes to Tick scheduling. Direct3D 12 is a long-term backend goal.

## License

Knot Engine is released under the [MIT License](LICENSE).

---

## 한국어

KnotEngine은 C++20, Direct3D 11, Dear ImGui로 개발하는 Windows x64용 3D 엔진 및 레벨 에디터입니다.

### 기능

- **월드 편집** — World·Level·Node 계층, 컴포넌트, 부모·자식 트랜스폼을 지원합니다. 맵은 `.kmap`으로 저장하고 불러옵니다. 버전 1 맵을 불러올 때는 위치를 센티미터에서 미터로 변환합니다.
- **레벨 에디터** — Hierarchy, 리플렉션 기반 Inspector, Content 패널을 제공합니다. 노드와 컴포넌트 프로퍼티 편집을 실행 취소하거나 다시 실행할 수 있고, 트랜스폼 기즈모로 노드를 이동·회전·스케일할 수 있습니다. 원근·직교 뷰포트를 최대 4개까지 배치해 단일 선택과 박스 선택을 사용할 수 있습니다.
- **렌더링** — 전용 Render Thread를 사용하며, 제출 후 완료되지 않은 프레임 수를 최대 2개로 제한합니다. D3D11 렌더러는 Unlit 머티리얼을 사용하는 스태틱 메시 렌더링, 프러스텀 컬링, 화면 크기 기반 LOD 선택, 호환되는 불투명 드로우의 자동 인스턴싱을 지원합니다. 셰이더 핫 리로드와 프레임 단위 Render Graph를 제공하며, Scene BVH는 비동기 뷰포트 피킹에 사용됩니다.
- **에셋 파이프라인** — Content 패널에서 GLB를 백그라운드로 임포트합니다. 스태틱 메시, 머티리얼, 지원하는 베이스 컬러 텍스처를 `.kasset`으로 저장하고, 임포트 옵션으로 스태틱 메시 LOD를 생성할 수 있습니다. Asset Registry는 영속 에셋 ID로 참조를 해석합니다.
- **리플렉션과 진단** — 빌드 시 Engine과 Editor의 C++ 타입·프로퍼티·함수 메타데이터를 생성합니다. 에디터에서 로그 콘솔과 CPU·GPU 프로파일링 정보를 확인할 수 있습니다.

### 시작하기

Visual Studio 2022의 v143 C++ 빌드 도구와 Windows SDK를 설치합니다. Python은 저장소에 포함되어 있으며, 프로젝트 생성 스크립트가 CMake, vcpkg 및 패키지 의존성을 준비합니다.

저장소를 클론한 뒤 명령 프롬프트에서 저장소 루트로 이동해 다음 명령을 실행합니다.

```bat
GenerateProjects.bat
BuildEngine.bat
```

`GenerateProjects.bat`은 `KnotEngine/Build/VS2022-x64/KnotEngine.sln`을 생성하고 Visual Studio를 엽니다. 솔루션만 생성하려면 `--no-open`을 사용합니다. 두 배치 스크립트 모두 무인 실행 시 `--no-pause`를 사용할 수 있습니다.

`BuildEngine.bat`의 기본 구성은 Development입니다. `Debug`, `Development`, `Shipping`으로 구성을 선택하거나 `All`로 세 구성을 모두 빌드할 수 있습니다. Visual Studio에서 **Editor** 프로젝트를 시작하거나 `KnotEngine/Bin/x64/<Configuration>/Editor.exe`를 실행합니다. 빌드 시 런타임 `Content`가 실행 파일 옆에 복사됩니다. 로그는 디버거 출력 창과 실행 파일 기준 `Saved/Logs/KnotEngine.log`에 기록됩니다.

### 엔진 규약

왼손 좌표계를 사용하며 **+X는 Forward**, **+Y는 Right**, **+Z는 Up**입니다. 월드 거리는 **미터(m)**, 회전 각도는 **도(degree)** 단위입니다. D3D는 Near 1, Far 0인 Reversed-Z를 사용합니다. 기본 깊이 포맷은 `D32_FLOAT`, 초기화 값은 0, 비교 함수는 `GreaterEqual`입니다.

`Engine.dll`은 월드, 객체 및 리플렉션 시스템, 렌더링 인터페이스를 정의합니다. `Renderer.dll`은 해당 인터페이스를 D3D11로 구현하고, `Editor.exe`는 편집 UI를 제공하고 엔진을 시작합니다.

자세한 내용은 [개발 규약](Docs/Conventions.md), [모듈 구성](Docs/Modules.md), [렌더링 아키텍처](Docs/Rendering-Architecture.md), [에셋 파이프라인](Docs/Asset-Pipeline-Architecture.md)을 참고하세요. Tick 스케줄링의 향후 변경은 [월드 실행 로드맵](Docs/World-Architecture-Roadmap.md)에 정리되어 있습니다. Direct3D 12 백엔드 전환은 장기 목표입니다.

### 라이선스

Knot Engine은 [MIT 라이선스](LICENSE)로 배포됩니다.
