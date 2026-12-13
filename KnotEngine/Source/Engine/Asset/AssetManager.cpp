#include "Asset/AssetManager.h"

#include "Asset/Asset/Asset.h"
#include "Core/Assert.h"
#include "Core/Log.h"
#include "Object/ReferenceCollector.h"

#include <utility>

FAssetManager* GAssetManager = nullptr;

FAssetManager::~FAssetManager()
{
	Release();
}

// 전역 Asset Manager로 등록하고 디스크의 에셋 목록을 검색한다.
void FAssetManager::Create()
{
	checkf(!GAssetManager, "Asset Manager가 이미 생성되어 있다.");
	check(StaticMeshes.empty() && Materials.empty() && Textures.empty());
	GAssetManager = this;
	AssetRegistry.Scan();
}

// 로드된 에셋 UObject와 대기 중인 렌더 리소스 요청을 정리한다.
void FAssetManager::Release()
{
	if (GAssetManager != this)
	{
		return;
	}

	for (const auto& Entry : StaticMeshes)
	{
		if (UStaticMesh* Mesh = Entry.second.Get())
		{
			GUObjectManager.Destroy(Mesh);
		}
	}
	StaticMeshes.clear();
	for (const auto& Entry : Materials)
	{
		if (UMaterial* Material = Entry.second.Get())
		{
			GUObjectManager.Destroy(Material);
		}
	}
	Materials.clear();
	for (const auto& Entry : Textures)
	{
		if (UTexture2D* Texture = Entry.second.Get())
		{
			GUObjectManager.Destroy(Texture);
		}
	}
	Textures.clear();
	ResetRenderResourceRequests();
	AssetRegistry.Reset();
	GAssetManager = nullptr;
}

// Registry에 기록된 에셋 타입에 따라 해당 로더로 전달한다.
UAsset* FAssetManager::LoadAsset(const FAssetId& AssetId)
{
	const FAssetData* Asset = AssetRegistry.FindAsset(AssetId);
	if (!Asset)
	{
		return nullptr;
	}
	switch (Asset->Type)
	{
	case EAssetType::StaticMesh: return LoadStaticMesh(AssetId);
	case EAssetType::Material: return LoadMaterial(AssetId);
	case EAssetType::Texture2D: return LoadTexture2D(AssetId);
	default: return nullptr;
	}
}

UStaticMesh* FAssetManager::LoadStaticMesh(const FString& AssetPath)
{
	const FAssetData* Asset = AssetRegistry.FindAsset(AssetPath);
	return Asset && Asset->Type == EAssetType::StaticMesh ? LoadStaticMesh(Asset->AssetId) : nullptr;
}

// 이미 로드한 Static Mesh는 재사용하고, 없으면 바이너리에서 생성해 캐시한다.
UStaticMesh* FAssetManager::LoadStaticMesh(const FAssetId& AssetId)
{
	check(GAssetManager == this);
	const FAssetData* Asset = AssetRegistry.FindAsset(AssetId);
	if (!Asset || Asset->Type != EAssetType::StaticMesh)
	{
		return nullptr;
	}
	if (UStaticMesh* Existing = FindStaticMesh(AssetId))
	{
		Existing->SetAssetPath(Asset->AssetPath);
		return Existing;
	}
	UStaticMesh* Mesh = BinaryLoader.LoadStaticMesh(*Asset, *this);
	if (!Mesh)
	{
		return nullptr;
	}
	StaticMeshes.emplace(AssetId, Mesh);
	return Mesh;
}

UMaterial* FAssetManager::LoadMaterial(const FString& AssetPath)
{
	const FAssetData* Asset = AssetRegistry.FindAsset(AssetPath);
	return Asset && Asset->Type == EAssetType::Material ? LoadMaterial(Asset->AssetId) : nullptr;
}

// 이미 로드한 Material은 재사용하고, 없으면 바이너리에서 생성해 캐시한다.
UMaterial* FAssetManager::LoadMaterial(const FAssetId& AssetId)
{
	check(GAssetManager == this);
	const FAssetData* Asset = AssetRegistry.FindAsset(AssetId);
	if (!Asset || Asset->Type != EAssetType::Material)
	{
		return nullptr;
	}
	if (UMaterial* Existing = FindMaterial(AssetId))
	{
		Existing->SetAssetPath(Asset->AssetPath);
		return Existing;
	}
	UMaterial* Material = BinaryLoader.LoadMaterial(*Asset, *this);
	if (Material)
	{
		Materials.emplace(AssetId, Material);
	}
	return Material;
}

UTexture2D* FAssetManager::LoadTexture2D(const FString& AssetPath)
{
	const FAssetData* Asset = AssetRegistry.FindAsset(AssetPath);
	return Asset && Asset->Type == EAssetType::Texture2D ? LoadTexture2D(Asset->AssetId) : nullptr;
}

// 이미 로드한 Texture는 재사용하고, 없으면 바이너리에서 생성해 캐시한다.
UTexture2D* FAssetManager::LoadTexture2D(const FAssetId& AssetId)
{
	check(GAssetManager == this);
	const FAssetData* Asset = AssetRegistry.FindAsset(AssetId);
	if (!Asset || Asset->Type != EAssetType::Texture2D)
	{
		return nullptr;
	}
	if (UTexture2D* Existing = FindTexture2D(AssetId))
	{
		Existing->SetAssetPath(Asset->AssetPath);
		return Existing;
	}
	UTexture2D* Texture = BinaryLoader.LoadTexture2D(*Asset);
	if (Texture)
	{
		Textures.emplace(AssetId, Texture);
	}
	return Texture;
}

UStaticMesh* FAssetManager::FindStaticMesh(const FAssetId& AssetId) const
{
	const auto It = StaticMeshes.find(AssetId);
	return It != StaticMeshes.end() ? It->second.Get() : nullptr;
}

// 이미 로드된 Static Mesh UObject와 AssetId를 유지하면서 최신 .kasset의 LOD와 Material 데이터를 반영한다.
bool FAssetManager::ReloadStaticMesh(const FAssetId& AssetId)
{
	check(GAssetManager == this);
	UStaticMesh* ExistingMesh = FindStaticMesh(AssetId);
	if (!ExistingMesh)
	{
		return true;
	}

	const FAssetData* Asset = AssetRegistry.FindAsset(AssetId);
	if (!Asset || Asset->Type != EAssetType::StaticMesh)
	{
		return false;
	}
	UStaticMesh* ImportedMesh = BinaryLoader.LoadStaticMesh(*Asset, *this);
	if (!ImportedMesh)
	{
		return false;
	}
	check(ImportedMesh->GetAssetId() == ExistingMesh->GetAssetId());
	const bool bReloaded = ExistingMesh->Reload(std::move(ImportedMesh->MeshData), std::move(ImportedMesh->StaticMaterials));
	if (bReloaded)
	{
		ExistingMesh->SetAssetPath(Asset->AssetPath);
	}
	GUObjectManager.Destroy(ImportedMesh);
	return bReloaded;
}

UMaterial* FAssetManager::FindMaterial(const FAssetId& AssetId) const
{
	const auto It = Materials.find(AssetId);
	return It != Materials.end() ? It->second.Get() : nullptr;
}

UTexture2D* FAssetManager::FindTexture2D(const FAssetId& AssetId) const
{
	const auto It = Textures.find(AssetId);
	return It != Textures.end() ? It->second.Get() : nullptr;
}

// GT에서 AssetId별로 마지막에 큐에 넣은 세대를 기록한다. Material의 Texture 요청도 같은 경로를 거친다.
bool FAssetManager::RequestRenderResource(UAsset& Asset)
{
	const FAssetId& AssetId = Asset.GetAssetId();
	const uint64 Revision = Asset.GetRevision();
	check(AssetId.IsValid() && Revision != 0);
	const auto Existing = RequestedRenderResources.find(AssetId);
	if (Existing != RequestedRenderResources.end() && Existing->second.Revision == Revision)
	{
		return true;
	}

	switch (Asset.GetAssetType())
	{
	case EAssetType::StaticMesh:
	{
		const auto& Mesh = static_cast<const UStaticMesh&>(Asset);
		PendingStaticMeshResourceCommands.push_back({ AssetId, Revision, Mesh.GetMeshData() });
		break;
	}
	case EAssetType::Texture2D:
	{
		auto Data = TakeTextureUpload(static_cast<UTexture2D&>(Asset));
		if (!Data)
		{
			return false;
		}
		PendingTextureResourceCommands.push_back({ AssetId, Revision, std::move(Data) });
		break;
	}
	case EAssetType::Material:
	{
		FMaterialResourceCommand Command;
		Command.AssetId = AssetId;
		Command.Revision = Revision;
		if (!BuildMaterialResourceCommand(static_cast<const UMaterialInterface&>(Asset), Command))
		{
			KE_LOG(LogAssetManager, Error, "Material 리소스 명령 생성 실패. AssetPath={}", Asset.GetAssetPath());
			return false;
		}
		PendingMaterialResourceCommands.push_back(std::move(Command));
		break;
	}
	default:
		KE_LOG(LogAssetManager, Error, "렌더 리소스를 지원하지 않는 에셋이다. AssetPath={}", Asset.GetAssetPath());
		return false;
	}

	RequestedRenderResources[AssetId] = { &Asset, Revision };
	return true;
}

// 최초 요청은 로드된 Mip을 넘기고, 리소스 초기화 후 재요청은 .kasset에서 다시 읽는다.
std::unique_ptr<const FTexture> FAssetManager::TakeTextureUpload(UTexture2D& Texture)
{
	auto Data = std::move(Texture.TextureData);
	if (!Data)
	{
		const FAssetData* Asset = AssetRegistry.FindAsset(Texture.GetAssetId());
		if (Asset && Asset->Type == EAssetType::Texture2D)
		{
			Data = BinaryLoader.LoadTextureData(*Asset);
		}
		if (!Data || Data->Desc.Width != Texture.GetWidth() || Data->Desc.Height != Texture.GetHeight() ||
			Data->Desc.MipCount != Texture.GetMipCount() || Data->Desc.Format != Texture.GetFormat() || Data->Desc.bSRGB != Texture.IsSRGB())
		{
			KE_LOG(LogAssetManager, Error, "Texture Mip 재로드 실패 또는 메타데이터 불일치. AssetPath={}", Texture.GetAssetPath());
			return nullptr;
		}
	}
	return Data;
}

// 현재 GT Material 값을 지정한 렌더 리소스 세대의 명령으로 복사한다.
bool FAssetManager::BuildMaterialResourceCommand(const UMaterialInterface& MaterialInterface, FMaterialResourceCommand& OutCommand)
{
	const FMaterial* Material = MaterialInterface.GetMaterial();
	if (!Material || !Material->IsValid())
	{
		return false;
	}

	OutCommand.Material = *Material;
	TArray<FTextureMaterialParameter> Textures;
	MaterialInterface.Copy(OutCommand.ScalarParameters, OutCommand.VectorParameters, Textures);
	OutCommand.Textures.reserve(Textures.size());
	for (const FTextureMaterialParameter& Parameter : Textures)
	{
		if (!Parameter.Texture)
		{
			continue;
		}
		if (!RequestRenderResource(*Parameter.Texture))
		{
			// 바인딩을 생략하면 Material Resource가 기본 흰색 텍스처를 사용한다.
			continue;
		}
		OutCommand.Textures.push_back({ Parameter.Name, Parameter.Texture->GetAssetId(), Parameter.Sampler });
	}
	return true;
}

// 대기 중인 리소스 명령의 소유권을 출력 배열로 옮기고 대기 배열을 비운다.
void FAssetManager::DrainRenderResourceCommands(
	TArray<FStaticMeshResourceCommand>& OutStaticMeshes,
	TArray<FTextureResourceCommand>& OutTextures,
	TArray<FMaterialResourceCommand>& OutMaterials)
{
	OutStaticMeshes = std::move(PendingStaticMeshResourceCommands);
	OutTextures = std::move(PendingTextureResourceCommands);
	OutMaterials = std::move(PendingMaterialResourceCommands);
	PendingStaticMeshResourceCommands.clear();
	PendingTextureResourceCommands.clear();
	PendingMaterialResourceCommands.clear();
}

// Asset Resource 요청 세대와 아직 제출하지 않은 명령을 초기화한다.
void FAssetManager::ResetRenderResourceRequests()
{
	RequestedRenderResources.clear();
	PendingStaticMeshResourceCommands.clear();
	PendingMaterialResourceCommands.clear();
	PendingTextureResourceCommands.clear();
}

// FAssetManager는 UObject가 아니라 일반 C++ 객체이므로, 자동으로 수집되지 않는다.
void FAssetManager::AddReferencedObjects(FReferenceCollector& Collector) const
{
	for (const auto& Entry : StaticMeshes)
	{
		Collector.AddReferencedObject(Entry.second);
	}
	for (const auto& Entry : Materials)
	{
		Collector.AddReferencedObject(Entry.second);
	}
	for (const auto& [AssetId, Request] : RequestedRenderResources)
	{
		Collector.AddReferencedObject(Request.Asset);
	}
	for (const auto& Entry : Textures)
	{
		Collector.AddReferencedObject(Entry.second);
	}
}
