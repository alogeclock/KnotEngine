#pragma once

#include "EngineAPI.h"

#include "Asset/Asset/AssetId.h"
#include "Asset/Material/Material.h"
#include "Asset/Mesh/StaticMesh.h"
#include "Asset/Texture/Texture2D.h"
#include "Render/RHI/RenderTypes.h"

// Static Mesh Asset의 한 Revision에 해당하는 불변 CPU 데이터의 소유 참조를 전달한다.
struct ENGINE_API FStaticMeshResourceCommand
{
	FAssetId AssetId;
	uint64 Revision = 0;
	std::shared_ptr<const FStaticMesh> Mesh;
};

// 업로드가 끝날 때까지 불변 Desc와 Mip을 단독 소유한다.
struct ENGINE_API FTextureResourceCommand
{
	FAssetId AssetId;
	uint64 Revision = 0;
	std::unique_ptr<const FTexture> Texture;
};

// Material Parameter가 참조하는 Texture와 Sampler 값이다.
struct ENGINE_API FMaterialTextureData
{
	FName Name;
	FAssetId AssetId;
	FSamplerDesc Sampler;
};

// Material의 값과 Revision을 RT에 전달한다. RT는 마지막으로 적용한 명령을 Shader Reload에 사용한다.
struct ENGINE_API FMaterialResourceCommand
{
	FAssetId AssetId;
	uint64 Revision = 0;
	FMaterial Material;
	TArray<FScalarMaterialParameter> ScalarParameters;
	TArray<FVectorMaterialParameter> VectorParameters;
	TArray<FMaterialTextureData> Textures;
};
