#include "Asset/Texture/Texture2D.h"

#include <utility>

// 검증된 업로드 데이터에서 상주할 메타데이터만 분리한다.
bool UTexture2D::Initialize(const FAssetId& InAssetId, FString InAssetPath, std::unique_ptr<const FTexture> InData)
{
	const FTextureDesc& Desc = InData->Desc;
	const ETextureColorSpace ColorSpace = Desc.bSRGB ? ETextureColorSpace::SRGB : ETextureColorSpace::Linear;
	if (!Super::Initialize(InAssetId, std::move(InAssetPath), Desc.Width, Desc.Height, Desc.MipCount, Desc.Format, ColorSpace))
	{
		return false;
	}

	TextureData = std::move(InData);
	return true;
}
