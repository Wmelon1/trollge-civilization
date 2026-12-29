#include "TCTerrain.h"
#include "TrollgeCivilization.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

UTCTerrain* UTCTerrain::Get(const UObject* Ctx)
{
	const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr;
	UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UTCTerrain>() : nullptr;
}

void UTCTerrain::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const FString Dir = FPaths::ProjectContentDir() / TEXT("Data/");
	TArray<uint8> Raw;
	if (FFileHelper::LoadFileToArray(Raw, *(Dir + TEXT("height_2m.bin"))) && Raw.Num() == Grid2 * Grid2 * 2)
	{
		H.SetNumUninitialized(Grid2 * Grid2);
		FMemory::Memcpy(H.GetData(), Raw.GetData(), Raw.Num());
		bLoaded = true;
	}
	FFileHelper::LoadFileToArray(ForestMap, *(Dir + TEXT("forest_8m.bin")));
	FFileHelper::LoadFileToArray(ClearMap, *(Dir + TEXT("clear_8m.bin")));
	FString Json;
	TSharedPtr<FJsonObject> Root;
	if (FFileHelper::LoadFileToString(Json, *(Dir + TEXT("world.json"))) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Root) && Root.IsValid())
	{
		for (const TSharedPtr<FJsonValue>& V : Root->GetArrayField(TEXT("sites")))
		{
			const TSharedPtr<FJsonObject> O = V->AsObject();
			FTCSiteDef& S = Sites.AddDefaulted_GetRef();
			S.Name = O->GetStringField(TEXT("name"));
			S.Type = O->GetStringField(TEXT("type"));
			S.Specialty = O->GetStringField(TEXT("spec"));
			S.Location = FVector(O->GetNumberField(TEXT("x")), O->GetNumberField(TEXT("y")), O->GetNumberField(TEXT("z"))) * 100.0;
			S.Radius = O->GetNumberField(TEXT("r")) * 100.f;
			S.Population = int32(O->GetNumberField(TEXT("pop")));
		}
		for (const TSharedPtr<FJsonValue>& V : Root->GetArrayField(TEXT("lakes")))
		{
			const TSharedPtr<FJsonObject> O = V->AsObject();
			FTCLakeDef& L = Lakes.AddDefaulted_GetRef();
			L.Location = FVector(O->GetNumberField(TEXT("x")), O->GetNumberField(TEXT("y")), O->GetNumberField(TEXT("z"))) * 100.0;
			L.Radius = O->GetNumberField(TEXT("r")) * 100.f;
		}
		for (const TSharedPtr<FJsonValue>& V : Root->GetArrayField(TEXT("roads")))
		{
			const TSharedPtr<FJsonObject> O = V->AsObject();
			FTCRoadDef& R = Roads.AddDefaulted_GetRef();
			R.A = int32(O->GetNumberField(TEXT("a")));
			R.B = int32(O->GetNumberField(TEXT("b")));
			R.bPaved = O->GetBoolField(TEXT("paved"));
			for (const TSharedPtr<FJsonValue>& P : O->GetArrayField(TEXT("pts")))
			{
				const TArray<TSharedPtr<FJsonValue>>& C = P->AsArray();
				R.Points.Add(FVector(C[0]->AsNumber(), C[1]->AsNumber(), C[2]->AsNumber()) * 100.0);
			}
		}
	}
	UE_LOG(LogTC, Display, TEXT("Terrain data: heights %s, %d sites, %d roads, %d lakes"), bLoaded ? TEXT("ok") : TEXT("MISSING"), Sites.Num(), Roads.Num(), Lakes.Num());
}

float UTCTerrain::Height(double X, double Y) const
{
	if (!bLoaded)
	{
		return 0.f;
	}
	const double GX = FMath::Clamp((X + TC::WorldHalf) / 200.0, 0.0, Grid2 - 1.001);
	const double GY = FMath::Clamp((Y + TC::WorldHalf) / 200.0, 0.0, Grid2 - 1.001);
	const int32 IX = int32(GX), IY = int32(GY);
	const float FX = float(GX - IX), FY = float(GY - IY);
	const uint16* P = H.GetData() + IY * Grid2 + IX;
	const float A = P[0], B = P[1], C = P[Grid2], D = P[Grid2 + 1];
	// landscape quads split from (0,0) to (1,1)
	const float V = FX >= FY ? A + (B - A) * FX + (D - B) * FY : A + (C - A) * FY + (D - C) * FX;
	return (V - 32768.f) * (100.f / 128.f);
}

FVector UTCTerrain::Normal(double X, double Y) const
{
	const float L = Height(X - 150, Y), R = Height(X + 150, Y), U = Height(X, Y - 150), D = Height(X, Y + 150);
	return FVector(L - R, U - D, 300.f).GetSafeNormal();
}

float UTCTerrain::Slope(double X, double Y) const
{
	const FVector N = Normal(X, Y);
	return FMath::Sqrt(FMath::Max(0.0, 1.0 - N.Z * N.Z)) / FMath::Max(0.05, N.Z);
}

float UTCTerrain::Sample8(const TArray<uint8>& M, double X, double Y) const
{
	if (M.Num() != Grid8 * Grid8)
	{
		return 0.f;
	}
	const int32 IX = FMath::Clamp(int32((X + TC::WorldHalf) / 800.0), 0, Grid8 - 1);
	const int32 IY = FMath::Clamp(int32((Y + TC::WorldHalf) / 800.0), 0, Grid8 - 1);
	return M[IY * Grid8 + IX] / 255.f;
}

bool UTCTerrain::InLake(double X, double Y, float* OutSurface) const
{
	for (const FTCLakeDef& L : Lakes)
	{
		if (FMath::Square(X - L.Location.X) + FMath::Square(Y - L.Location.Y) < FMath::Square(double(L.Radius)) && Height(X, Y) < L.Location.Z)
		{
			if (OutSurface)
			{
				*OutSurface = L.Location.Z;
			}
			return true;
		}
	}
	return false;
}

TArray<FVector> UTCTerrain::RoadRoute(int32 From, int32 To) const
{
	// breadth-first over the site graph is enough for a dozen nodes; weight by length via simple relaxation
	const int32 N = Sites.Num();
	TArray<double> Dist;
	TArray<int32> Prev;
	Dist.Init(1e18, N);
	Prev.Init(INDEX_NONE, N);
	if (!Sites.IsValidIndex(From) || !Sites.IsValidIndex(To))
	{
		return {};
	}
	Dist[From] = 0;
	for (int32 Pass = 0; Pass < N; ++Pass)
	{
		for (int32 r = 0; r < Roads.Num(); ++r)
		{
			const FTCRoadDef& R = Roads[r];
			const double L = R.Points.Num() * 1800.0;
			if (Dist[R.A] + L < Dist[R.B]) { Dist[R.B] = Dist[R.A] + L; Prev[R.B] = r; }
			if (Dist[R.B] + L < Dist[R.A]) { Dist[R.A] = Dist[R.B] + L; Prev[R.A] = r; }
		}
	}
	TArray<FVector> Out;
	int32 Cur = To;
	while (Cur != From && Prev[Cur] != INDEX_NONE)
	{
		const FTCRoadDef& R = Roads[Prev[Cur]];
		TArray<FVector> Seg = R.Points;
		if (R.A == Cur)
		{
			Out.Append(Seg);
			Cur = R.B;
		}
		else
		{
			Algo::Reverse(Seg);
			Out.Append(Seg);
			Cur = R.A;
		}
	}
	Algo::Reverse(Out);
	return Cur == From ? Out : TArray<FVector>();
}

FVector UTCTerrain::NearestRoadPoint(const FVector& P) const
{
	FVector Best = P;
	double BD = 1e18;
	for (const FTCRoadDef& R : Roads)
	{
		for (const FVector& Q : R.Points)
		{
			const double D = FVector::DistSquaredXY(P, Q);
			if (D < BD)
			{
				BD = D;
				Best = Q;
			}
		}
	}
	return Best;
}

bool UTCTerrain::Raycast(const FVector& Start, const FVector& End, FVector& Out) const
{
	const FVector D = End - Start;
	const double L = D.Size();
	const FVector U = L > 1 ? D / L : FVector::ZeroVector;
	double T = 0;
	double Prev = 0;
	while (T <= L)
	{
		const FVector P = Start + U * T;
		const double Gap = P.Z - Height(P.X, P.Y);
		if (Gap < 0)
		{
			double A = Prev, B = T;
			for (int32 i = 0; i < 8; ++i)
			{
				const double M = (A + B) * 0.5;
				const FVector Q = Start + U * M;
				(Q.Z < Height(Q.X, Q.Y) ? B : A) = M;
			}
			Out = Start + U * B;
			return true;
		}
		Prev = T;
		T += FMath::Clamp(Gap * 0.6, 120.0, 4000.0);
	}
	return false;
}
