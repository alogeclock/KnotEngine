#pragma once

#include "Asset/Texture/Texture.h"
#include <memory>

class FAssetBinaryLoader;

// 최초 업로드 요청까지만 CPU Mip을 보관한다.
UCLASS()
class ENGINE_API UTexture2D final : public UTexture
{
	GENERATED_CLASS(UTexture2D, UTexture)

public:
	EAssetType GetAssetType() const override { return EAssetType::Texture2D; }

private:
	friend class FAssetBinaryLoader;
	friend class FAssetManager;
	bool Initialize(const FAssetId& InAssetId, FString InAssetPath, std::unique_ptr<const FTexture> InData);

	std::unique_ptr<const FTexture> TextureData;
};
