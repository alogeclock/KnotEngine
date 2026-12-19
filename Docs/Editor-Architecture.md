# Knot Engine Editor Architecture

## 문서 목적

이 문서는 Knot Engine Editor의 책임, 주요 객체의 소유 관계, 프레임 실행 순서와 Engine 계층 사이의 경계를 정의한다.

구체적인 UI 배치, 위젯 구현, 지원 명령과 조정 가능한 수치는 문서 계약으로 고정하지 않는다. 이러한 세부 사항은 구현에서 관리하고, 이 문서에는 기능이 확장되어도 유지해야 할 큰 흐름만 기록한다.

## 설계 원칙

- Editor는 Engine의 World, Reflection, Rendering과 Profiling 기능을 사용하는 상위 계층이다.
- Engine은 Editor의 Panel, Selection과 ImGui 타입을 참조하지 않는다.
- `UEditorEngine`은 Editor World와 프레임 실행을 조율하고, `FImGuiSystem`은 Editor UI를 조율한다.
- Panel은 구체 클래스로 두며 실제 공통 계약이 생기기 전에는 범용 Panel 기반 클래스나 등록 시스템을 만들지 않는다.
- Panel 사이의 상태 공유는 명시적인 상태 객체 또는 상위 조율자를 통한다.
- 일반 UI 입력은 ImGui가 처리하고, Viewport처럼 Engine 입력이 필요한 영역만 `FInputRouter`에 등록한다.
- World는 Viewport 수와 관계없이 WorldContext마다 한 번 Tick한다.
- Viewport는 자신의 offscreen Render Target에 World를 렌더링하고 ImGui가 그 결과를 합성한다.
- Inspector는 Reflection API로 값을 변경하고 `PostEditProperty()`로 변경 사실을 알린다.
- 기본 Dock layout은 초기 상태만 제공하며 이후에는 사용자가 저장한 ImGui layout을 따른다.

## 전체 구조

```text
Launch()
├─ FEngineLoop → FWindowsApplication
├─ FRenderSystem → FRenderThread, FRenderer, 렌더 백엔드
└─ UEditorEngine (Application과 RenderSystem을 비소유 참조)
   ├─ UEngine의 WorldContexts → Editor World와 Asset 미리보기 World
   ├─ UEngine의 FAssetManager → FAssetRegistry
   ├─ FAssetImportManager → Import Worker
   ├─ FInputRouter, FEditorSelection, FEditorTransaction
   ├─ 등록된 FEditorViewportClient 목록 (비소유)
   └─ FImGuiSystem
      ├─ Hierarchy / Inspector / Viewport
      ├─ Console / Profile / Content
      └─ Static Mesh / Material Editor
```

## 디렉터리와 책임

```text
KnotEngine/Source/Editor/
├─ Runtime/       Editor 시작, 종료와 프레임 조율
├─ Asset/         GLB Import 요청 처리와 Mesh 최적화·LOD 생성
├─ Input/         Editor 입력 대상과 소유권 라우팅
├─ Editor/        DockSpace, Asset Editor와 UI 구성
│  ├─ AssetEditor/ Static Mesh와 Material 미리보기
│  ├─ Panel/      독립 Editor 창
│  ├─ Widget/     Viewport와 Overlay 등 재사용하는 UI 조각
│  ├─ Toolbar/    공유 Toolbar
│  ├─ Context/   공유 Selection과 Undo/Redo 편집 기록
│  └─ Setting/    Editor 설정 데이터
└─ Viewport/      Viewport surface, Camera와 ViewportClient
```

| 계층 | 책임 | 포함하지 않는 것 |
|---|---|---|
| `UEditorEngine` | World, UI와 ViewportClient 실행 조율 및 렌더 프레임 제출 | Panel별 위젯 구현 |
| `FImGuiSystem` | ImGui 수명, DockSpace, Panel 소유와 UI 프레임 구성 | World 렌더 패스 구현 |
| Panel | 한 Editor 창의 상태와 표시 | 다른 Panel의 수명 관리 |
| `FEditorSelection` | Panel이 공유하는 현재 선택 | 선택 객체의 소유권 |
| `FEditorTransaction` | 편집 기록, Undo/Redo와 분리된 객체의 수명 관리 | World 전체 저장·재로드 |
| `FInputRouter` | Viewport 등 Engine 입력 대상 선택 | ImGui 위젯 처리, Win32 입력 수집 |
| `FViewportWidget` | Viewport surface 표시와 이미지 영역의 입력 등록 | Camera와 World 선택 정책 |
| `FViewport` | offscreen 출력 surface와 크기 | Camera와 World 선택 정책 |
| `FEditorViewportClient` | Camera 입력, View와 ViewFamily 구성 | Panel layout과 ImGui 렌더링 |

Level Editor의 1~4분할은 `FViewportWidget` 하나가 여러 화면을 소유하는 방식이 아니다. `FViewportPanel`이 네 개의 `FViewportWidget + FLevelEditorViewportClient` Slot을 고정 소유하고 `FLevelViewportLayout`이 배치와 Splitter 비율을 관리한다. 각 Slot은 독립된 offscreen target과 입력 사각형을 가지며 World는 기존 원칙대로 한 번 Tick한다.

## 소유권과 수명

`Launch()`가 소유한 `FRenderSystem`은 `UEditorEngine`보다 먼저 시작하고 Editor 객체가 파괴된 뒤 종료한다. `UEditorEngine`은 `FRenderSystem`을 참조하고 입력 라우터, 선택 상태, 편집 기록, Import Manager와 ImGui System을 소유한다.

`FImGuiSystem`은 공유 Viewport Toolbar와 concrete Panel을 소유한다. Level Viewport Panel과 Asset Editor는 각각 `FViewportWidget`과 concrete ViewportClient를 소유하며, `UEditorEngine`은 등록된 ViewportClient를 non-owning 목록으로 순회한다. Selection은 `UEditorEngine`이 소유하고 Panel과 Level ViewportClient가 공유한다.

Level Viewport Panel은 네 Client를 한 번 등록하고 보이는 Slot만 Render Target과 입력 target을 유지한다. 숨은 Slot도 Client와 Camera 상태는 Panel 수명 동안 유지하므로 다시 표시할 때 이전 편집 상태를 이어간다. 각 Pane은 공유 Toolbar 자원을 자기 Client 상태와 연결해 사용하며 Active Pane 하나만 논리적 Focus와 Viewport Overlay를 가진다.

`Launch()`가 Editor Engine을 `GEngine`에 등록한 뒤 `UEditorEngine::Startup()`을 호출한다. Startup은 `UEngine`의 Asset Manager를 초기화하고 Render System 참조를 보관한다. 설정을 읽고 Import Manager와 ImGui System을 차례로 시작한 뒤 Editor WorldContext를 생성한다. Editor 전용 UI는 `GetEditor()`로 필요한 서비스를 조회한다. 접근 시점과 스레드 제한은 [Conventions.md](Conventions.md#editor-access)를 따른다.

종료 시 UI에서 ViewportClient 등록을 해제하고 Asset 미리보기 World를 정리한다. 이어서 Import Worker를 종료하고 Input Router를 초기화한다. Editor World를 비운 뒤 `Flush(Scene)`으로 Render Thread 작업 완료를 기다리고 WorldContext와 Asset 리소스를 정리한다.

```text
FImGuiSystem
├─ 공유 Viewport Toolbar
└─ Viewport Panel / Asset Editor
        ├─ FViewportWidget
        └─ ViewportClient 실제 소유
                ↓ register / unregister
UEditorEngine
        └─ ViewportClient non-owning 순회
```

Selection도 객체 수명을 연장하지 않는다. 선택된 객체나 World가 사라지기 전에 선택 상태를 해제해야 한다.

Application은 EditorEngine과 ImGui System보다 오래 살아야 한다. 종료할 때는 외부 callback과 입력 참조를 먼저 끊고 UI 및 렌더링 자원을 해제한다.

## 프레임 실행 순서

**Game Thread(GT)**

1. `ProcessInput()`이 `FInputSnapshot`을 `FInputRouter`에 전달한다.
2. `Tick()`이 `ProcessAssetImports()`로 완료된 Import 결과를 반영한다.
3. ImGui 프레임을 시작하고 DockSpace와 Panel을 구성한다. Viewport는 현재 이미지 영역을 입력 대상으로 등록한다.
4. `FInputRouter::RouteInput()`이 현재 프레임의 입력을 전달한다.
5. WorldContext마다 World를 한 번 Tick한 뒤 등록된 ViewportClient를 Tick한다.
6. `FImGuiSystem::EndFrame()`이 ImGui Draw Data의 복사본(`FImGuiDrawDataCopy`)을 만든다.
7. `UEditorEngine::Render()`가 Scene 목록, 유효한 ViewFamily와 Draw Data 복사본을 `FRenderSystem::Render()`에 넘겨 비동기로 제출한다.

**Render Thread(RT)**

RT는 Asset 리소스와 Scene 명령을 적용하고 Ray Query를 처리한다. 출력 Viewport가 유효하면 ViewFamily마다 offscreen Render Target에 렌더링한다. 표시할 ImGui Draw Data가 있으면 복사본을 Back Buffer에 합성하고, 마지막에 Present한다. GT와 RT 사이의 대기 조건은 [모듈의 렌더링 실행 경계](Modules.md#렌더링-실행-경계)를 따른다.

## DockSpace와 Panel

`FImGuiSystem`은 ImGui context와 backend의 수명, root DockSpace, Main MenuBar와 Panel의 Draw 호출을 관리한다.

각 Panel은 하나의 Editor 기능에 집중한다.

| Panel | 역할 |
|---|---|
| Hierarchy | 현재 World의 Level과 Node 구조 표시 및 선택 |
| Inspector | 선택 객체와 Component의 Reflection 프로퍼티 표시 및 편집 |
| Viewport | Scene 출력 표시, Camera 제어와 Engine 입력 대상 등록 |
| Console | Engine 로그 표시와 Console 명령 입력 |
| Profile | 스레드별 CPU Profile, GPU 통계와 Scene Query 통계 표시 |
| Content | 폴더와 Asset 탐색, GLB Import 요청과 Asset Editor 열기 |

기본 Dock layout에서 오른쪽 영역은 Inspector가 사용하고, 아래쪽 영역은 Content, Console과 Profile이 같은 Dock node를 공유한다. Content를 첫 탭이자 기본 활성 탭으로 사용한다.

Panel visibility와 Dock layout은 UI 상태다. World와 객체 데이터의 저장 형식과 섞지 않는다.

`FAssetRegistry`는 Content 파일의 경로와 종류를 인덱싱하며 UObject나 GPU 리소스를 생성하지 않는다. `FAssetManager`는 요청된 Asset의 로드와 UObject 수명을 담당하고, Content Panel은 Registry의 스냅샷을 표시한다.

### GLB Import와 다시 가져오기

1. Content Panel에서 원본 `.glb`의 `Import`를 선택한다. 메시 병합, 균일 스케일과 LOD별 삼각형 비율을 설정하면 `FAssetImportManager::EnqueueGLB()`가 요청을 큐에 넣는다.
2. Import Worker가 `FAssetImporter::ImportGLB()`를 실행해 Static Mesh, Material과 Texture를 `.kasset` 파일로 저장한다. Material의 텍스처 연결은 Base Color를 지원한다.
3. GT의 `UEditorEngine::ProcessAssetImports()`가 완료 결과를 수집하고 Asset Registry를 다시 스캔한다. 성공한 결과 중 이미 로드한 Static Mesh는 `ReloadStaticMesh()`로 갱신하고, 이를 사용하는 등록된 Component에 Mesh·Material 변경 명령을 기록한다.

같은 원본에 `Import`를 다시 실행할 수 있다. 출력 경로에 현재 버전의 유효한 `.kasset` 헤더가 있으면 기존 Asset ID를 재사용한다. 이때 메모리에서 자동으로 다시 로드하는 대상은 Static Mesh다. 이미 로드한 Material과 Texture는 이 경로에서 자동으로 다시 로드하지 않는다. 별도의 `Reimport` 명령은 없다.

## Selection과 Inspector

Hierarchy가 선택 상태를 변경하면 Inspector는 같은 `FEditorSelection`을 읽는다. Hierarchy의 Add Node 메뉴는 `Empty`와 `EditorSpawnable` Component를 카테고리별로 표시한다. 생성한 Node는 Persistent Level에 추가되고 선택되며, Component 항목을 선택한 경우 기본 Transform과 해당 Component를 함께 가진다. Panel끼리 직접 호출하거나 서로를 소유하지 않는다.

Inspector의 Add Component 메뉴는 `FReflectionRegistry`가 등록 시점에 정렬한 `EditorSpawnable` 클래스 목록을 참조하고 `UComponent` 상속 관계를 검사한다. 메뉴 그룹과 이름은 `UCLASS`의 `Category`, `DisplayName` 메타데이터를 사용한다. Panel은 구체 Component 클래스를 직접 생성하지 않고 선택한 `UClass`를 `UNode::AddComponent()`에 전달한다.

Inspector의 값 변경은 다음 경로를 따른다.

```text
ImGui 편집
        ↓
FProperty를 통한 값 복사
        ↓
UObject::PostEditProperty
        ↓
Object가 파생 상태와 subsystem 변경을 예약
```

Inspector는 Engine의 public Reflection API만 사용한다. 편집 가능 여부는 Reflection metadata와 property flag로 결정하며 C++ 접근 지정자에 의존하지 않는다.

`PostEditProperty()`는 변경된 값을 바탕으로 cache나 dirty 상태를 갱신하는 통지 지점이다. Render 또는 Physics container를 순회하는 중에 위험한 구조 변경이 필요하면 각 subsystem의 안전한 시점으로 미룬다.

## Undo/Redo Transaction

`UEditorEngine`이 소유한 `FEditorTransaction`는 World 전체 스냅샷 대신 변경된 객체와 계층만 기록한다. 현재 대상은 Inspector 프로퍼티와 Component 편집, Hierarchy의 Node 생성·삭제·재부모화, Viewport의 Node 생성·복제, Transform Gizmo 조작이다. 에셋 파일 변경과 Editor 설정은 이 History의 대상이 아니다.

`Begin(Description)`으로 작업을 열고 변경 전에 필요한 상태를 기록한 다음 `End()`로 확정한다. `Description`은 작업의 설명이며 현재 UI에는 표시하지 않는다. 중첩된 Begin/End는 가장 바깥 작업 하나로 합쳐진다. 진행 중인 작업을 버릴 때는 `Cancel()`이 변경 전 상태를 적용한다.

| Record | 기록 내용 | 사용 예 |
|---|---|---|
| `FObjectTransactionRecord` | `UObject::Serialize()`로 얻은 변경 전후 바이트 | Inspector 프로퍼티, Component 붙여넣기, Gizmo Transform |
| `FHierarchyMoveTransactionRecord` | 이동한 Node별 부모, Sibling Index, 직전 형제와 상대 Transform의 변경 전후 값 | Hierarchy 단일·다중 Drag & Drop |
| `FNodeAttachmentRecord` | Level, Node, 다시 연결할 위치와 `Added`/`Removed` | Node 생성·삭제·복제 |
| `FComponentAttachmentRecord` | Owner Node, Component, 다시 연결할 순서와 `Added`/`Removed` | Component 생성·삭제 |

`SaveObject()`는 같은 작업에서 같은 대상을 중복 기록하지 않는다. `SaveHierarchy()`는 이동할 Node들의 변경 전 상태를 저장한다. `End()`는 객체와 계층의 변경 후 상태를 캡처하고 변경 전과 같은 Record를 제거한다. Record가 하나도 남지 않으면 Undo 단계도 만들지 않는다. Undo 후 새 작업을 시작할 때 기존 Redo 기록은 `RemovedTransactions`에 잠시 옮겨 두며, 새 작업이 취소되거나 변경 없이 끝나면 복원하고 실제 변경으로 확정되면 폐기한다.

생성된 Node와 Component는 연결된 상태에서 `TrackNode()` 또는 `TrackComponent()`로 기록한다. 삭제는 일반 제거 함수를 직접 호출하지 않고 `DeleteNode()` 또는 `DeleteComponent()`를 사용한다. 일반 제거와 Transaction은 같은 연결·분리 생명주기를 공유하며, Transaction은 객체의 최종 파괴만 미룬다. Hierarchy의 다중 삭제는 선택된 자손을 중복 제거한 뒤 최상위 Node만 기록한다.

Undo는 작업 안의 Record를 역순으로, Redo는 정순으로 적용한다. 프로퍼티 Record의 복원 전후에는 대상 객체의 `PreEditUndo()`와 `PostEditUndo()`를 호출한다. Component는 Tick 등록 상태를, Transform Component는 편집용 회전값에서 Quaternion 캐시와 Scene Transform을, Primitive Component는 Render 데이터를 다시 동기화한다. Node는 복원된 이름을 World의 이름 카운터에 반영한다. 계층 Record는 공개 부모 변경 API를 거쳐 상대 Transform을 복원한다.

Node 삭제·생성 취소 시에는 해당 계층을 Level의 `Nodes`·`RootNodes`와 부모의 `Children` 목록에서 빼고 Component 등록을 해제한다. 이를 **분리된 Node**라고 부른다. 장면에는 나타나지 않지만 UNode 객체와 UUID는 아직 살아 있으므로 Undo가 같은 객체를 다시 연결할 수 있다. `DetachedNodes`는 이런 객체의 포인터를 추적하며, History의 Attachment Record는 다시 연결할 정보를 보관한다. History가 C++ 객체를 소유하는 것은 아니다. 복원 시 같은 객체를 Level에 다시 붙이고 Component를 재등록한다. 분리된 Node·Component를 참조하는 기록이 모두 사라졌을 때 `GUObjectManager`를 통해 실제 파괴한다. 따라서 History에 포함된 객체를 다른 경로에서 임의로 파괴하면 안 된다.

History는 최대 128개 작업을 보관하고 한도를 넘으면 오래된 작업부터 제거한다. `NextTransactionIndex`가 Undo/Redo 경계를 나타낸다. 새 Level 생성, Level Load와 Editor 종료 시 `Reset()`을 호출해 이전 World의 객체 참조와 분리 객체를 정리한다. `.kmap` 저장·로드는 영속 World 직렬화이며 이 메모리 내 Transaction 기록과 별개다.

- Inspector는 처음 변경하기 전의 객체 상태를 저장하고 연속된 위젯 편집을 하나의 작업으로 확정한다.
- Gizmo는 드래그 시작 시 선택된 Node들의 Transform을 저장한다. 정상 종료는 `End()`, Escape·오른쪽 클릭·캡처 또는 선택 상실은 `Cancel()` 경로를 사용한다.
- Hierarchy의 단일·다중 Drag & Drop은 같은 이동 경로를 사용한다. 선택된 최상위 Node만 `ULevel::ReparentNodesAbsolute()`로 일괄 이동하고, 각 Node의 직전 형제를 기록해 형제 목록 전체를 복사하지 않고 Undo/Redo한다. 생성·삭제에는 Attachment 기록을 사용한다.
- `FImGuiSystem`은 `Ctrl+Z`와 `Ctrl+Shift+Z`를 각각 Undo·Redo에 연결한다. 복원 후 Level에서 분리된 Node는 현재 선택에서 제외하지만, 선택 상태 자체를 별도의 Transaction Record로 보관하지는 않는다.

새 편집 기능은 변경 전에 적절한 Record를 남기고 정상 확정·취소·Undo·Redo·반복 Undo/Redo를 확인해야 한다. 직렬화 대상 프로퍼티는 `SaveObject()`를 재사용할 수 있지만, 새로운 객체 관계나 외부 자원 변경은 별도의 복원 규칙이 필요하다. 현재 `Apply()`는 실패 시 부분 적용을 롤백하는 일반적인 복구 절차를 제공하지 않으므로, 부모 관계와 객체 수명 계약을 적용 전에 지켜야 한다.

## Viewport와 Rendering

Viewport Panel은 ImGui 창 안에 `FViewport`의 offscreen texture를 표시한다. `FEditorViewportClient`는 공통 Camera·View 기능만 제공하고 `GetWorld()`의 구현은 구체 ViewportClient에 맡긴다. Level ViewportClient는 `GetEditor()`에서 현재 Editor World를 조회하고 공유 Selection·Transaction Manager를 사용한다. Asset Viewport는 별도의 Preview World를 사용한다. ViewportClient는 해당 World와 Camera로 `FSceneViewFamily`를 만든다.

### Level Multi-Viewport

`FViewportPanel`은 주소가 유지되는 네 Slot을 소유한다. Slot 하나는 `FViewportWidget`, `FViewport`와 `FLevelEditorViewportClient` 한 세트이며 독립된 Camera, ViewFamily와 Render Target을 사용한다. Layout을 바꿀 때 Slot을 다시 만들지 않으므로 `UEditorEngine`과 `FInputRouter`가 보관한 non-owning Client 주소도 유효하게 유지된다.

`FLevelViewportLayout`은 1~4분할 배치, Layout별 Splitter 비율과 일시적인 Viewport 최대화 상태를 관리한다. Splitter는 사용자가 드래그할 수 있고 Layout을 전환해도 각 분할 비율을 유지한다. Layout 전환과 최대화·복원은 전환 전·후에 공통으로 표시되는 Slot Rect만 0.2초 동안 보간하며 투명도는 바꾸지 않는다. 새로 표시되는 Slot은 목표 크기로, 사라지는 Slot은 기존 크기로 뒤에 유지하여 전경 Slot이 확대될 때 가려지고 축소될 때 드러난다. 전환 시작 시 표시할 Slot의 Render Target을 최종 크기로 한 번만 조정하고 애니메이션 중에는 ImGui 표시 Rect만 변경한다. 최대화는 선택한 Slot만 전체 영역에 연결하며 원래 Layout, Camera와 분할 상태를 바꾸지 않는다.

표시 중인 각 이미지 영역은 별도의 `FInputRouter` target이다. Mouse Capture Owner, Keyboard Focus Owner와 마지막으로 클릭한 Pane을 기준으로 Active Slot을 정하고, Active Slot만 논리적으로 Focus된 target과 Overlay를 가진다. Capture 중인 입력은 포인터가 다른 Pane으로 이동해도 시작한 Client가 완료하며, Layout 변경으로 숨겨지는 Slot은 기존 Focus/Capture Lost 경로로 진행 중인 조작을 끝낸다.

보이지 않는 Slot은 입력 등록과 Render Target을 해제하지만 Client와 Camera 상태는 유지한다. 표시 중인 Slot만 ViewFamily를 만들기 때문에 View 수에 따라 Cull과 Draw 작업은 늘어나지만 Editor World의 Tick과 Scene 상태 갱신은 WorldContext마다 한 번만 수행된다. 여러 Viewport texture는 하나의 ImGui Back Buffer에 합성되어 한 번 Present된다. 현재 범위는 단일 Native Window 안의 분할 Viewport이며 여러 HWND와 Swap Chain은 포함하지 않는다.

```text
FViewportPanel
└─ FLevelViewportSlot[4] 고정 소유
   ├─ 표시 중인 Slot 1~4개 ─ FViewportWidget + Client + Render Target
   └─ 숨은 Slot ─ Client 상태 유지, Render Target 해제
                         │
                         ▼ 표시 중인 Client만 ViewFamily 생성
UEditorEngine
├─ 모든 World의 FScene 참조
├─ FSceneViewFamily 배열
└─ FImGuiDrawDataCopy
                         │
                         ▼ FRenderSystem::Render (비동기 제출)
Render Thread
├─ Asset·Scene 갱신과 Ray Query 처리
├─ ViewFamily별 FSceneRenderer 실행
│    └─ 각 Slot의 Render Target 갱신
└─ ImGui Draw Data 합성
                         │
                         ▼
             Back Buffer / Present 1회
```

`UEditorEngine`은 등록된 ViewportClient 중 유효한 Render Target을 가진 Client의 ViewFamily만 수집한다. Render Thread는 ViewFamily마다 `FSceneRenderer`를 실행한 뒤 모든 Viewport texture를 참조하는 ImGui Draw Data를 Back Buffer에 합성한다. `FSceneRenderer`는 Panel이나 ViewportClient를 순회하지 않고 완성된 ViewFamily와 Scene data만 사용한다. Render Pass와 GPU 자원의 세부 계약은 [Rendering-Architecture.md](Rendering-Architecture.md)를 따른다.

Viewport 입력은 실제 Scene 이미지 영역만 대상으로 한다. Camera와 기즈모 입력의 소유권 및 ImGui capture와의 관계는 [Input-Architecture.md](Input-Architecture.md)를 따른다.

### 비동기 단일 선택과 GT 박스 선택

단일 클릭은 입력 시점 카메라로 Ray를 생성하고 Ray와 View를 해당 World의 Scene 제출에 포함한다. RT는 Scene BVH로 후보를 찾고 렌더링과 같은 `SelectLOD()`에 요청 View를 전달하여 선택한 LOD의 삼각형을 검사한다. 우클릭 표면 배치도 같은 LOD 기준을 사용한다. GT의 ViewportClient Tick은 완료 여부만 확인하고 Primitive ID를 UWorld의 Component 등록 매핑으로 해석한 뒤 Replace / Shift Add / Ctrl Toggle을 적용한다. GT에서 Scene 트리를 읽거나 RT 완료를 동기 대기하지 않는다.

같은 Client의 연속 클릭은 발행 순서대로 적용한다. 자신의 결과를 적용하면서 뒤따르는 유효한 요청은 유지하지만, Hierarchy·다른 Viewport·박스 선택 등 외부 선택 동작으로 Selection의 Generation이 바뀌면 이전 요청은 폐기한다. World UUID가 다르거나 Hit Component가 등록 해제된 경우에도 결과를 버린다. Escape·Gizmo 조작 시작은 해당 Client의 대기 요청을 취소한다. 키보드 포커스 상실은 카메라·Gizmo 조작만 중단하며, 클릭을 놓아 이미 제출한 선택·배치 요청은 유지한다. ImGui의 일시적인 키보드 점유로 마우스 클릭 결과까지 취소하지 않는다. 요청과 결과에는 Client나 UObject 주소를 캡처하지 않는다.

박스 선택은 기존처럼 GT에서 Node의 World 원점을 화면에 투영해 사각형 안에 있는지 검사한다. Scene BVH의 Frustum Query로 박스 선택 정책을 바꾸지 않는다. 우클릭 Context Menu의 표면 배치 위치도 RT의 비동기 Ray 검사로 구하지만, 단일 선택 큐와 별도로 최신 배치 요청 하나만 보관하고 완료를 확인한다. 배치 요청은 Selection의 Generation에 영향받지 않으며 선택 결과 적용을 기다리지 않는다. Miss이면 입력 시점에 계산한 Grid 교차점 또는 Camera 전방 위치를 사용한다. World 변경·Hit Component 등록 해제·Escape·Gizmo 조작 시작 시에는 배치 요청도 취소한다.

Query는 입력 View와 요청이 제출된 Scene 갱신 상태를 검사하며 이미 표시된 과거 프레임의 Scene Snapshot을 보존하지 않는다. 선택 결과를 기다리는 동안 다른 편집 작업은 현재 적용된 Selection을 사용한다. 이후 렌더 제출에서 선택 하이라이트가 반영되므로 결과 적용과 실제 화면 표시 시점은 다르다.

## Console, Profile과 Overlay

Console은 Engine log sink가 전달한 메시지를 보관하고 표시한다. 로그 생산자는 Editor Panel을 알지 않으며, 다른 스레드에서 들어오는 메시지는 공유 저장소를 보호한 뒤 UI 스레드에서 읽는다.

Profile Panel은 Game Thread와 Render Thread별 CPU Profiler 완료 Snapshot 및 Render Thread가 발행한 GPU 통계를 읽는다. 수집 중인 profiler 상태나 Render Device를 UI가 직접 조회하지 않는다.

Frame 탭의 Scene Query Stats는 완료된 렌더 프레임 안에서 모든 Scene·View가 호출한 Frustum·Sphere·OBB·Segment Query를 종류별로 합산해 표시한다. 호출 수, Bounds 검사 횟수, 후보 수, 총 CPU 시간과 호출당 평균 시간을 표시하며 호출하지 않은 종류는 0으로 표시한다. 시간에는 BVH 검사와 Proxy 조회가 포함되며 GT 요청 대기나 GPU 실행 시간은 포함되지 않는다. 다른 Profile 통계와 동일하게 갱신 주기와 Pause를 적용한다.

Viewport Overlay는 Viewport에 종속된 간단한 정보를 표시한다. Console은 표시 상태를 변경할 수 있지만 Overlay의 렌더링 자체를 담당하지 않는다. 통계 수집은 Engine/Core에 남고 Editor는 결과만 표현한다.

## 입력 시스템과의 경계

Editor는 플랫폼 메시지를 직접 처리하지 않는다. `FWindowsApplication`과 `FWindowsInput`이 만든 `FInputSnapshot`을 `FInputRouter`가 Editor 대상에 전달한다.

일반 ImGui Panel은 `IInputTarget`을 구현하지 않는다. ViewportClient가 입력 대상으로 등록되고 Level ViewportClient가 기즈모와 카메라 입력을 처리한다.

입력 데이터, capture, focus와 Down/Up 소유권의 구체 계약은 [Input-Architecture.md](Input-Architecture.md)를 따른다.

## 스레딩과 계층 경계

현재 UI 구성, Editor 입력 라우팅, World Tick과 Scene 제출은 메인 스레드에서 실행한다.

- Panel은 메인 스레드에서만 ImGui API를 호출한다.
- SceneRenderer는 Render Thread의 확정된 Scene proxy 상태를 읽는다.
- Worker thread에서 생성된 로그는 동기화된 경로를 통해 Console에 전달한다.
- ViewFamily와 ImGui draw data는 Render Command가 값을 소유하고 Render Target의 생성·교체·제거는 Render Thread FIFO에서 수행한다.

Editor 기능을 Engine에 추가하지 않는다. 여러 실행 환경에서 필요한 데이터 수집과 runtime 기능은 Engine에 두고, 선택·도킹·위젯·편집 정책은 Editor에 둔다.

## 확장 원칙

- 새로운 독립 창은 concrete Panel로 추가하고 `FImGuiSystem`이 소유한다.
- Panel 사이에 공유 상태가 필요하면 목적이 분명한 작은 상태 객체를 상위에서 소유한다.
- 같은 UI 조각이 반복될 때만 재사용 함수나 Widget을 추출한다.
- runtime 등록, 플러그인 확장 또는 공통 lifecycle 요구가 확인될 때만 Panel registry와 기반 클래스를 검토한다.
- Inspector customization과 Editor command도 실제로 여러 호출 지점에서 공유될 때 도입한다.
- Undo/Redo 대상인 새 편집 기능은 조작 전에 Transaction을 기록하고 취소·반복 Undo/Redo 경로를 확인한다.

## 현재 구현 상태

### 구현됨

| 영역 | 지원 범위 |
|---|---|
| Level | Editor WorldContext, 새 Level 생성과 `.kmap` 열기·저장·다른 이름으로 저장 |
| UI | ImGui DockSpace, Main MenuBar, Panel과 레이아웃 관리 |
| 선택·편집 | Hierarchy 선택, Viewport 비동기 클릭 선택과 GT 박스 선택, 선택한 Node의 이동·회전·크기 기즈모 |
| Inspector·편집 기록 | Reflection 기반 Node·Component 생성과 프로퍼티 편집, 생성·삭제·계층·Transform·프로퍼티 변경의 Undo/Redo |
| Viewport | 카메라와 입력 라우팅, 1~4분할 레이아웃 12종, Splitter, Pane별 Toolbar와 활성 Viewport의 Overlay·Context Menu |
| Content | Asset Registry 탐색, [비동기 GLB Import와 기존 Static Mesh 갱신](#glb-import와-다시-가져오기) |
| Asset Editor | 별도 Preview World에서 Static Mesh와 Material 미리보기 및 상세 정보 조회 |
| 렌더링 | 비동기 RT 제출, Viewport별 offscreen 렌더링과 ImGui Draw Data 복사본 합성 |
| 진단 | Console 로그·명령 입력, GT·RT별 CPU Profile, GPU 및 Scene Query 통계 |

### 미구현

- 독립적인 Component 선택과 Component 단위 기즈모
- 범용 Editor 명령 시스템
- PIE Game Viewport

## 관련 문서

- [Input-Architecture.md](Input-Architecture.md)
- [Reflection-Architecture.md](Reflection-Architecture.md)
- [Rendering-Architecture.md](Rendering-Architecture.md)
- [World-Architecture.md](World-Architecture.md)
- [Conventions.md](Conventions.md)

## 관련 파일

- [EditorEngine.cpp](../KnotEngine/Source/Editor/Runtime/EditorEngine.cpp)
- [ContentPanel.cpp](../KnotEngine/Source/Editor/Editor/Panel/ContentPanel.cpp)
- [AssetImportManager.cpp](../KnotEngine/Source/Editor/Asset/AssetImportManager.cpp)
- [AssetImporter.cpp](../KnotEngine/Source/Editor/Asset/AssetImporter.cpp)
- [AssetEditor.cpp](../KnotEngine/Source/Editor/Editor/AssetEditor/AssetEditor.cpp)
- [TransformGizmo.cpp](../KnotEngine/Source/Editor/Viewport/Level/TransformGizmo.cpp)
- [EditorEngine.h](../KnotEngine/Source/Editor/Runtime/EditorEngine.h)
- [ImGuiSystem.h](../KnotEngine/Source/Editor/Editor/ImGuiSystem.h)
- [EditorSelection.h](../KnotEngine/Source/Editor/Editor/Context/EditorSelection.h)
- [InputRouter.h](../KnotEngine/Source/Editor/Input/InputRouter.h)
- [ViewportPanel.h](../KnotEngine/Source/Editor/Editor/Panel/ViewportPanel.h)
- [LevelViewportLayout.h](../KnotEngine/Source/Editor/Editor/Widget/LevelViewportLayout.h)
- [ViewportWidget.h](../KnotEngine/Source/Editor/Editor/Widget/ViewportWidget.h)
- [Viewport.h](../KnotEngine/Source/Editor/Viewport/Viewport.h)
- [EditorViewportClient.h](../KnotEngine/Source/Editor/Viewport/EditorViewportClient.h)
- [LevelEditorViewportClient.h](../KnotEngine/Source/Editor/Viewport/Level/LevelEditorViewportClient.h)
- [Transaction.h](../KnotEngine/Source/Editor/Editor/Context/Transaction.h)
- [EditorTransaction.h](../KnotEngine/Source/Editor/Editor/Context/EditorTransaction.h)
- [EditorTransaction.cpp](../KnotEngine/Source/Editor/Editor/Context/EditorTransaction.cpp)
