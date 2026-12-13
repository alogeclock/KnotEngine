#include "Asset/AssetBinaryLoader.h"

#include "Asset/AssetManager.h"
#include "Asset/AssetRegistry.h"
#include "Asset/Asset/AssetTypes.h"
#include "Asset/Material/Material.h"
#include "Asset/Mesh/StaticMesh.h"
#include "Asset/Texture/Texture2D.h"
#include "Core/Log.h"
#include "Core/Archive/MemoryArchive.h"

#include <zstd.h>
#include <cstring>
#include <filesystem>
#include <fstream>

// TODO: 대용량 에셋의 메모리 사용량과 부분 로딩 요구가 확인되면 파일 스트리밍 Archive를 도입한다.
// FFileReader/FFileWriter 설계 시 Seek/Tell, 범위 검증, 비동기 I/O 및 임시 파일을 통한 안전한 저장 정책을 함께 정의한다.
TArray<uint8> FAssetBinaryLoader::LoadAssetPayload(const FAssetData& Asset, EAssetType ExpectedType, FAssetFileHeader& OutHeader)
{
	if (!Asset.AssetId.IsValid() || !Asset.HasBinaryFile())
	{
		return {};
	}
	std::ifstream Stream(Asset.BinaryFilePath, std::ios::binary | std::ios::ate);
	if (!Stream)
	{
		return {};
	}
	const std::streamoff FileSize = Stream.tellg();
	if (FileSize <= static_cast<std::streamoff>(sizeof(OutHeader)))
	{
		return {};
	}
	Stream.seekg(0, std::ios::beg);
	TStaticArray<uint8, sizeof(FAssetFileHeader)> HeaderBytes;
	if (!Stream.read(reinterpret_cast<char*>(HeaderBytes.data()), HeaderBytes.size()))
	{
		return {};
	}
	FMemoryReader Reader(HeaderBytes);
	Reader << OutHeader;
	if (Reader.HasError() || std::memcmp(OutHeader.Magic, FAssetFileHeader::MagicValue, sizeof(OutHeader.Magic)) != 0 ||
		OutHeader.ContainerVersion != FAssetFileHeader::CurrentVersion || OutHeader.AssetType != ExpectedType || OutHeader.AssetId != Asset.AssetId ||
		OutHeader.PayloadSize != static_cast<uint64>(FileSize) - sizeof(OutHeader))
	{
		KE_LOG(LogAssetBinaryLoader, Error, ".kasset 헤더 검증 실패. AssetPath={}", Asset.AssetPath);
		return {};
	}

	const SIZE_T Size = OutHeader.PayloadSize;
	if (Size > ZSTD_compressBound(FAssetFileHeader::MaxDecodedSize))
	{
		KE_LOG(LogAssetBinaryLoader, Error, "Zstd 프레임 크기 초과. AssetPath={}", Asset.AssetPath);
		return {};
	}
	auto Compressed = std::make_unique_for_overwrite<uint8[]>(Size);
	if (!Stream.read(reinterpret_cast<char*>(Compressed.get()), Size))
	{
		return {};
	}
	const uint64 DecodedSize = ZSTD_getFrameContentSize(Compressed.get(), Size);
	if (DecodedSize == 0 || DecodedSize > FAssetFileHeader::MaxDecodedSize || ZSTD_findFrameCompressedSize(Compressed.get(), Size) != Size)
	{
		KE_LOG(LogAssetBinaryLoader, Error, "Zstd 프레임 검증 실패. AssetPath={}", Asset.AssetPath);
		return {};
	}
	TArray<uint8> Payload(DecodedSize);
	const SIZE_T Result = ZSTD_decompress(Payload.data(), Payload.size(), Compressed.get(), Size);
	if (ZSTD_isError(Result) || Result != DecodedSize)
	{
		KE_LOG(LogAssetBinaryLoader, Error, "Zstd 압축 해제 실패. AssetPath={}, Error={}", Asset.AssetPath, ZSTD_getErrorName(Result));
		return {};
	}
	return Payload;
}

// 첫 업로드에 사용할 Mip과 함께 Texture Asset을 생성한다.
UTexture2D* FAssetBinaryLoader::LoadTexture2D(const FAssetData& Asset) const
{
	auto Data = LoadTextureData(Asset);

	if (!Data)
	{
		return nullptr;
	}

	UTexture2D* Texture = NewObject<UTexture2D>();

	if (!Texture->Initialize(Asset.AssetId, Asset.AssetPath, std::move(Data)))
	{
		GUObjectManager.Destroy(Texture);
		return nullptr;
	}

	return Texture;
}

// GPU 리소스를 다시 생성할 때도 UObject를 추가로 만들지 않고 같은 검증 경로를 사용한다.
std::unique_ptr<const FTexture> FAssetBinaryLoader::LoadTextureData(const FAssetData& Asset) const
{
	FAssetFileHeader AssetHeader = {};
	const TArray<uint8> Payload = LoadAssetPayload(Asset, EAssetType::Texture2D, AssetHeader);
	if (Payload.empty() || AssetHeader.PayloadVersion != FTexture2DPayloadHeader::CurrentVersion)
	{
		return nullptr;
	}

	FMemoryReader Reader(Payload);
	FTexture2DPayloadHeader Header = {};
	Reader << Header;
	if (Reader.HasError() || Header.Width == 0 || Header.Height == 0 || Header.MipCount == 0 || Header.MipCount > 32 ||
		Header.Format > ETextureFormat::BC7UNorm || Header.ColorSpace > ETextureColorSpace::SRGB)
	{
		return nullptr;
	}

	TArray<FTextureMipData> Mips;
	Mips.reserve(Header.MipCount);
	for (uint32 MipIndex = 0; MipIndex < Header.MipCount; ++MipIndex)
	{
		FTextureMipPayloadHeader MipHeader = {};
		Reader << MipHeader;
		if (Reader.HasError() || MipHeader.DataSize == 0 || MipHeader.RowPitch == 0 || MipHeader.SlicePitch != MipHeader.DataSize ||
			!Reader.CanSerialize(MipHeader.DataSize))
		{
			return nullptr;
		}
		FTextureMipData Mip;
		Mip.Bytes.resize(MipHeader.DataSize);
		Mip.RowPitch = MipHeader.RowPitch;
		Reader.Serialize(Mip.Bytes.data(), static_cast<int64>(Mip.Bytes.size()));

		if (Reader.HasError())
		{
			return nullptr;
		}

		Mips.push_back(std::move(Mip));
	}

	if (Reader.HasError() || Reader.CanSerialize(1))
	{
		return nullptr;
	}

	auto Texture = std::make_unique<FTexture>();
	Texture->Desc.Width = Header.Width;
	Texture->Desc.Height = Header.Height;
	Texture->Desc.MipCount = Header.MipCount;
	Texture->Desc.Format = Header.Format;
	Texture->Desc.Usage = ETextureUsage::ShaderResource;
	Texture->Desc.bSRGB = Header.ColorSpace == ETextureColorSpace::SRGB;
	Texture->Mips = std::move(Mips);
	return Texture;
}

// Material Payload를 역직렬화하고 참조 Texture를 Asset Manager에서 해결한다.
UMaterial* FAssetBinaryLoader::LoadMaterial(const FAssetData& Asset, FAssetManager& AssetManager) const
{
	const FString& AssetPath = Asset.AssetPath;
	FAssetFileHeader AssetHeader = {};
	const TArray<uint8> Payload = LoadAssetPayload(Asset, EAssetType::Material, AssetHeader);
	if (Payload.empty() || AssetHeader.PayloadVersion != FMaterialPayloadHeader::CurrentVersion)
	{
		KE_LOG(LogAssetBinaryLoader, Error, "Material Header 검증에 실패했다. AssetPath={}", AssetPath);
		return nullptr;
	}

	FMemoryReader Reader(Payload);
	FMaterialPayloadHeader Header = {};
	FShaderKey VertexShader;
	FShaderKey PixelShader;
	Reader << Header;
	Reader << VertexShader;
	Reader << PixelShader;

	if (Reader.HasError() ||
		Header.BlendMode > EMaterialBlendMode::Translucent || Header.DepthMode > EDepthMode::Disabled || Header.CullMode > ECullMode::Back ||
		Header.ScalarParameterCount > 65535 || Header.VectorParameterCount > 65535 || Header.TextureParameterCount > 65535)
	{
		KE_LOG(LogAssetBinaryLoader, Error, "Material Payload Header 검증에 실패했다. AssetPath={}", AssetPath);
		return nullptr;
	}

	TArray<FScalarMaterialParameter> Scalars;
	TArray<FVectorMaterialParameter> Vectors;
	TArray<FTextureMaterialParameter> Textures;
	Scalars.reserve(Header.ScalarParameterCount);
	Vectors.reserve(Header.VectorParameterCount);
	Textures.reserve(Header.TextureParameterCount);

	for (uint32 Index = 0; Index < Header.ScalarParameterCount; ++Index)
	{
		FString Name;
		float Value = 0.0f;
		Reader << Name;
		Reader << Value;
		if (Reader.HasError() || Name.empty())
		{
			return nullptr;
		}
		Scalars.push_back({ FName(Name), Value });
	}

	for (uint32 Index = 0; Index < Header.VectorParameterCount; ++Index)
	{
		FString Name;
		FVector4 Value;
		Reader << Name;
		Reader << Value;
		if (Reader.HasError() || Name.empty())
		{
			return nullptr;
		}
		Vectors.push_back({ FName(Name), Value });
	}

	for (uint32 Index = 0; Index < Header.TextureParameterCount; ++Index)
	{
		FString Name;
		FAssetId TextureId;
		FSamplerDesc Sampler;
		Reader << Name;
		Reader << TextureId;
		Reader << Sampler;
		if (Reader.HasError() || Name.empty() || !TextureId.IsValid() || Sampler.Filter > ESamplerFilter::Anisotropic ||
			Sampler.AddressU > ESamplerAddressMode::Border || Sampler.AddressV > ESamplerAddressMode::Border ||
			Sampler.AddressW > ESamplerAddressMode::Border)
		{
			return nullptr;
		}

		UTexture2D* Texture = AssetManager.LoadTexture2D(TextureId);
		if (!Texture)
		{
			return nullptr;
		}

		Textures.push_back({ FName(Name), Texture, Sampler });
	}

	if (Reader.HasError() || Reader.CanSerialize(1))
	{
		KE_LOG(LogAssetBinaryLoader, Error, "Material Payload 크기 검증에 실패했다. AssetPath={}", AssetPath);
		return nullptr;
	}

	FMaterial RenderMaterial;
	if (!RenderMaterial.Initialize(std::move(VertexShader), std::move(PixelShader), Header.BlendMode, Header.DepthMode, Header.CullMode))
	{
		KE_LOG(LogAssetBinaryLoader, Error, "Material Render Definition 초기화에 실패했다. AssetPath={}", AssetPath);
		return nullptr;
	}

	UMaterial* Material = NewObject<UMaterial>();
	if (!Material->Initialize(AssetHeader.AssetId, AssetPath, std::move(RenderMaterial), std::move(Scalars), std::move(Vectors), std::move(Textures)))
	{
		KE_LOG(LogAssetBinaryLoader, Error, "Material UObject 초기화에 실패했다. AssetPath={}", AssetPath);
		GUObjectManager.Destroy(Material);
		return nullptr;
	}

	return Material;
}

// Static Mesh Payload를 역직렬화하고 참조 Material을 Asset Manager에서 해결한다.
UStaticMesh* FAssetBinaryLoader::LoadStaticMesh(const FAssetData& Asset, FAssetManager& AssetManager) const
{
	const FString& AssetPath = Asset.AssetPath;
	FAssetFileHeader AssetHeader = {};
	const TArray<uint8> Payload = LoadAssetPayload(Asset, EAssetType::StaticMesh, AssetHeader);
	if (Payload.empty() ||
		(AssetHeader.PayloadVersion != FStaticMeshPayloadHeader::CurrentVersion &&
		 AssetHeader.PayloadVersion != FStaticMeshPayloadHeader::LegacyCentimeterVersion))
	{
		return nullptr;
	}

	FMemoryReader Reader(Payload);
	FStaticMeshPayloadHeader Header = {};
	Reader << Header;
	if (Reader.HasError() || Header.VertexStride != sizeof(FStaticMeshVertex) || Header.LODCount == 0 ||
		Header.LODCount > FStaticMeshPayloadHeader::MaxLODCount || Header.MaterialCount > 65535)
	{
		return nullptr;
	}

	TArray<FStaticMaterial> Materials;
	Materials.reserve(Header.MaterialCount);
	for (uint32 Index = 0; Index < Header.MaterialCount; ++Index)
	{
		FString SlotName;
		FAssetId MaterialId;
		Reader << SlotName;
		Reader << MaterialId;

		if (Reader.HasError() || SlotName.empty())
		{
			return nullptr;
		}

		UMaterial* Material = MaterialId.IsValid() ? AssetManager.LoadMaterial(MaterialId) : nullptr;

		if (MaterialId.IsValid() && !Material)
		{
			KE_LOG(LogAssetBinaryLoader, Error, "Static Mesh Material을 불러오지 못했다. AssetPath={}, MaterialId={}", AssetPath, MaterialId.ToString());
			return nullptr;
		}

		Materials.push_back({ FName(SlotName), Material });
	}

	FStaticMesh MeshData;
	for (uint32 LODIndex = 0; LODIndex < Header.LODCount; ++LODIndex)
	{
		FStaticMeshLODPayloadHeader LODHeader = {};
		Reader << LODHeader;

		if (Reader.HasError() || LODHeader.VertexCount == 0 || LODHeader.SectionCount == 0 ||
			!Reader.CanSerialize(static_cast<int64>(LODHeader.VertexCount) * sizeof(FStaticMeshVertex)))
		{
			return nullptr;
		}

		TArray<FStaticMeshVertex> Vertices(LODHeader.VertexCount);
		Reader.Serialize(Vertices.data(), static_cast<int64>(Vertices.size() * sizeof(FStaticMeshVertex)));

		if (AssetHeader.PayloadVersion == FStaticMeshPayloadHeader::LegacyCentimeterVersion)
		{
			for (FStaticMeshVertex& Vertex : Vertices)
			{
				Vertex.Position *= 0.01f;
			}
		}

		if (Reader.HasError() || !Reader.CanSerialize(static_cast<int64>(LODHeader.IndexCount) * sizeof(uint32)))
		{
			return nullptr;
		}

		TArray<uint32> Indices(LODHeader.IndexCount);
		Reader.Serialize(Indices.data(), static_cast<int64>(Indices.size() * sizeof(uint32)));

		if (Reader.HasError() || !Reader.CanSerialize(static_cast<int64>(LODHeader.SectionCount) * sizeof(FStaticMeshSection)))
		{
			return nullptr;
		}

		TArray<FStaticMeshSection> Sections(LODHeader.SectionCount);
		Reader.Serialize(Sections.data(), static_cast<int64>(Sections.size() * sizeof(FStaticMeshSection)));

		if (Reader.HasError())
		{
			return nullptr;
		}

		for (uint32 Index : Indices)
		{
			if (Index >= Vertices.size())
			{
				return nullptr;
			}
		}

		for (const FStaticMeshSection& Section : Sections)
		{
			if (Section.FirstIndex > Indices.size() || Section.IndexCount > Indices.size() - Section.FirstIndex || Section.MaterialIndex >= Materials.size())
			{
				return nullptr;
			}
		}

		if (!MeshData.AddLOD(Vertices, Indices, Sections))
		{
			return nullptr;
		}
	}

	if (Reader.HasError() || Reader.CanSerialize(1))
	{
		return nullptr;
	}

	UStaticMesh* Mesh = NewObject<UStaticMesh>();
	if (!Mesh->Initialize(AssetHeader.AssetId, AssetPath, std::move(MeshData), std::move(Materials)))
	{
		GUObjectManager.Destroy(Mesh);
		return nullptr;
	}

	return Mesh;
}
