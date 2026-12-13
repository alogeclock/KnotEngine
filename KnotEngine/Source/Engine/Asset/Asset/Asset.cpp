#include "Asset/Asset/Asset.h"

#include "Asset/AssetManager.h"
#include "Core/Assert.h"

#include <limits>

// Registry에서 영속 ID의 현재 경로를 우선 반환하여 이동된 Asset 참조의 표시 경로를 복원한다.
const FString& UAsset::GetAssetPath() const
{
	if (GAssetManager)
	{
		if (const FAssetData* Asset = GAssetManager->GetAssetRegistry().FindAsset(AssetId))
		{
			return Asset->AssetPath;
		}
	}
	return AssetPath;
}

bool UAsset::Initialize(const FAssetId& InAssetId, FString InAssetPath)
{
	if (!InAssetId.IsValid() || InAssetPath.empty())
	{
		return false;
	}

	AssetId = InAssetId;
	AssetPath = std::move(InAssetPath);
	Revision = 1;
	return true;
}

// 검증된 새 데이터를 게시한 뒤 호출한다. 0은 초기화 전 상태로 예약한다.
void UAsset::AdvanceRevision()
{
	check(Revision > 0 && Revision < (std::numeric_limits<uint64>::max)());
	++Revision;
}
