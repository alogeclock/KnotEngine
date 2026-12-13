#pragma once

#include "EngineAPI.h"

#include "Asset/Asset/AssetId.h"
#include "Core/Archive/Archive.h"
#include "Core/CoreTypes.h"

// .kasset Payload가 표현하는 Runtime Asset의 종류다.
enum class EAssetType : uint32
{
	Unknown,
	StaticMesh,
	Material,
	Texture2D,
};

// 모든 Runtime .kasset 앞에 저장되는 공통 컨테이너 헤더다.
struct ENGINE_API FAssetFileHeader
{
	inline static constexpr char MagicValue[4] = { 'K', 'A', 'S', 'T' };
	inline static constexpr uint32 CurrentVersion = 3;
	inline static constexpr uint64 MaxDecodedSize = 1024ull * 1024 * 1024;

	char Magic[4] = {};
	uint32 ContainerVersion = 0;
	EAssetType AssetType = EAssetType::Unknown;
	uint32 PayloadVersion = 0;
	uint64 PayloadSize = 0;
	FAssetId AssetId;
};
static_assert(sizeof(FAssetFileHeader) == 40);

inline FArchive& operator<<(FArchive& Ar, FAssetFileHeader& Header)
{
	Ar.Serialize(Header.Magic, sizeof(Header.Magic));
	Ar << Header.ContainerVersion;
	Ar << Header.AssetType;
	Ar << Header.PayloadVersion;
	Ar << Header.PayloadSize;
	Ar << Header.AssetId;
	return Ar;
}
