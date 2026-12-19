# 모듈과 실행 구성

`KnotEngine.sln`은 다음 세 타깃을 포함한다.

| 타깃 | 산출물 | 책임 |
|---|---|---|
| Engine | Engine.dll | World·Component·Scene·Proxy·SceneRenderer, RHI 계약, 객체와 리플렉션 |
| Renderer | Renderer.dll | FRenderSystem과 Render Thread 관리, D3D11 구현과 ImGui D3D11 백엔드 |
| Editor | Editor.exe | 창과 편집 UI를 연결하고 `UEditorEngine`을 실행 |

Renderer는 Engine에 정의된 RHI 계약을 구현한다. Editor는 Engine과 Renderer를 링크한다. Engine은 Renderer나 ImGui를 링크하지 않는다.

`ALL_BUILD`, `ZERO_CHECK`는 CMake 보조 프로젝트이며 엔진 모듈이 아니다. 기본 시작 프로젝트는 Editor다. Client와 Server 실행 파일은 아직 추가하지 않는다.

## 초기화와 종료

DLL은 Windows 로더가 로드하며 `DllMain`에서는 엔진을 초기화하지 않는다. Editor의 `Launch()`가 기존 실행 순서를 연결한다.

1. 로그와 FEngineLoop를 초기화하고 Application의 창과 입력 수집기를 준비한다.
2. EngineLoop가 Engine 타입을, Launch가 Editor 타입을 같은 Reflection Registry에 등록한다.
3. Launch가 FRenderSystem을 시작하고 UEditorEngine을 생성한다.
4. EditorEngine은 Startup에서 Application과 RenderSystem을 전달받아 FImGuiSystem을 초기화하고 Editor WorldContext를 생성한다.
5. EngineLoop가 메시지 수집 → ProcessInput → Tick을 반복한다.
6. EditorEngine이 UI를 종료하고 World를 정리한다. Launch는 Editor 객체를 파괴한 뒤 RenderSystem과 EngineLoop를 차례로 종료한다.

FImGuiSystem은 생성자에서 `FWindowsApplication&`를 비소유 참조로 받는다. Startup에서 일반 메시지 콜백을 ImGui Win32 handler에 연결하고 Shutdown에서 해제한다. Launch와 EditorEngine에는 ImGui 메시지를 중계하는 함수가 없다. Application은 Editor 객체보다 오래 살아야 한다.

## 렌더링 실행 경계

Scene·SceneView·SceneRenderer는 `Engine/Render/Scene/`, PrimitiveSceneProxy는 `Engine/Render/Proxy/`에 위치한다.

EditorEngine은 Game Thread에서 Scene과 ViewFamily를 수집하고 `FRenderSystem::Render()`를 통해 Render Thread에 프레임을 비동기로 제출한다.

창 크기 변경과 World 파괴 전 `Flush(Scene)`도 Render Thread의 작업 완료를 기다린다. 스레드별 책임과 GPU 자원 수명은 [Rendering-Architecture.md](Rendering-Architecture.md)를 따른다.

## 데이터와 PCH

브랜딩 이미지, 폰트와 라이선스는 Windows `RCDATA`로 Editor.exe에 포함한다. Shader는 `Content/Engine/Shader/`에서 읽고 로그와 ImGui 설정은 `FPaths::RootDir()` 기준 `Saved/`에 저장한다.

EnginePCH.h, RendererPCH.h, EditorPCH.h는 각 타깃의 PRIVATE PCH다. PCH 산출물은 타깃 사이에서 공유하지 않는다. DLL 경계를 통과하는 Engine과 Renderer 선언에 각각 `ENGINE_API`, `RENDERER_API`를 붙인다.

리플렉션 코드는 Engine과 Editor에 대해 별도로 생성한다. Editor 생성기는 Engine 타입 선언을 참조해 검증하며 Editor 소유 타입만 출력한다. 생성 파일은 `Intermediate/Reflection/<Module>/<Configuration>/` 아래에서 원본 헤더의 폴더 구조를 유지하고, 모듈별 `Registration.gen.cpp`가 등록 순서를 연결한다.

## 빌드 결과

`GenerateProjects.bat`으로 솔루션을 생성하고 `BuildEngine.bat`으로 빌드한다. 실행 파일과 DLL은 `KnotEngine/Bin/x64/<Configuration>`에, import library는 `KnotEngine/Intermediate/Lib/x64/<Configuration>`에 생성된다.
