#include "TCEditorLib.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "PhysicsEngine/BodySetup.h"
// Exported by UnrealEd, header is private in 5.9
UNREALED_API int32 GenerateKDopAsSimpleCollision(class UStaticMesh* StaticMesh, const TArray<FVector>& dirs, bool bUpdate = true);
#include "ConvexDecompTool.h"
#include "Builders/CubeBuilder.h"
#include "ActorFactories/ActorFactory.h"
#include "Editor.h"
#include "Landscape.h"
#include "LandscapeGrassType.h"
#include "LandscapeInfo.h"
#include "LandscapeLayerInfoObject.h"
#include "LandscapeUtils.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "UObject/SavePackage.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "MeshDescription.h"
#include "ReferenceSkeleton.h"
#include "Serialization/MemoryReader.h"
#include "SkeletalMeshAttributes.h"
#include "StaticToSkeletalMeshConverter.h"
#include "Rendering/SkeletalMeshModel.h"
#include "Rendering/SkeletalMeshLODModel.h"
#include "StaticMeshResources.h"

bool UTCEditorLib::SetBoxes(UStaticMesh* Mesh, const TArray<FVector>& Centers, const TArray<FVector>& Sizes, const TArray<FRotator>& Rotations)
{
	if (!Mesh || Centers.Num() == 0 || Centers.Num() != Sizes.Num() || Centers.Num() != Rotations.Num()) return false;
	Mesh->Modify();
	Mesh->CreateBodySetup();
	UBodySetup* BS = Mesh->GetBodySetup();
	BS->Modify();
	BS->RemoveSimpleCollision();
	for (int32 i = 0; i < Centers.Num(); ++i)
	{
		FKBoxElem B;
		B.Center = Centers[i];
		B.Rotation = Rotations[i];
		B.X = FMath::Max(1.0, Sizes[i].X);
		B.Y = FMath::Max(1.0, Sizes[i].Y);
		B.Z = FMath::Max(1.0, Sizes[i].Z);
		BS->AggGeom.BoxElems.Add(B);
	}
	BS->CollisionTraceFlag = CTF_UseDefault;
	BS->bNeverNeedsCookedCollisionData = false;
	BS->InvalidatePhysicsData();
	BS->CreatePhysicsMeshes();
	Mesh->SetCustomizedCollision(true);
	Mesh->CreateNavCollision(true);
	Mesh->MarkPackageDirty();
	return true;
}

int32 UTCEditorLib::CountShapes(UStaticMesh* Mesh)
{
	return Mesh && Mesh->GetBodySetup() ? Mesh->GetBodySetup()->AggGeom.GetElementCount() : 0;
}

bool UTCEditorLib::FinishStaticMesh(UStaticMesh* Mesh, bool bNanite, const FString& Collision, bool bFoliage)
{
	if (!Mesh)
	{
		return false;
	}
	Mesh->Modify();
	FMeshNaniteSettings NS = Mesh->GetNaniteSettings();
	NS.bEnabled = bNanite;
	NS.ShapePreservation = bFoliage ? ENaniteShapePreservation::PreserveArea : ENaniteShapePreservation::None;
	Mesh->SetNaniteSettings(NS);

	Mesh->CreateBodySetup();
	UBodySetup* BS = Mesh->GetBodySetup();
	if (Collision != TEXT("ucx"))
	{
		BS->RemoveSimpleCollision();
		if (Collision == TEXT("box"))
		{
			const FBox B = Mesh->GetBoundingBox();
			FKBoxElem Box;
			Box.Center = B.GetCenter();
			const FVector S = B.GetSize();
			Box.X = FMath::Max(1.0, S.X);
			Box.Y = FMath::Max(1.0, S.Y);
			Box.Z = FMath::Max(1.0, S.Z);
			BS->AggGeom.BoxElems.Add(Box);
		}
		else if (Collision == TEXT("kdop"))
		{
			TArray<FVector> Dirs;
			for (int32 X = -1; X <= 1; ++X)
			{
				for (int32 Y = -1; Y <= 1; ++Y)
				{
					for (int32 Z = -1; Z <= 1; ++Z)
					{
						const int32 N = FMath::Abs(X) + FMath::Abs(Y) + FMath::Abs(Z);
						if (N == 1 || N == 2)
						{
							Dirs.Add(FVector(X, Y, Z).GetSafeNormal());
						}
					}
				}
			}
			GenerateKDopAsSimpleCollision(Mesh, Dirs);
		}
		else if (Collision.StartsWith(TEXT("convex")))
		{
			int32 Hulls = 6;
			FString L, R;
			if (Collision.Split(TEXT(":"), &L, &R))
			{
				Hulls = FCString::Atoi(*R);
			}
			const FStaticMeshLODResources& LOD = Mesh->GetRenderData()->LODResources[0];
			TArray<FVector3f> Verts;
			const int32 NumV = LOD.VertexBuffers.PositionVertexBuffer.GetNumVertices();
			for (int32 i = 0; i < NumV; ++i)
			{
				Verts.Add(LOD.VertexBuffers.PositionVertexBuffer.VertexPosition(i));
			}
			TArray<uint32> Idx;
			LOD.IndexBuffer.GetCopy(Idx);
			DecomposeMeshToHulls(BS, Verts, Idx, Hulls, 16, 100000);
		}
	}
	BS->CollisionTraceFlag = Collision == TEXT("complex") ? CTF_UseComplexAsSimple : CTF_UseSimpleAndComplex;
	BS->InvalidatePhysicsData();
	BS->CreatePhysicsMeshes();
	Mesh->PostEditChange();
	Mesh->MarkPackageDirty();
	return true;
}

bool UTCEditorLib::FinishSkeletalMesh(USkeletalMesh* Mesh, bool bNanite)
{
	if (!Mesh)
	{
		return false;
	}
	Mesh->Modify();
	FMeshNaniteSettings NS = Mesh->GetNaniteSettings();
	NS.bEnabled = bNanite;
	Mesh->SetNaniteSettings(NS);
	Mesh->PostEditChange();
	Mesh->MarkPackageDirty();
	return true;
}

bool UTCEditorLib::AddSocket(USkeletalMesh* Mesh, FName SocketName, FName BoneName, FVector Location, FRotator Rotation)
{
	if (!Mesh || Mesh->GetRefSkeleton().FindBoneIndex(BoneName) == INDEX_NONE)
	{
		return false;
	}
	if (USkeletalMeshSocket* Old = Mesh->FindSocket(SocketName))
	{
		Old->BoneName = BoneName;
		Old->RelativeLocation = Location;
		Old->RelativeRotation = Rotation;
		return true;
	}
	USkeletalMeshSocket* S = NewObject<USkeletalMeshSocket>(Mesh);
	S->SocketName = SocketName;
	S->BoneName = BoneName;
	S->RelativeLocation = Location;
	S->RelativeRotation = Rotation;
	Mesh->AddSocket(S, false);
	Mesh->MarkPackageDirty();
	return true;
}

bool UTCEditorLib::BuildLandscape(UMaterialInterface* Material, const FString& HeightFile, const TArray<FName>& LayerNames, const TArray<FString>& LayerFiles, const FString& HoleFile, int32 Resolution, float StepCm, float ZScale, bool bNanite)
{
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	TArray<uint8> Raw;
	if (!World || !FFileHelper::LoadFileToArray(Raw, *HeightFile) || Raw.Num() != Resolution * Resolution * 2)
	{
		UE_LOG(LogTemp, Error, TEXT("TCPY landscape: bad world or height file %s (%d bytes)"), *HeightFile, Raw.Num());
		return false;
	}
	TArray<uint16> Heights;
	Heights.SetNumUninitialized(Resolution * Resolution);
	FMemory::Memcpy(Heights.GetData(), Raw.GetData(), Raw.Num());

	TArray<FLandscapeImportLayerInfo> Layers;
	for (int32 i = 0; i < LayerNames.Num(); ++i)
	{
		FLandscapeImportLayerInfo& L = Layers.AddDefaulted_GetRef();
		L.LayerName = LayerNames[i];
		const FString Asset = LayerNames[i].ToString() + TEXT("_LayerInfo");
		ULandscapeLayerInfoObject* Info = LoadObject<ULandscapeLayerInfoObject>(nullptr, *FString::Printf(TEXT("/Game/Landscape/%s.%s"), *Asset, *Asset), nullptr, LOAD_Quiet | LOAD_NoWarn);
		if (!Info)
		{
			Info = UE::Landscape::CreateTargetLayerInfo(LayerNames[i], TEXT("/Game/Landscape"), Asset);
		}
		L.LayerInfo = Info;
		if (!FFileHelper::LoadFileToArray(L.LayerData, *LayerFiles[i]) || L.LayerData.Num() != Resolution * Resolution)
		{
			UE_LOG(LogTemp, Error, TEXT("TCPY landscape: bad layer file %s"), *LayerFiles[i]);
			return false;
		}
	}

	// stairwells: real holes in rendering, collision and navigation
	{
		FLandscapeImportLayerInfo& L = Layers.AddDefaulted_GetRef();
		L.LayerInfo = ALandscapeProxy::VisibilityLayer;
		L.LayerName = ALandscapeProxy::VisibilityLayer->GetLayerName();
		if (!FFileHelper::LoadFileToArray(L.LayerData, *HoleFile) || L.LayerData.Num() != Resolution * Resolution)
		{
			UE_LOG(LogTemp, Error, TEXT("TCPY landscape: bad hole file %s"), *HoleFile);
			return false;
		}
	}

	const float Half = (Resolution - 1) * StepCm * 0.5f;
	ALandscape* Land = World->SpawnActor<ALandscape>(FVector(-Half, -Half, 0), FRotator::ZeroRotator);
	Land->LandscapeMaterial = Material;
	Land->SetActorRelativeScale3D(FVector(StepCm, StepCm, ZScale));
	Land->StaticLightingLOD = 4;
	if (FBoolProperty* P = FindFProperty<FBoolProperty>(ALandscapeProxy::StaticClass(), TEXT("bEnableNanite")))
	{
		P->SetPropertyValue_InContainer(Land, bNanite);
	}
	TMap<FGuid, TArray<uint16>> HeightMap;
	HeightMap.Add(FGuid(), MoveTemp(Heights));
	TMap<FGuid, TArray<FLandscapeImportLayerInfo>> LayerMap;
	LayerMap.Add(FGuid(), Layers);
	Land->Import(FGuid::NewGuid(), 0, 0, Resolution - 1, Resolution - 1, 2, 63, HeightMap, TEXT(""), LayerMap, ELandscapeImportAlphamapType::Additive, TArrayView<const FLandscapeLayer>());
	ULandscapeInfo* Info = Land->GetLandscapeInfo();
	if (!Info)
	{
		return false;
	}
	Info->UpdateLayerInfoMap(Land);
	for (const FLandscapeImportLayerInfo& L : Layers)
	{
		if (!Land->HasTargetLayer(L.LayerName))
		{
			Land->AddTargetLayer(L.LayerName, FLandscapeTargetLayerSettings(L.LayerInfo));
		}
	}
	Land->SetActorLabel(TEXT("World"));
	Land->ForceUpdateLayersContent();
	if (bNanite)
	{
		Land->UpdateNaniteRepresentation(nullptr);
	}
	return true;
}

bool UTCEditorLib::AddNavVolume(FVector Center, FVector Extent)
{
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!World)
	{
		return false;
	}
	ANavMeshBoundsVolume* V = World->SpawnActor<ANavMeshBoundsVolume>(Center, FRotator::ZeroRotator);
	UCubeBuilder* B = NewObject<UCubeBuilder>();
	B->X = Extent.X * 2;
	B->Y = Extent.Y * 2;
	B->Z = Extent.Z * 2;
	UActorFactory::CreateBrushForVolumeActor(V, B);
	V->SetActorLocation(Center);
	return true;
}

bool UTCEditorLib::SetGrassVarieties(ULandscapeGrassType* Type, const TArray<UStaticMesh*>& Meshes, const TArray<float>& Density, const TArray<float>& CullStart, const TArray<float>& CullEnd, float MinScale, float MaxScale)
{
	if (!Type)
	{
		return false;
	}
	Type->GrassVarieties.Reset();
	for (int32 i = 0; i < Meshes.Num(); ++i)
	{
		FGrassVariety V;
		V.GrassMesh = Meshes[i];
		V.GrassDensity = FPerPlatformFloat(Density[i]);
		V.StartCullDistance = FPerPlatformInt(int32(CullStart[i]));
		V.EndCullDistance = FPerPlatformInt(int32(CullEnd[i]));
		V.Scaling = EGrassScaling::Uniform;
		V.ScaleX = FFloatInterval(MinScale, MaxScale);
		V.bUseGrid = true;
		V.PlacementJitter = 1.0f;
		V.RandomRotation = true;
		V.AlignToSurface = true;
		V.bCastDynamicShadow = i == 0;
		V.bReceivesDecals = false;
		Type->GrassVarieties.Add(V);
	}
	Type->PostEditChange();
	Type->MarkPackageDirty();
	return true;
}

// ------------------------------------------------------------------ people
static TArray<FTransform> ComponentRefPose(const FReferenceSkeleton& R)
{
	TArray<FTransform> Out = R.GetRefBonePose();
	for (int32 i = 0; i < Out.Num(); ++i)
	{
		const int32 P = R.GetParentIndex(i);
		if (P != INDEX_NONE)
		{
			Out[i] = Out[i] * Out[P];
		}
	}
	return Out;
}

bool UTCEditorLib::DumpSkeleton(USkeletalMesh* Mesh, const FString& File)
{
	if (!Mesh)
	{
		return false;
	}
	const FReferenceSkeleton& R = Mesh->GetRefSkeleton();
	const TArray<FTransform> C = ComponentRefPose(R);
	FString S = TEXT("[\n");
	for (int32 i = 0; i < C.Num(); ++i)
	{
		const FVector L = C[i].GetLocation();
		const FQuat Q = C[i].GetRotation();
		S += FString::Printf(TEXT("{\"name\":\"%s\",\"parent\":%d,\"loc\":[%.5f,%.5f,%.5f],\"rot\":[%.7f,%.7f,%.7f,%.7f]}%s\n"), *R.GetBoneName(i).ToString(), R.GetParentIndex(i), L.X, L.Y, L.Z, Q.X, Q.Y, Q.Z, Q.W, i + 1 < C.Num() ? TEXT(",") : TEXT(""));
	}
	S += TEXT("]\n");
	return FFileHelper::SaveStringToFile(S, *File);
}

namespace
{
	struct FBin
	{
		TArray<uint8> D;
		int64 P = 0;
		template <typename T> T Get() { T V; FMemory::Memcpy(&V, D.GetData() + P, sizeof(T)); P += sizeof(T); return V; }
		template <typename T> void Arr(TArray<T>& A, int32 N) { A.SetNumUninitialized(N); FMemory::Memcpy(A.GetData(), D.GetData() + P, int64(N) * sizeof(T)); P += int64(N) * sizeof(T); }
		FString Str() { const int32 N = Get<int32>(); TArray<ANSICHAR> C; Arr(C, N); C.Add(0); return FString(ANSI_TO_TCHAR(C.GetData())); }
	};
}

USkeletalMesh* UTCEditorLib::BuildSkeletalMesh(const FString& File, USkeletalMesh* Template, const FString& AssetPath, const FString& MaterialRoot)
{
	FBin B;
	if (!Template || !FFileHelper::LoadFileToArray(B.D, *File))
	{
		return nullptr;
	}
	const int32 NV = B.Get<int32>(), NT = B.Get<int32>(), NS = B.Get<int32>(), NB = B.Get<int32>();
	const FReferenceSkeleton& Ref = Template->GetRefSkeleton();
	TArray<int32> BoneMap;
	for (int32 i = 0; i < NB; ++i)
	{
		const FString N = B.Str();
		const int32 I = Ref.FindBoneIndex(FName(*N));
		if (I == INDEX_NONE)
		{
			UE_LOG(LogTemp, Error, TEXT("TCPY unknown bone %s"), *N);
		}
		BoneMap.Add(FMath::Max(0, I));
	}
	TArray<FSkeletalMaterial> Mats;
	TArray<FName> Slots;
	for (int32 i = 0; i < NS; ++i)
	{
		const FString N = B.Str();
		Slots.Add(FName(*N));
		UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s/MI_%s.MI_%s"), *MaterialRoot, *N, *N));
		if (!M)
		{
			UE_LOG(LogTemp, Warning, TEXT("TCPY missing material MI_%s"), *N);
		}
		Mats.Add(FSkeletalMaterial(M, FName(*N)));
	}
	TArray<FVector3f> Pos, Nrm;
	TArray<uint16> WI;
	TArray<float> WW;
	TArray<uint32> Tri;
	TArray<uint8> TS, Col;
	TArray<FVector2f> UV;
	B.Arr(Pos, NV);
	B.Arr(WI, NV * 4);
	B.Arr(WW, NV * 4);
	B.Arr(Tri, NT * 3);
	B.Arr(TS, NT);
	B.Arr(Nrm, NT * 3);
	B.Arr(UV, NT * 3);
	B.Arr(Col, NT * 3 * 4);

	FMeshDescription MD;
	FSkeletalMeshAttributes A(MD);
	A.Register();
	MD.ReserveNewVertices(NV);
	MD.ReserveNewVertexInstances(NT * 3);
	MD.ReserveNewTriangles(NT);
	auto VP = A.GetVertexPositions();
	auto VN = A.GetVertexInstanceNormals();
	auto VU = A.GetVertexInstanceUVs();
	auto VC = A.GetVertexInstanceColors();
	auto PS = A.GetPolygonGroupMaterialSlotNames();
	FSkinWeightsVertexAttributesRef SW = A.GetVertexSkinWeights();
	for (int32 i = 0; i < NV; ++i)
	{
		const FVertexID V = MD.CreateVertex();
		VP[V] = Pos[i];
		TArray<UE::AnimationCore::FBoneWeight> W;
		for (int32 k = 0; k < 4; ++k)
		{
			if (WW[i * 4 + k] > 0.001f)
			{
				W.Add(UE::AnimationCore::FBoneWeight(FBoneIndexType(BoneMap[WI[i * 4 + k]]), WW[i * 4 + k]));
			}
		}
		if (W.Num() == 0)
		{
			W.Add(UE::AnimationCore::FBoneWeight(FBoneIndexType(0), 1.f));
		}
		SW.Set(V, W);
	}
	TArray<FPolygonGroupID> G;
	for (int32 i = 0; i < NS; ++i)
	{
		const FPolygonGroupID P = MD.CreatePolygonGroup();
		PS[P] = Slots[i];
		G.Add(P);
	}
	for (int32 t = 0; t < NT; ++t)
	{
		FVertexInstanceID I[3];
		for (int32 k = 0; k < 3; ++k)
		{
			const int32 c = t * 3 + k;
			I[k] = MD.CreateVertexInstance(FVertexID(Tri[c]));
			VN[I[k]] = Nrm[c];
			VU.Set(I[k], 0, UV[c]);
			VC[I[k]] = FVector4f(Col[c * 4] / 255.f, Col[c * 4 + 1] / 255.f, Col[c * 4 + 2] / 255.f, 1.f);
		}
		MD.CreateTriangle(G[TS[t]], {I[0], I[1], I[2]});
	}

	FString Name;
	AssetPath.Split(TEXT("/"), nullptr, &Name, ESearchCase::CaseSensitive, ESearchDir::FromEnd);
	UPackage* Pkg = CreatePackage(*AssetPath);
	Pkg->FullyLoad();
	USkeletalMesh* SM = LoadObject<USkeletalMesh>(Pkg, *Name, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (SM)
	{
		SM->PreEditChange(nullptr);
		FSkeletalMeshModel* IR = SM->GetImportedModel();
		IR->EmptyOriginalReductionSourceMeshData();
		IR->LODModels.Empty();
		IR->InlineReductionCacheDatas.Empty();
		SM->SetNumSourceModels(0);
		SM->GetMaterials().Empty();
		SM->GetRefSkeleton().Empty();
		SM->SetSkeleton(nullptr);
		SM->ReleaseResources();
		SM->InvalidateDeriveDataCacheGUID();
	}
	else
	{
		SM = NewObject<USkeletalMesh>(Pkg, FName(*Name), RF_Public | RF_Standalone);
		FAssetRegistryModule::AssetCreated(SM);
	}
	FMeshNaniteSettings NS2;
	NS2.bEnabled = true;
	SM->NaniteSettings = NS2;
	SM->SetSupportRayTracing(false);                                    // otherwise every body goes through the skin cache each frame
	FStaticToSkeletalMeshConverter::FInitializationParams Prm;
	Prm.Materials = Mats;
	Prm.bRecomputeNormals = false;
	Prm.bRecomputeTangents = true;
	TArray<const FMeshDescription*> MDs = {&MD};
	if (!FStaticToSkeletalMeshConverter::InitializeSkeletalMeshFromMeshDescriptions(SM, MDs, Ref, Prm))
	{
		UE_LOG(LogTemp, Error, TEXT("TCPY skeletal build failed %s"), *AssetPath);
		return nullptr;
	}
	SM->SetSkeleton(Template->GetSkeleton());
	SM->GetSkeleton()->MergeAllBonesToBoneTree(SM);
	SM->SetPhysicsAsset(Template->GetPhysicsAsset());
	SM->PostEditChange();
	Pkg->MarkPackageDirty();
	return SM;
}

UAnimSequence* UTCEditorLib::BuildAnimation(const FString& File, USkeletalMesh* Template, const FString& AssetPath)
{
	FBin B;
	if (!Template || !FFileHelper::LoadFileToArray(B.D, *File))
	{
		return nullptr;
	}
	const int32 NF = B.Get<int32>(), Fps = B.Get<int32>(), NB = B.Get<int32>();
	const FReferenceSkeleton& Ref = Template->GetRefSkeleton();
	const TArray<FTransform> RefC = ComponentRefPose(Ref);
	TArray<int32> Map;
	for (int32 i = 0; i < NB; ++i)
	{
		Map.Add(Ref.FindBoneIndex(FName(*B.Str())));
	}
	TArray<FQuat4f> Rot;
	TArray<FVector3f> Pelvis;
	B.Arr(Rot, NF * NB);
	B.Arr(Pelvis, NF);

	FString Name;
	AssetPath.Split(TEXT("/"), nullptr, &Name, ESearchCase::CaseSensitive, ESearchDir::FromEnd);
	UPackage* Pkg = CreatePackage(*AssetPath);
	Pkg->FullyLoad();
	UAnimSequence* S = LoadObject<UAnimSequence>(Pkg, *Name, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!S)
	{
		S = NewObject<UAnimSequence>(Pkg, FName(*Name), RF_Public | RF_Standalone);
		FAssetRegistryModule::AssetCreated(S);
	}
	S->SetSkeleton(Template->GetSkeleton());
	S->SetPreviewMesh(Template);
	IAnimationDataController& C = S->GetController();
	C.OpenBracket(FText::FromString(TEXT("TC")), false);
	C.InitializeModel();
	C.RemoveAllBoneTracks(false);
	C.SetFrameRate(FFrameRate(Fps, 1), false);
	C.SetNumberOfFrames(FFrameNumber(NF - 1), false);
	const int32 PelvisI = Ref.FindBoneIndex(TEXT("pelvis"));

	const int32 N = RefC.Num();
	TArray<TArray<FVector>> KP;
	TArray<TArray<FQuat>> KR;
	KP.SetNum(N);
	KR.SetNum(N);
	for (int32 f = 0; f < NF; ++f)
	{
		TArray<FQuat> Q;
		Q.SetNum(N);
		TArray<FQuat> Delta;
		Delta.SetNum(N);
		TBitArray<> Has(false, N);
		for (int32 b = 0; b < NB; ++b)
		{
			if (Map[b] != INDEX_NONE)
			{
				Delta[Map[b]] = FQuat(Rot[f * NB + b]).GetNormalized();
				Has[Map[b]] = true;
			}
		}
		for (int32 i = 0; i < N; ++i)
		{
			const int32 P = Ref.GetParentIndex(i);
			if (!Has[i])
			{
				Delta[i] = P != INDEX_NONE ? Delta[P] : FQuat::Identity;
			}
			Q[i] = Delta[i] * RefC[i].GetRotation();
			const FQuat L = P != INDEX_NONE ? Q[P].Inverse() * Q[i] : Q[i];
			FVector T = Ref.GetRefBonePose()[i].GetLocation();
			if (i == PelvisI)
			{
				const FVector Comp = RefC[i].GetLocation() + FVector(Pelvis[f]);
				T = P != INDEX_NONE ? Q[P].Inverse().RotateVector(Comp - RefC[P].GetLocation()) : Comp;
			}
			KR[i].Add(L.GetNormalized());
			KP[i].Add(T);
		}
	}
	for (int32 i = 0; i < N; ++i)
	{
		TArray<FVector> Sc;
		Sc.Init(FVector::OneVector, NF);
		for (int32 f = 1; f < NF; ++f)
		{
			KR[i][f].EnforceShortestArcWith(KR[i][f - 1]);
		}
		const FName BN = Ref.GetBoneName(i);
		C.AddBoneCurve(BN, false);
		C.SetBoneTrackKeys(BN, KP[i], KR[i], Sc, false);
	}
	C.NotifyPopulated();
	C.CloseBracket(false);
	S->PostEditChange();
	Pkg->MarkPackageDirty();
	return S;
}

bool UTCEditorLib::DumpPose(UAnimSequence* Anim, float Time, USkeletalMesh* Mesh, const FString& File)
{
	if (!Anim || !Mesh)
	{
		return false;
	}
	const FReferenceSkeleton& R = Mesh->GetRefSkeleton();
	const USkeleton* Sk = Mesh->GetSkeleton();
	TArray<FTransform> L = R.GetRefBonePose();
	const IAnimationDataModel* DM = Anim->GetDataModel();
	const FFrameTime FT(FFrameNumber(FMath::Clamp(FMath::RoundToInt32(Time * DM->GetFrameRate().AsDecimal()), 0, int32(DM->GetNumberOfFrames()))));
	for (int32 i = 0; i < L.Num(); ++i)
	{
		const FName N = R.GetBoneName(i);
		if (DM->IsValidBoneTrackName(N))
		{
			const FTransform T = DM->EvaluateBoneTrackTransform(N, FT, EAnimInterpolationType::Step);
			L[i].SetRotation(T.GetRotation());
			if (N == TEXT("pelvis") || N == TEXT("root"))
			{
				L[i].SetLocation(T.GetLocation());
			}
		}
		const int32 P = R.GetParentIndex(i);
		if (P != INDEX_NONE)
		{
			L[i] = L[i] * L[P];
		}
	}
	FString S = TEXT("[\n");
	for (int32 i = 0; i < L.Num(); ++i)
	{
		const FVector P = L[i].GetLocation();
		const FQuat Q = L[i].GetRotation();
		S += FString::Printf(TEXT("{\"name\":\"%s\",\"parent\":%d,\"loc\":[%.5f,%.5f,%.5f],\"rot\":[%.7f,%.7f,%.7f,%.7f]}%s\n"), *R.GetBoneName(i).ToString(), R.GetParentIndex(i), P.X, P.Y, P.Z, Q.X, Q.Y, Q.Z, Q.W, i + 1 < L.Num() ? TEXT(",") : TEXT(""));
	}
	S += TEXT("]\n");
	return FFileHelper::SaveStringToFile(S, *File);
}
