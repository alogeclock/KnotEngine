#include "Editor/Toolbar/ViewportToolbar.h"

#include "Core/IO/Paths.h"
#include "Render/RenderSystem.h"
#include "Runtime/EditorEngine.h"
#include "Viewport/EditorViewportClient.h"

#include <algorithm>
#include <filesystem>
#include <imgui.h>
#include <iterator>
#include <objbase.h>
#include <wincodec.h>
#include <Windows.h>
#include <wrl/client.h>

FViewportToolbar::FViewportToolbar()
	: RenderSystem(GetEditor().GetRenderSystem())
{
}

// Toolbar PNG Atlas를 시작 시 한 번 로드하고 ImGui Texture ID를 캐시한다.
void FViewportToolbar::Startup()
{
	ViewModeIcons = LoadIconAtlas(L"ViewportViewModes.png", 768, 256);
	ViewModeIconsId = RenderSystem.GetImGuiTextureID(ViewModeIcons);
	CoordinateSpaceIcons = LoadIconAtlas(L"ViewportCoordinateSpaces.png", 512, 256);
	CoordinateSpaceIconsId = RenderSystem.GetImGuiTextureID(CoordinateSpaceIcons);
	LayoutIcons = LoadIconAtlas(L"ViewportLayouts.png", 768, 48);
	LayoutIconsId = RenderSystem.GetImGuiTextureID(LayoutIcons);
}

// Icon 폴더의 PNG를 RGBA로 디코딩하여 Toolbar용 GPU Texture를 생성한다.
FTextureHandle FViewportToolbar::LoadIconAtlas(const wchar_t* FileName, uint32 AtlasWidth, uint32 AtlasHeight)
{
	const HRESULT InitializeResult = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
	TArray<uint8> Pixels(AtlasWidth * AtlasHeight * 4);
	bool bDecoded = false;
	{
		Microsoft::WRL::ComPtr<IWICImagingFactory> Factory;
		Microsoft::WRL::ComPtr<IWICBitmapDecoder> Decoder;
		Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> Frame;
		Microsoft::WRL::ComPtr<IWICBitmapScaler> Scaler;
		Microsoft::WRL::ComPtr<IWICFormatConverter> Converter;
		const std::filesystem::path FilePath = std::filesystem::path(FPaths::ContentDir()) / L"Engine/Icon" / FileName;
		if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Factory))) &&
		    SUCCEEDED(Factory->CreateDecoderFromFilename(FilePath.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &Decoder)) &&
		    SUCCEEDED(Decoder->GetFrame(0, &Frame)) && SUCCEEDED(Factory->CreateBitmapScaler(&Scaler)) &&
		    SUCCEEDED(Scaler->Initialize(Frame.Get(), AtlasWidth, AtlasHeight, WICBitmapInterpolationModeFant)) &&
		    SUCCEEDED(Factory->CreateFormatConverter(&Converter)) &&
		    SUCCEEDED(Converter->Initialize(Scaler.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0f, WICBitmapPaletteTypeCustom)))
		{
			bDecoded = SUCCEEDED(Converter->CopyPixels(nullptr, AtlasWidth * 4, static_cast<UINT>(Pixels.size()), Pixels.data()));
		}
	}
	if (SUCCEEDED(InitializeResult))
	{
		CoUninitialize();
	}
	panicf(bDecoded, "Viewport Toolbar Icon Atlas를 디코딩하지 못했다.");

	FTextureDesc Desc;
	Desc.Width = AtlasWidth;
	Desc.Height = AtlasHeight;
	Desc.Format = ETextureFormat::RGBA8UNorm;
	Desc.Usage = ETextureUsage::ShaderResource;
	const FTextureSubresourceData Data = { Pixels, AtlasWidth * 4, static_cast<uint32>(Pixels.size()) };
	return RenderSystem.CreateTexture(Desc, std::span<const FTextureSubresourceData>(&Data, 1));
}

// Viewport 공통 메뉴와 Editor별 도구를 하나의 Toolbar 행에 순서대로 그린다.
void FViewportToolbar::Draw(FEditorViewportClient& ViewportClient, const std::function<void()>& DrawExtension)
{
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 4.0f));
	const float ToolbarHeight = ImGui::GetFrameHeight() + 8.0f;
	if (ImGui::BeginChild("##ViewportToolbar", ImVec2(0.0f, ToolbarHeight), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar))
	{
		if (ImGui::Button("Camera"))
		{
			ImGui::OpenPopup("##CameraMenu");
		}
		const ImVec2 CameraPopupPosition(ImGui::GetItemRectMin().x, ImGui::GetItemRectMax().y);
		ImGui::SetNextWindowPos(CameraPopupPosition, ImGuiCond_Appearing);
		if (ImGui::BeginPopup("##CameraMenu"))
		{
			FEditorViewportCamera& Camera = ViewportClient.GetCamera();
			FEditorViewportCameraTransform& ViewTransform = Camera.ViewTransform;
			bool bViewTransformChanged = false;
			ImGui::Dummy(ImVec2(0.0f, 1.0f));
			ImGui::TextDisabled("Camera");
			ImGui::Separator();
			if (ImGui::BeginTable("##CameraSettings", 2, ImGuiTableFlags_SizingStretchProp, ImVec2(380.0f, 0.0f)))
			{
				ImGui::TableSetupColumn("##CameraSettingName", ImGuiTableColumnFlags_WidthFixed, 80.0f);
				ImGui::TableSetupColumn("##CameraSettingValue", ImGuiTableColumnFlags_WidthStretch);
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				ImGui::AlignTextToFramePadding();
				ImGui::TextUnformatted("Location");
				ImGui::TableSetColumnIndex(1);
				float ViewLocation[3] = { ViewTransform.ViewLocation.X, ViewTransform.ViewLocation.Y, ViewTransform.ViewLocation.Z };
				ImGui::SetNextItemWidth(-1.0f);
				if (ImGui::DragFloat3("##ViewLocation", ViewLocation, 0.1f, 0.0f, 0.0f, "%.2f"))
				{
					ViewTransform.ViewLocation = FVector(ViewLocation[0], ViewLocation[1], ViewLocation[2]);
					bViewTransformChanged = true;
				}
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				ImGui::AlignTextToFramePadding();
				ImGui::TextUnformatted("Rotation");
				ImGui::TableSetColumnIndex(1);
				float ViewRotation[3] = { ViewTransform.ViewRotation.Pitch, ViewTransform.ViewRotation.Yaw, ViewTransform.ViewRotation.Roll };
				ImGui::SetNextItemWidth(-1.0f);
				if (ImGui::DragFloat3("##ViewRotation", ViewRotation, 0.1f, 0.0f, 0.0f, "%.2f"))
				{
					ViewTransform.ViewRotation = FRotator(ViewRotation[0], ViewRotation[1], ViewRotation[2]);
					bViewTransformChanged = true;
				}
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				ImGui::AlignTextToFramePadding();
				ImGui::TextUnformatted("FOV");
				ImGui::TableSetColumnIndex(1);
				ImGui::SetNextItemWidth(-1.0f);
				ImGui::BeginDisabled(ViewTransform.bIsOrtho);
				ImGui::DragFloat("##CameraFOV", &ViewTransform.FOV, 0.1f, 30.0f, 120.0f, "%.1f deg", ImGuiSliderFlags_AlwaysClamp);
				ImGui::EndDisabled();
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				ImGui::AlignTextToFramePadding();
				ImGui::TextUnformatted("Sensitivity");
				ImGui::TableSetColumnIndex(1);
				const ImGuiStyle& Style = ImGui::GetStyle();
				const float ResetButtonWidth = ImGui::CalcTextSize("Reset").x + Style.FramePadding.x * 2.0f;
				ImGui::SetNextItemWidth(-ResetButtonWidth - Style.ItemSpacing.x);
				ImGui::SliderFloat("##CameraSensitivity", &Camera.Sensitivity, FEditorViewportClient::MinCameraSensitivity, FEditorViewportClient::MaxCameraSensitivity, "%.1f");
				ImGui::SameLine();
				if (ImGui::Button("Reset"))
				{
					Camera.Sensitivity = FEditorViewportClient::DefaultCameraSensitivity;
				}
				ImGui::EndTable();
			}
			if (bViewTransformChanged)
			{
				ViewportClient.OnViewTransformChanged();
			}
			ImGui::Dummy(ImVec2(0.0f, 2.0f));
			ImGui::EndPopup();
		}

		ImGui::SameLine();
		if (ImGui::Button("View"))
		{
			ImGui::OpenPopup("##ViewMenu");
		}
		const ImVec2 ViewPopupPosition(ImGui::GetItemRectMin().x, ImGui::GetItemRectMax().y);
		ImGui::SetNextWindowPos(ViewPopupPosition, ImGuiCond_Appearing);
		if (ImGui::BeginPopup("##ViewMenu"))
		{
			FEditorViewportCamera& Camera = ViewportClient.GetCamera();
			ImGui::Dummy(ImVec2(0.0f, 1.0f));
			ImGui::TextDisabled("Perspective");
			ImGui::Separator();
			if (ImGui::RadioButton("Perspective", Camera.ViewMode == EEditorViewportViewMode::Perspective))
			{
				Camera.ViewMode = EEditorViewportViewMode::Perspective;
				ViewportClient.OnCameraStateChanged();
				ImGui::CloseCurrentPopup();
			}
			ImGui::Spacing();
			ImGui::TextDisabled("Orthographic");
			ImGui::Separator();
			static constexpr EEditorViewportViewMode OrthographicViewModes[] = {
				EEditorViewportViewMode::Top,
				EEditorViewportViewMode::Bottom,
				EEditorViewportViewMode::Left,
				EEditorViewportViewMode::Right,
				EEditorViewportViewMode::Front,
				EEditorViewportViewMode::Back,
			};
			static constexpr const char* OrthographicViewNames[] = { "Top", "Bottom", "Left", "Right", "Front", "Back" };
			static_assert(std::size(OrthographicViewModes) == std::size(OrthographicViewNames));
			for (SIZE_T Index = 0; Index < std::size(OrthographicViewModes); ++Index)
			{
				if (ImGui::RadioButton(OrthographicViewNames[Index], Camera.ViewMode == OrthographicViewModes[Index]))
				{
					Camera.ViewMode = OrthographicViewModes[Index];
					ViewportClient.OnCameraStateChanged();
					ImGui::CloseCurrentPopup();
				}
			}
			ImGui::Dummy(ImVec2(0.0f, 2.0f));
			ImGui::EndPopup();
		}

		ImGui::SameLine();
		if (ImGui::Button("Show"))
		{
			ImGui::OpenPopup("##ShowMenu");
		}
		const ImVec2 ShowPopupPosition(ImGui::GetItemRectMin().x, ImGui::GetItemRectMax().y);
		ImGui::SetNextWindowPos(ShowPopupPosition, ImGuiCond_Appearing);
		if (ImGui::BeginPopup("##ShowMenu"))
		{
			FShowFlags& ShowFlags = ViewportClient.GetShowFlags();
			ImGui::MenuItem("Primitives", nullptr, &ShowFlags.bPrimitive);
			ImGui::MenuItem("Grid", nullptr, &ShowFlags.bGrid);
			ImGui::MenuItem("Axis", nullptr, &ShowFlags.bAxis);
			ImGui::MenuItem("Bounds", nullptr, &ShowFlags.bBounds);
			ImGui::MenuItem("Scene BVH", nullptr, &ShowFlags.bSceneBVH);
			ImGui::EndPopup();
		}
		if (DrawExtension)
		{
			ImGui::SameLine();
			DrawExtension();
		}
	}
	ImGui::EndChild();
	ImGui::PopStyleVar();
}

// PNG Atlas의 World/Local 아이콘을 표시하고 좌표계 전환 클릭 여부를 반환한다.
bool FViewportToolbar::DrawCoordinateSpaceButton(bool bLocalSpace)
{
	const float IconSize = ImGui::GetFontSize() + 2.0f;
	const float CellStart = bLocalSpace ? 0.5f : 0.0f;
	const ImVec2 UV0(CellStart + 0.045f, 0.09f);
	const ImVec2 UV1(CellStart + 0.455f, 0.91f);
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4.0f, ImGui::GetStyle().FramePadding.y - 1.0f));
	const bool bClicked = ImGui::ImageButton("##CoordinateSpace", ImTextureRef(CoordinateSpaceIconsId), ImVec2(IconSize, IconSize), UV0, UV1);
	ImGui::PopStyleVar();
	if (ImGui::IsItemHovered())
	{
		ImGui::SetTooltip("%s", (bClicked ? !bLocalSpace : bLocalSpace) ? "Local Space" : "World Space");
	}
	return bClicked;
}

// 우측 정렬에 사용할 네 View Mode 버튼과 내부 간격의 전체 폭을 반환한다.
float FViewportToolbar::GetViewModeButtonsWidth() const
{
	const float IconSize = ImGui::GetFontSize() + 2.0f;
	return (IconSize + 8.0f) * 4.0f + 2.0f * 3.0f;
}

// 네 View Mode 버튼을 좁은 내부 간격으로 그리고 현재 모드를 갱신한다.
void FViewportToolbar::DrawViewModeButtons(FEditorViewportClient& ViewportClient)
{
	static constexpr const char* Names[] = { "Wireframe", "Shaded Wireframe", "Unlit", "Lit" };
	static constexpr EViewMode Modes[] = { EViewMode::Wireframe, EViewMode::ShadedWireframe, EViewMode::Unlit };
	static constexpr float IconCenters[] = { 0.155f, 0.385f, 0.615f, 0.845f };
	const float IconSize = ImGui::GetFontSize() + 2.0f;
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4.0f, ImGui::GetStyle().FramePadding.y - 1.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(2.0f, 0.0f));
	for (SIZE_T Index = 0; Index < 4; ++Index)
	{
		if (Index != 0)
		{
			ImGui::SameLine();
		}
		const bool bLit = Index == 3;
		const bool bSelected = !bLit && ViewportClient.GetViewMode() == Modes[Index];
		ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(bSelected ? ImGuiCol_ButtonActive : ImGuiCol_FrameBg));
		ImGui::BeginDisabled(bLit);
		const ImVec2 UV0(IconCenters[Index] - 0.09f, 0.225f);
		const ImVec2 UV1(IconCenters[Index] + 0.09f, 0.765f);
		if (ImGui::ImageButton(Names[Index], ImTextureRef(ViewModeIconsId), ImVec2(IconSize, IconSize), UV0, UV1) && !bLit)
		{
			ViewportClient.GetViewMode() = Modes[Index];
		}
		ImGui::EndDisabled();
		ImGui::PopStyleColor();
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
		{
			ImGui::SetTooltip("%s", Names[Index]);
		}
	}
	ImGui::PopStyleVar(2);
}

void FViewportToolbar::Release()
{
	RenderSystem.DestroyTexture(ViewModeIcons);
	ViewModeIconsId = {};
	RenderSystem.DestroyTexture(CoordinateSpaceIcons);
	CoordinateSpaceIconsId = {};
	RenderSystem.DestroyTexture(LayoutIcons);
	LayoutIconsId = {};
}
