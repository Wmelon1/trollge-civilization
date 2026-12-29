#include "TCLayout.h"
#include "TCCatalog.h"

namespace TCPlan
{
	namespace
	{
		constexpr double C = TC::Cell;
		constexpr double H = TC::Storey;

		FTCRoom R(ETCRoom T, int32 F, int32 X, int32 Y, int32 W, int32 Hh)
		{
			FTCRoom Q;
			Q.Type = T; Q.Floor = int8(F); Q.X = int16(X); Q.Y = int16(Y); Q.W = uint8(W); Q.H = uint8(Hh);
			return Q;
		}

		const TCHAR* FloorMat(ETCRoom T, int32 F)
		{
			using E = ETCRoom;
			switch (T)
			{
			case E::Lobby: case E::Corridor: return F < 0 ? TEXT("Concrete") : TEXT("Tile");
			case E::Lab: case E::Infirmary: case E::Restroom: case E::Cafeteria: return TEXT("TileWhite");
			case E::Workshop: case E::Garage: case E::Storage: case E::Bunker: return TEXT("Concrete");
			case E::ServerRoom: case E::Containment: case E::PowerPlant: case E::WaterPlant: case E::SuperweaponLab: case E::Armory: return TEXT("MetalPlate");
			case E::Hydroponics: return TEXT("ConcreteDark");
			case E::Recreation: case E::Counseling: case E::Dormitory: return TEXT("WoodFloor");
			case E::Command: case E::Meeting: return TEXT("CarpetB");
			default: return nullptr;                                  // carpet
			}
		}
		bool GlassFront(ETCRoom T)
		{
			using E = ETCRoom;
			return T == E::OpenOffice || T == E::Meeting || T == E::Command || T == E::Lab || T == E::Cafeteria || T == E::Recreation;
		}
		FLinearColor LampColor(ETCRoom T)
		{
			using E = ETCRoom;
			switch (T)
			{
			case E::Lab: case E::Infirmary: case E::ServerRoom: return FLinearColor(.86f, .95f, 1.f);
			case E::Hydroponics: return FLinearColor(.80f, .42f, 1.f);
			case E::Containment: case E::SuperweaponLab: return FLinearColor(.62f, .90f, 1.f);
			case E::Recreation: case E::Counseling: case E::Lobby: case E::Cafeteria: return FLinearColor(1.f, .86f, .68f);
			case E::Bunker: case E::PowerPlant: case E::Workshop: case E::Garage: return FLinearColor(1.f, .84f, .62f);
			case E::Command: return FLinearColor(.80f, .88f, 1.f);
			default: return FLinearColor(1.f, .94f, .86f);
			}
		}

		struct FWall
		{
			FVector2D P, N;
			/** 0 solid, 1 window, 2 glass, 3 door, 4 open */
			uint8 Kind = 0;
			double Off = 7.0;
		};

		/** Furnishes one room on a 25 cm occupancy grid. */
		struct FBuilder
		{
			FTCLayout& L;
			const FTCRoom& Rm;
			FRandomStream Rng;
			double Z, X0, Y0, X1, Y1;
			int32 NX, NY;
			TArray<uint8> Occ;
			TArray<FWall> Walls;

			FBuilder(FTCLayout& InL, const FTCRoom& InR, int32 Seed) : L(InL), Rm(InR), Rng(Seed)
			{
				Z = Rm.Floor * H;
				X0 = Rm.X * C; Y0 = Rm.Y * C; X1 = X0 + Rm.W * C; Y1 = Y0 + Rm.H * C;
				NX = Rm.W * 16; NY = Rm.H * 16;
				Occ.Init(0, NX * NY);
			}
			double CX() const { return (X0 + X1) * .5; }
			double CY() const { return (Y0 + Y1) * .5; }
			static void Ext(float Yaw, double& Hx, double& Hy)
			{
				const double A = FMath::Abs(FMath::Cos(FMath::DegreesToRadians(Yaw))), B = FMath::Abs(FMath::Sin(FMath::DegreesToRadians(Yaw)));
				const double X = Hx * A + Hy * B, Y = Hx * B + Hy * A;
				Hx = X; Hy = Y;
			}
			bool Free(double X, double Y, double Hx, double Hy, float Yaw, double Pad = 0) const
			{
				Ext(Yaw, Hx, Hy);
				if (X - Hx < X0 + 4 || X + Hx > X1 - 4 || Y - Hy < Y0 + 4 || Y + Hy > Y1 - 4)
				{
					return false;
				}
				Hx += Pad; Hy += Pad;
				const int32 A0 = FMath::Max(0, FMath::FloorToInt32((X - Hx - X0 + 1) / 25)), A1 = FMath::Min(NX - 1, FMath::FloorToInt32((X + Hx - X0 - 1) / 25));
				const int32 B0 = FMath::Max(0, FMath::FloorToInt32((Y - Hy - Y0 + 1) / 25)), B1 = FMath::Min(NY - 1, FMath::FloorToInt32((Y + Hy - Y0 - 1) / 25));
				for (int32 b = B0; b <= B1; ++b)
				{
					for (int32 a = A0; a <= A1; ++a)
					{
						if (Occ[b * NX + a]) return false;
					}
				}
				return true;
			}
			void Block(double X, double Y, double Hx, double Hy, float Yaw = 0, uint8 V = 1)
			{
				Ext(Yaw, Hx, Hy);
				const int32 A0 = FMath::Max(0, FMath::FloorToInt32((X - Hx - X0 + 1) / 25)), A1 = FMath::Min(NX - 1, FMath::FloorToInt32((X + Hx - X0 - 1) / 25));
				const int32 B0 = FMath::Max(0, FMath::FloorToInt32((Y - Hy - Y0 + 1) / 25)), B1 = FMath::Min(NY - 1, FMath::FloorToInt32((Y + Hy - Y0 - 1) / 25));
				for (int32 b = B0; b <= B1; ++b)
				{
					for (int32 a = A0; a <= A1; ++a)
					{
						Occ[b * NX + a] = V;
					}
				}
			}
			void Put(const TCHAR* Mesh, double X, double Y, float Yaw, double Up = 0, uint8 Kind = 1, float Scale = 1.f)
			{
				FTCPiece& P = L.Pieces.AddDefaulted_GetRef();
				P.Mesh = Mesh;
				P.T = FTransform(FRotator(0, Yaw, 0), FVector(X, Y, Z + Up), FVector(Scale));
				P.Floor = Rm.Floor;
				P.Kind = Kind;
			}
			/** Places when free; Hx/Hy are half extents of the unrotated mesh. */
			bool Try(const TCHAR* Mesh, double X, double Y, float Yaw, double Hx, double Hy, double Pad = 0, uint8 Kind = 1)
			{
				if (!Free(X, Y, Hx, Hy, Yaw, Pad)) return false;
				Block(X, Y, Hx, Hy, Yaw);
				Put(Mesh, X, Y, Yaw, 0, Kind);
				return true;
			}
			static FVector2D Rot(double X, double Y, float Yaw)
			{
				const double A = FMath::DegreesToRadians(Yaw);
				return FVector2D(X * FMath::Cos(A) - Y * FMath::Sin(A), X * FMath::Sin(A) + Y * FMath::Cos(A));
			}
			/** Local offset (ox, oy) in the furniture's frame; FaceYaw relative to it. */
			void Spot(ETCSpot T, double X, double Y, float Yaw, double Ox, double Oy, float FaceYaw, const TCHAR* Anim, double Up = 0, double Ex = 0, double Ey = 0)
			{
				FTCSpotDef& S = L.Spots.AddDefaulted_GetRef();
				const FVector2D O = Rot(Ox, Oy, Yaw), E = Rot(Ex, Ey, Yaw);
				S.Type = T;
				S.P = FVector(X + O.X, Y + O.Y, Z + Up);
				S.Entry = FVector(X + O.X + E.X, Y + O.Y + E.Y, Z);
				S.Yaw = FRotator::NormalizeAxis(Yaw + FaceYaw);
				S.Anim = Anim;
				S.Room = Rm.Id;
				S.RoomType = Rm.Type;
				S.Floor = Rm.Floor;
			}
			void Use(ETCUse T, double X, double Y, double Up, float Radius = 100.f)
			{
				L.Uses.Add({T, FVector(X, Y, Z + Up), Radius, Rm.Id});
			}
			/** Finds room along a wall for something Depth deep and Width wide with its back to the wall. */
			bool WallPos(double Depth, double Width, bool bLow, double Clear, double& X, double& Y, float& Yaw, int32 From = -1)
			{
				if (Walls.Num() == 0) return false;
				const int32 S0 = From >= 0 ? From : Rng.RandRange(0, Walls.Num() - 1);
				for (int32 k = 0; k < Walls.Num(); ++k)
				{
					const FWall& W = Walls[(S0 + k) % Walls.Num()];
					if (W.Kind >= 3 || (W.Kind == 2 && !bLow) || (W.Kind == 1 && !bLow)) continue;
					const FVector2D T(-W.N.Y, W.N.X);
					Yaw = FMath::RadiansToDegrees(FMath::Atan2(W.N.Y, W.N.X));
					const double Off = W.Off + (W.Kind == 1 ? 20.0 : 0.0) + Depth * .5 + 2.0;
					for (double S = -C * .5 + Width * .5; S <= C * .5 + 1; S += 25.0)
					{
						const FVector2D P = W.P + T * S + W.N * Off;
						if (Free(P.X, P.Y, Depth * .5, Width * .5, Yaw) && (Clear <= 0 || Free(P.X + W.N.X * (Depth * .5 + Clear * .5), P.Y + W.N.Y * (Depth * .5 + Clear * .5), Clear * .5 - 1, Width * .5 - 5, Yaw)))
						{
							X = P.X; Y = P.Y;
							return true;
						}
					}
				}
				return false;
			}
			bool Wall(const TCHAR* Mesh, double Depth, double Width, bool bLow = false, double Clear = 70, double* OX = nullptr, double* OY = nullptr, float* OYaw = nullptr, int32 From = -1)
			{
				double X, Y;
				float Yaw;
				if (!WallPos(Depth, Width, bLow, Clear, X, Y, Yaw, From)) return false;
				Block(X, Y, Depth * .5, Width * .5, Yaw);
				Put(Mesh, X, Y, Yaw);
				if (OX) *OX = X;
				if (OY) *OY = Y;
				if (OYaw) *OYaw = Yaw;
				return true;
			}
			/** Flat things hung on a solid wall. */
			bool Hang(const TCHAR* Mesh, double Width, int32 From = -1)
			{
				const int32 S0 = From >= 0 ? From : Rng.RandRange(0, FMath::Max(0, Walls.Num() - 1));
				for (int32 k = 0; k < Walls.Num(); ++k)
				{
					FWall& W = Walls[(S0 + k) % Walls.Num()];
					if (W.Kind != 0) continue;
					const FVector2D T(-W.N.Y, W.N.X);
					const double S = Rng.FRandRange(-60, 60);
					const FVector2D P = W.P + T * S + W.N * (W.Off + .6);
					const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(W.N.Y, W.N.X));
					Put(Mesh, P.X, P.Y, Yaw, 0, 2);
					W.Kind = 5;                                       // taken for hanging and tall furniture
					return true;
				}
				return false;
			}
			void Posters(int32 N)
			{
				static const TCHAR* P[] = {TEXT("Furniture/SM_Fur_Poster0"), TEXT("Furniture/SM_Fur_Poster1"), TEXT("Furniture/SM_Fur_Poster2"), TEXT("Furniture/SM_Fur_Poster3"), TEXT("Furniture/SM_Fur_Poster4"), TEXT("Furniture/SM_Fur_Poster5"), TEXT("Furniture/SM_Fur_Poster6"), TEXT("Furniture/SM_Fur_Poster7"), TEXT("Furniture/SM_Fur_Poster8"), TEXT("Furniture/SM_Fur_Poster9"), TEXT("Furniture/SM_Fur_Poster10"), TEXT("Furniture/SM_Fur_Poster11")};
				for (int32 i = 0; i < N; ++i)
				{
					Hang(P[Rng.RandRange(0, 11)], 90);
				}
			}

			// ---- composite furniture
			bool Desk(double X, double Y, float Yaw, ETCSpot T = ETCSpot::Desk)
			{
				if (!Free(X + Rot(30, 0, Yaw).X, Y + Rot(30, 0, Yaw).Y, 75, 80, Yaw)) return false;
				Block(X + Rot(30, 0, Yaw).X, Y + Rot(30, 0, Yaw).Y, 75, 80, Yaw);
				Put(TEXT("Objects/SM_Obj_Computer"), X, Y, Yaw);
				const FVector2D Ch = Rot(72, 0, Yaw);
				Put(TEXT("Furniture/SM_Fur_OfficeChair"), X + Ch.X, Y + Ch.Y, Yaw + 180 + Rng.FRandRange(-12, 12), 0, 2);
				Spot(T, X, Y, Yaw, 72, 0, 180, TEXT("SitType"), 0, 55, 30);
				return true;
			}
			void Bunk(double X, double Y, float Yaw)
			{
				Put(TEXT("Objects/SM_Obj_Bed"), X, Y, Yaw);
				Spot(ETCSpot::Bed, X, Y, Yaw, 0, 0, 0, TEXT("Sleep"), 56, -60, -85);
				Spot(ETCSpot::Bed, X, Y, Yaw, 0, 0, 0, TEXT("Sleep"), 146, -60, -85);
			}
			int32 Beds(int32 Max)
			{
				int32 N = 0;
				for (; N < Max; ++N)
				{
					double X, Y;
					float Yaw;
					if (!WallPos(212, 104, true, 60, X, Y, Yaw, 0)) break;
					Block(X, Y, 106, 52, Yaw);
					Bunk(X, Y, Yaw + 180);
				}
				if (N > 0) Use(ETCUse::Sleep, L.Spots.Last().P.X, L.Spots.Last().P.Y, 60, 130);
				return N;
			}
			void Sofa(double X, double Y, float Yaw)
			{
				if (!Try(TEXT("Objects/SM_Obj_Couch"), X, Y, Yaw, 50, 108)) return;
				Spot(ETCSpot::Relax, X, Y, Yaw, 12, -43, 0, TEXT("SitIdle"), 0, 60, 0);
				Spot(ETCSpot::Relax, X, Y, Yaw, 12, 43, 0, TEXT("SitTalk"), 0, 60, 0);
			}
			void Table(double X, double Y, float Yaw)
			{
				if (!Try(TEXT("Furniture/SM_Fur_CafeteriaTable"), X, Y, Yaw, 92, 122)) return;
				for (int32 s = -1; s <= 1; s += 2)
				{
					for (int32 k = -1; k <= 1; ++k)
					{
						Spot(ETCSpot::Eat, X, Y, Yaw, s * 72, k * 80, s > 0 ? 180.f : 0.f, TEXT("SitEat"), 0, s * 45, 0);
					}
				}
			}
			void WallScreens(int32 From = -1)
			{
				Hang(TEXT("Furniture/SM_Fur_WallScreen"), 360, From);
			}

			// ---- rooms
			void Office()
			{
				const bool bAlongX = Rm.W >= Rm.H;
				const double SX = 290, SY = 200;
				for (double Y = Y0 + 150; Y < Y1 - 110; Y += bAlongX ? SY * 1.0 : SX)
				{
					for (double X = X0 + 150; X < X1 - 150; X += bAlongX ? SX : SY)
					{
						const int32 Row = FMath::RoundToInt32((Y - Y0) / SY);
						if (Row % 3 == 2) continue;                       // aisle
						const float Yaw = bAlongX ? (FMath::RoundToInt32((X - X0) / SX) % 2 ? 0.f : 180.f) : 90.f;
						Desk(X, Y, Yaw);
					}
				}
				Wall(TEXT("Furniture/SM_Fur_Printer"), 72, 70, true);
				for (int32 i = 0; i < 3; ++i) Wall(TEXT("Furniture/SM_Fur_FilingCabinet"), 66, 48, true, 40);
				Wall(TEXT("Furniture/SM_Fur_WaterCooler"), 40, 40, true, 50);
				Wall(TEXT("Furniture/SM_Fur_Bookshelf"), 34, 122);
				Wall(TEXT("Objects/SM_Obj_Plant"), 60, 60, true, 0);
				Wall(TEXT("Objects/SM_Obj_Plant"), 60, 60, true, 0);
				Wall(TEXT("Furniture/SM_Fur_TrashBin"), 36, 36, true, 0);
				Hang(TEXT("Furniture/SM_Fur_Whiteboard"), 220);
				Posters(2 + Rm.Area() / 8);
			}
			void Lab()
			{
				Wall(TEXT("Furniture/SM_Fur_FumeHood"), 92, 176, false, 100);
				if (Rm.Area() > 10) Wall(TEXT("Furniture/SM_Fur_FumeHood"), 92, 176, false, 100);
				WallScreens();
				double OX, OY;
				float OYaw;
				for (int32 i = 0; i < 1 + Rm.Area() / 8; ++i)
				{
					if (WallPos(150, 160, true, 40, OX, OY, OYaw)) { Desk(OX - Rot(30, 0, OYaw).X, OY - Rot(30, 0, OYaw).Y, OYaw, ETCSpot::Lab); Use(ETCUse::Research, OX, OY, 100, 130); }
				}
				for (double Y = Y0 + 210; Y < Y1 - 190; Y += 330)
				{
					for (double X = X0 + 200; X < X1 - 190; X += 330)
					{
						if (!Free(X, Y, 85, 105, 0, 60)) continue;
						Block(X, Y, 85, 105, 0);
						Put(TEXT("Objects/SM_Obj_LabBench"), X + 41, Y, 0);
						Put(TEXT("Objects/SM_Obj_LabBench"), X - 41, Y, 180);
						Spot(ETCSpot::Lab, X, Y, 0, 118, -30, 180, TEXT("Work"));
						Spot(ETCSpot::Lab, X, Y, 0, -118, 30, 0, TEXT("Work"));
						if (Rng.FRand() < .6f) Put(TEXT("Furniture/SM_Fur_Specimen"), X + 30, Y + Rng.FRandRange(-20, 50), 0, 92.5, 2);
					}
				}
				Wall(TEXT("Objects/SM_Obj_ServerRack"), 104, 68, false, 60);
				Wall(TEXT("Furniture/SM_Fur_ShelfBox"), 70, 208, false, 60);
				Hang(TEXT("Furniture/SM_Fur_Whiteboard"), 220);
				Posters(2);
			}
			void Servers()
			{
				double OX, OY;
				float OYaw;
				if (WallPos(150, 160, true, 20, OX, OY, OYaw)) Desk(OX - Rot(30, 0, OYaw).X, OY - Rot(30, 0, OYaw).Y, OYaw, ETCSpot::Lab);
				for (double X = X0 + 150; X < X1 - 90; X += 235)
				{
					for (double Y = Y0 + 130; Y < Y1 - 120; Y += 66)
					{
						Try(TEXT("Objects/SM_Obj_ServerRack"), X, Y, 0, 52, 33);
					}
				}
				Posters(1);
			}
			void Infirmary()
			{
				double X, Y;
				float Yaw;
				int32 N = 0;
				const int32 Want = 2 + Rm.Area() / 3;
				for (; N < Want; ++N)
				{
					if (!WallPos(218, 168, true, 70, X, Y, Yaw, 0)) break;
					Block(X, Y, 109, 84, Yaw);
					Put(TEXT("Furniture/SM_Fur_HospitalBed"), X, Y, Yaw);
					Spot(ETCSpot::Patient, X, Y, Yaw, 5, 0, 180, TEXT("Wounded"), 74, 60, 85);
					Spot(ETCSpot::Treat, X, Y, Yaw, -10, 88, -90, TEXT("Treat"));
				}
				if (Rm.Area() >= 12 && Try(TEXT("Furniture/SM_Fur_OpTable"), CX(), CY(), 0, 100, 100, 60))
				{
					Spot(ETCSpot::Treat, CX(), CY(), 0, 0, -78, 90, TEXT("Treat"));
				}
				double MX, MY;
				if (Wall(TEXT("Objects/SM_Obj_MedStation"), 62, 150, false, 80, &MX, &MY)) Use(ETCUse::Heal, MX, MY, 110, 130);
				if (WallPos(150, 160, true, 20, X, Y, Yaw)) Desk(X - Rot(30, 0, Yaw).X, Y - Rot(30, 0, Yaw).Y, Yaw, ETCSpot::Treat);
				Wall(TEXT("Furniture/SM_Fur_Sinks"), 60, 202, false, 60);
				Posters(2);
			}
			void Cafeteria()
			{
				double X, Y;
				float Yaw;
				int32 From = 0;
				for (int32 i = 0; i < Walls.Num(); ++i) if (Walls[i].Kind == 0) { From = i; break; }
				// the fridge comes first: Directors have to eat too
				if (Wall(TEXT("Furniture/SM_Fur_Fridge"), 84, 142, false, 90, &X, &Y, &Yaw, From) || Wall(TEXT("Furniture/SM_Fur_Fridge"), 84, 142, true, 90, &X, &Y, &Yaw, From)) Use(ETCUse::Eat, X, Y, 120, 130);
				for (int32 i = 0; i < 2; ++i)
				{
					if (Wall(TEXT("Objects/SM_Obj_Stove"), 96, 178, false, 110, &X, &Y, &Yaw, From)) Spot(ETCSpot::Cook, X, Y, Yaw, 92, -25, 180, TEXT("Cook"));
					if (Wall(TEXT("Furniture/SM_Fur_Counter"), 74, 204, false, 100, &X, &Y, &Yaw, From)) { Spot(ETCSpot::Cook, X, Y, Yaw, 78, 0, 180, TEXT("Cook")); Use(ETCUse::Drink, X, Y, 105, 110); }
				}
				Wall(TEXT("Furniture/SM_Fur_ShelfFood"), 58, 204, false, 60, nullptr, nullptr, nullptr, From);
				Wall(TEXT("Objects/SM_Obj_Vending"), 90, 100, false, 60);
				Wall(TEXT("Furniture/SM_Fur_WaterCooler"), 40, 40, true, 50);
				for (double Yy = Y0 + 230; Yy < Y1 - 150; Yy += 330)
				{
					for (double Xx = X0 + 200; Xx < X1 - 130; Xx += 300) if (Free(Xx, Yy, 92, 122, 0, 45)) Table(Xx, Yy, 0);
				}
				Posters(3);
			}
			void Dorm(bool bArmy)
			{
				Beds(1 + Rm.Area() * 2 / 3);
				if (bArmy)
				{
					double X, Y;
					for (int32 i = 0; i < 1 + Rm.Area() / 6; ++i) Wall(TEXT("Furniture/SM_Fur_Lockers"), 54, 154, false, 60);
					if (Wall(TEXT("Objects/SM_Obj_WeaponRack"), 62, 206, false, 80, &X, &Y)) Use(ETCUse::Loadout, X, Y, 110, 130);
					if (Free(CX(), CY(), 125, 105, 0, 50) && Rm.Area() >= 9)
					{
						Block(CX(), CY(), 125, 105);
						Put(TEXT("Furniture/SM_Fur_Weights"), CX(), CY(), 0);
						Spot(ETCSpot::Train, CX(), CY(), 0, 160, 0, 180, TEXT("Pushups"));
					}
					else if (Rm.Area() >= 6) Spot(ETCSpot::Train, CX(), CY(), 0, 0, 0, 0, TEXT("Pushups"));
				}
				else
				{
					if (Rm.Area() >= 9)
					{
						Put(TEXT("Furniture/SM_Fur_Rug"), CX(), CY(), Rm.W > Rm.H ? 90.f : 0.f, 0, 2);
						if (Try(TEXT("Furniture/SM_Fur_Armchair"), CX() - 90, CY(), 0, 42, 44, 10)) Spot(ETCSpot::Relax, CX() - 90, CY(), 0, 8, 0, 0, TEXT("SitIdle"), 0, 60, 0);
						if (Try(TEXT("Furniture/SM_Fur_Armchair"), CX() + 90, CY(), 180, 42, 44, 10)) Spot(ETCSpot::Relax, CX() + 90, CY(), 180, 8, 0, 0, TEXT("SitTalk"), 0, 60, 0);
						Try(TEXT("Furniture/SM_Fur_CoffeeTable"), CX(), CY(), 0, 32, 58);
					}
					Wall(TEXT("Furniture/SM_Fur_Lockers"), 54, 154, false, 60);
					Wall(TEXT("Furniture/SM_Fur_Bookshelf"), 34, 122);
					Wall(TEXT("Objects/SM_Obj_Plant"), 60, 60, true, 0);
				}
				Posters(3);
			}
			void Storage()
			{
				double X, Y;
				float Yaw;
				for (double Yy = Y0 + 190; Yy < Y1 - 120; Yy += 230)
				{
					for (double Xx = X0 + 230; Xx < X1 - 150; Xx += 260)
					{
						if (Free(Xx, Yy, 34, 104, 0, 60)) Try(Rng.FRand() < .5f ? TEXT("Furniture/SM_Fur_ShelfFood") : TEXT("Furniture/SM_Fur_ShelfBox"), Xx, Yy, 0, 34, 104);
					}
				}
				for (int32 i = 0; i < 2 + Rm.Area() / 2; ++i) Wall(i % 2 ? TEXT("Furniture/SM_Fur_ShelfFood") : TEXT("Furniture/SM_Fur_ShelfBox"), 70, 208, false, 70);
				if (WallPos(98, 98, true, 0, X, Y, Yaw)) { Block(X, Y, 49, 49); Put(TEXT("Objects/SM_Obj_Crate"), X, Y, 90.f * Rng.RandRange(0, 3)); }
				Wall(TEXT("Objects/SM_Obj_Barrel"), 62, 62, true, 0);
				Wall(TEXT("Objects/SM_Obj_Barrel"), 62, 62, true, 0);
			}
			void Armory()
			{
				double X, Y;
				float Yaw;
				for (int32 i = 0; i < 2 + Rm.Area() / 4; ++i) if (Wall(TEXT("Objects/SM_Obj_WeaponRack"), 62, 206, false, 90, &X, &Y)) Use(ETCUse::Loadout, X, Y, 110, 130);
				for (int32 i = 0; i < 2; ++i) if (Wall(TEXT("Objects/SM_Obj_AmmoCrate"), 74, 136, true, 80, &X, &Y)) Use(ETCUse::Ammo, X, Y, 60, 120);
				if (Wall(TEXT("Objects/SM_Obj_Workbench"), 90, 216, false, 100, &X, &Y, &Yaw)) Spot(ETCSpot::Bench, X, Y, Yaw, 88, 0, 180, TEXT("Repair"));
				Wall(TEXT("Furniture/SM_Fur_Lockers"), 54, 154, false, 60);
				Posters(1);
			}
			void Workshop()
			{
				double X, Y;
				float Yaw;
				for (int32 i = 0; i < 2 + Rm.Area() / 4; ++i) if (Wall(TEXT("Objects/SM_Obj_Workbench"), 90, 216, false, 110, &X, &Y, &Yaw)) Spot(ETCSpot::Bench, X, Y, Yaw, 88, 0, 180, TEXT("Repair"));
				for (double Yy = Y0 + 250; Yy < Y1 - 180; Yy += 330)
				{
					for (double Xx = X0 + 260; Xx < X1 - 200; Xx += 380)
					{
						if (!Free(Xx, Yy, 46, 108, 0, 100)) continue;
						Try(TEXT("Objects/SM_Obj_Workbench"), Xx, Yy, 0, 46, 108);
						Spot(ETCSpot::Bench, Xx, Yy, 0, 88, 0, 180, TEXT("Repair"));
					}
				}
				for (int32 i = 0; i < 2; ++i) Wall(TEXT("Furniture/SM_Fur_ShelfBox"), 70, 208, false, 60);
				Wall(TEXT("Objects/SM_Obj_Barrel"), 62, 62, true, 0);
				Wall(TEXT("Objects/SM_Obj_Generator"), 180, 110, true, 40);
				Posters(2);
			}
			void Recreation()
			{
				double X, Y;
				float Yaw;
				if (WallPos(48, 176, true, 220, X, Y, Yaw))
				{
					Block(X, Y, 24, 88, Yaw);
					Put(TEXT("Objects/SM_Obj_TV"), X, Y, Yaw);
					Use(ETCUse::Relax, X, Y, 100, 150);
					const FVector2D S = Rot(250, 0, Yaw), T = Rot(130, 0, Yaw);
					Put(TEXT("Furniture/SM_Fur_Rug"), X + T.X, Y + T.Y, Yaw, 0, 2);
					Sofa(X + S.X, Y + S.Y, Yaw + 180);
					Try(TEXT("Furniture/SM_Fur_CoffeeTable"), X + T.X * 1.15, Y + T.Y * 1.15, Yaw, 32, 58);
				}
				for (int32 i = 0; i < 1 + Rm.Area() / 14; ++i)
				{
					for (double Yy = Y0 + 200; Yy < Y1 - 190; Yy += 60)
					{
						bool bOk = false;
						for (double Xx = X0 + 230; Xx < X1 - 220; Xx += 60)
						{
							if (Free(Xx, Yy, 128, 70, 0, 95))
							{
								Try(TEXT("Furniture/SM_Fur_PoolTable"), Xx, Yy, 0, 128, 70);
								Spot(ETCSpot::Relax, Xx, Yy, 0, -40, 108, -90, TEXT("Think"));
								Spot(ETCSpot::Relax, Xx, Yy, 0, 60, -108, 90, TEXT("Talk"));
								bOk = true;
								break;
							}
						}
						if (bOk) break;
					}
				}
				for (int32 i = 0; i < 2; ++i) if (Wall(TEXT("Objects/SM_Obj_Arcade"), 90, 80, false, 90, &X, &Y, &Yaw)) Spot(ETCSpot::Relax, X, Y, Yaw, 82, 0, 180, TEXT("Console"));
				Wall(TEXT("Furniture/SM_Fur_Bookshelf"), 34, 122);
				Wall(TEXT("Objects/SM_Obj_Speaker"), 70, 90, true, 40);
				if (Wall(TEXT("Furniture/SM_Fur_Armchair"), 84, 88, true, 60, &X, &Y, &Yaw)) Spot(ETCSpot::Relax, X, Y, Yaw, 8, 0, 0, TEXT("SitIdle"), 0, 60, 0);
				Wall(TEXT("Objects/SM_Obj_Vending"), 90, 100, false, 60);
				Wall(TEXT("Objects/SM_Obj_Plant"), 60, 60, true, 0);
				Posters(4);
			}
			void Meeting()
			{
				const bool bX = Rm.W >= Rm.H;
				const float Yaw = bX ? 0.f : 90.f;
				if (Free(CX(), CY(), 178, 72, Yaw, 40))
				{
					Block(CX(), CY(), 178, 130, Yaw);
					Put(TEXT("Furniture/SM_Fur_ConferenceTable"), CX(), CY(), Yaw);
					for (int32 s = -1; s <= 1; s += 2)
					{
						for (int32 k = -1; k <= 1; ++k)
						{
							const FVector2D O = Rot(k * 105, s * 104, Yaw);
							Put(TEXT("Furniture/SM_Fur_OfficeChair"), CX() + O.X, CY() + O.Y, Yaw - s * 90.f, 0, 2);
							Spot(ETCSpot::Desk, CX(), CY(), Yaw, k * 105, s * 104, -s * 90.f, k ? TEXT("SitTalk") : TEXT("SitIdle"), 0, 0, s * 55);
						}
					}
				}
				WallScreens();
				Hang(TEXT("Furniture/SM_Fur_Whiteboard"), 220);
				Wall(TEXT("Furniture/SM_Fur_WaterCooler"), 40, 40, true, 50);
				Wall(TEXT("Objects/SM_Obj_Plant"), 60, 60, true, 0);
				Posters(2);
			}
			void Command()
			{
				const float Yaw = Rm.W >= Rm.H ? 90.f : 0.f;
				if (Free(CX(), CY(), 128, 188, Yaw, 60))
				{
					Block(CX(), CY(), 128, 188, Yaw);
					Put(TEXT("Furniture/SM_Fur_WarTable"), CX(), CY(), Yaw);
					Use(ETCUse::WarTable, CX(), CY(), 95, 260);
					for (int32 s = -1; s <= 1; s += 2)
					{
						Spot(ETCSpot::Command, CX(), CY(), Yaw, s * 165, -60, s > 0 ? 180.f : 0.f, s > 0 ? TEXT("Think") : TEXT("Point"));
						Spot(ETCSpot::Command, CX(), CY(), Yaw, s * 165, 90, s > 0 ? 180.f : 0.f, TEXT("CrossArms"));
					}
				}
				WallScreens(0);
				WallScreens();
				for (int32 i = 0; i < 2 + Rm.Area() / 6; ++i)
				{
					double X, Y;
					float Y2;
					if (WallPos(150, 160, true, 30, X, Y, Y2)) Desk(X - Rot(30, 0, Y2).X, Y - Rot(30, 0, Y2).Y, Y2, ETCSpot::Console);
				}
				Wall(TEXT("Objects/SM_Obj_Flag"), 60, 60, true, 0);
				Wall(TEXT("Objects/SM_Obj_ServerRack"), 104, 68, false, 60);
				Posters(2);
			}
			void Radio()
			{
				double X, Y;
				float Yaw;
				for (int32 i = 0; i < 1 + Rm.Area() / 6; ++i)
				{
					if (Wall(TEXT("Furniture/SM_Fur_RadioConsole"), 92, 194, false, 110, &X, &Y, &Yaw))
					{
						const FVector2D O = Rot(85, 0, Yaw);
						Put(TEXT("Furniture/SM_Fur_OfficeChair"), X + O.X, Y + O.Y, Yaw + 180, 0, 2);
						Spot(ETCSpot::Console, X, Y, Yaw, 85, 0, 180, TEXT("Radio"), 0, 55, 30);
						Use(ETCUse::Radio, X, Y, 110, 130);
					}
				}
				Wall(TEXT("Objects/SM_Obj_ServerRack"), 104, 68, false, 60);
				Wall(TEXT("Furniture/SM_Fur_FilingCabinet"), 66, 48, true, 40);
				Hang(TEXT("Furniture/SM_Fur_Clock"), 40);
				Posters(3);
			}
			void Restroom()
			{
				double X, Y;
				float Yaw;
				for (int32 i = 0; i < Rm.Area(); ++i)
				{
					if (Wall(TEXT("Furniture/SM_Fur_Toilet"), 154, 128, false, 80, &X, &Y, &Yaw, 0)) Spot(ETCSpot::Toilet, X, Y, Yaw, -14, 0, 0, TEXT("SitIdle"), 0, 110, 0);
				}
				if (Wall(TEXT("Furniture/SM_Fur_Sinks"), 60, 202, false, 70, &X, &Y)) Use(ETCUse::Drink, X, Y, 100, 120);
				Wall(TEXT("Furniture/SM_Fur_TrashBin"), 36, 36, true, 0);
			}
			void Containment()
			{
				for (double Y = Y0 + 200; Y < Y1 - 150; Y += 400)
				{
					for (double X = X0 + 200; X < X1 - 150; X += 400)
					{
						if (!Free(X, Y, 135, 115, 0, 30)) continue;
						Block(X, Y, 135, 115);
						Put(TEXT("Objects/SM_Obj_Cell"), X, Y, 0);
						L.Cells.Add(FVector(X, Y, Z + 36));
						Spot(ETCSpot::Lab, X, Y, 0, 185, 0, 180, TEXT("Clipboard"));
						Use(ETCUse::Specimen, X, Y, 130, 160);
					}
				}
				double X, Y;
				float Yaw;
				if (WallPos(150, 160, true, 20, X, Y, Yaw)) Desk(X - Rot(30, 0, Yaw).X, Y - Rot(30, 0, Yaw).Y, Yaw, ETCSpot::Lab);
				Posters(2);
			}
			void Hydro()
			{
				for (double X = X0 + 170; X < X1 - 60; X += 230)
				{
					for (double Y = Y0 + 210; Y < Y1 - 160; Y += 330)
					{
						if (!Free(X, Y, 44, 150, 0, 20)) continue;
						Block(X, Y, 44, 150);
						Put(TEXT("Furniture/SM_Fur_HydroRack"), X, Y, 0);
						Spot(ETCSpot::Grow, X, Y, 0, 85, 60, 180, TEXT("Work"));
						Spot(ETCSpot::Grow, X, Y, 0, 85, -70, 180, TEXT("Clipboard"));
					}
				}
			}
			void Power()
			{
				for (double Y = Y0 + 190; Y < Y1 - 160; Y += 380)
				{
					for (double X = X0 + 300; X < X1 - 270; X += 560)
					{
						if (!Free(X, Y, 245, 165, 0, 20)) continue;
						Block(X, Y, 245, 165);
						Put(TEXT("Furniture/SM_Fur_Turbine"), X, Y, 0);
						Spot(ETCSpot::Bench, X, Y, 0, 300, -55, 180, TEXT("Console"));
					}
				}
				Wall(TEXT("Objects/SM_Obj_Battery"), 100, 160, true, 40);
				double X, Y;
				float Yaw;
				if (WallPos(150, 160, true, 20, X, Y, Yaw)) Desk(X - Rot(30, 0, Yaw).X, Y - Rot(30, 0, Yaw).Y, Yaw, ETCSpot::Bench);
				Posters(2);
			}
			void Water()
			{
				for (double Y = Y0 + 200; Y < Y1 - 130; Y += 330)
				{
					for (double X = X0 + 200; X < X1 - 130; X += 330)
					{
						if (Try(TEXT("Furniture/SM_Fur_WaterPump"), X, Y, 0, 105, 105, 30)) Spot(ETCSpot::Bench, X, Y, 0, 150, 20, 180, TEXT("Repair"));
					}
				}
				Posters(1);
			}
			void Bunker()
			{
				Beds(1 + Rm.Area() / 3);
				for (int32 i = 0; i < 2; ++i) Wall(TEXT("Furniture/SM_Fur_ShelfFood"), 58, 204, false, 60);
				for (double Y = Y0 + 150; Y < Y1 - 120; Y += 130)
				{
					for (double X = X0 + 150; X < X1 - 120; X += 130)
					{
						if (Free(X, Y, 40, 40, 0)) Spot(ETCSpot::Shelter, X, Y, 90.f * Rng.RandRange(0, 3), 0, 0, 0, TEXT("Cower"));
					}
				}
				Posters(1);
			}
			void Super()
			{
				if (Free(CX(), CY(), 260, 260, 0, 60))
				{
					Block(CX(), CY(), 260, 260);
					Put(TEXT("Objects/SM_Obj_Reactor"), CX(), CY(), 0);
				}
				for (int32 i = 0; i < 2 + Rm.Area() / 6; ++i)
				{
					double X, Y;
					float Yaw;
					if (WallPos(150, 160, true, 30, X, Y, Yaw)) { Desk(X - Rot(30, 0, Yaw).X, Y - Rot(30, 0, Yaw).Y, Yaw, ETCSpot::Lab); Use(ETCUse::Research, X, Y, 100, 130); }
				}
				WallScreens();
				for (int32 i = 0; i < 3; ++i) Wall(TEXT("Objects/SM_Obj_ServerRack"), 104, 68, false, 60);
				Wall(TEXT("Objects/SM_Obj_LabBench"), 84, 204, true, 90);
				Posters(2);
			}
			void Counsel()
			{
				double X, Y;
				float Yaw;
				Put(TEXT("Furniture/SM_Fur_Rug"), CX(), CY(), 0, 0, 2);
				if (Try(TEXT("Furniture/SM_Fur_Couchbed"), CX() - 40, CY() - 70, 90, 100, 36, 10)) Spot(ETCSpot::Client, CX() - 40, CY() - 70, 90, 5, 0, 180, TEXT("Wounded"), 44, 0, 70);
				if (Try(TEXT("Furniture/SM_Fur_Armchair"), CX() + 95, CY() - 70, 180, 42, 44, 10)) Spot(ETCSpot::Counsel, CX() + 95, CY() - 70, 180, 8, 0, 0, TEXT("SitTalk"), 0, 60, 0);
				Wall(TEXT("Furniture/SM_Fur_Bookshelf"), 34, 122);
				Wall(TEXT("Objects/SM_Obj_Plant"), 60, 60, true, 0);
				if (WallPos(150, 160, true, 20, X, Y, Yaw)) Desk(X - Rot(30, 0, Yaw).X, Y - Rot(30, 0, Yaw).Y, Yaw, ETCSpot::Counsel);
				Posters(3);
			}
			void Garage()
			{
				double X, Y;
				float Yaw;
				for (int32 i = 0; i < 2; ++i) if (Wall(TEXT("Objects/SM_Obj_Workbench"), 90, 216, false, 100, &X, &Y, &Yaw)) Spot(ETCSpot::Bench, X, Y, Yaw, 88, 0, 180, TEXT("Repair"));
				for (int32 i = 0; i < 3; ++i) Wall(TEXT("Furniture/SM_Fur_ShelfBox"), 70, 208, false, 60);
				for (int32 i = 0; i < 3; ++i) Wall(TEXT("Objects/SM_Obj_Barrel"), 62, 62, true, 0);
				Posters(1);
			}
			/** Places where two people stand together and talk. */
			void Chats(int32 N)
			{
				for (int32 i = 0, k = 0; i < 40 && k < N; ++i)
				{
					const double X = Rng.FRandRange(X0 + 130, X1 - 130), Y = Rng.FRandRange(Y0 + 130, Y1 - 130);
					const float Yaw = 45.f * Rng.RandRange(0, 7);
					if (!Free(X, Y, 85, 50, Yaw, 20)) continue;
					Block(X, Y, 85, 45, Yaw, 2);
					Spot(ETCSpot::Stand, X, Y, Yaw, -48, 0, 0, k % 2 ? TEXT("Talk") : TEXT("TalkCalm"));
					Spot(ETCSpot::Stand, X, Y, Yaw, 48, 0, 180, k % 3 ? TEXT("CrossArms") : TEXT("Talk"));
					++k;
				}
			}
			void Lobby()
			{
				const double DX = CX(), DY = Y0 + 330;
				if (Free(DX, DY, 80, 200, 90))
				{
					Block(DX, DY - 40, 130, 205, 90);
					Put(TEXT("Furniture/SM_Fur_ReceptionDesk"), DX, DY, 90);
					Put(TEXT("Furniture/SM_Fur_OfficeChair"), DX - 60, DY - 62, 90, 0, 2);
					Put(TEXT("Furniture/SM_Fur_OfficeChair"), DX + 60, DY - 62, 90, 0, 2);
					Spot(ETCSpot::Console, DX, DY, 90, -62, 60, 0, TEXT("SitType"), 0, -55, 0);
					Spot(ETCSpot::Console, DX, DY, 90, -62, -60, 0, TEXT("SitType"), 0, -55, 0);
				}
				for (int32 s = -1; s <= 1; s += 2)
				{
					const double SX = DX + s * (Rm.W * C * .5 - 260);
					if (Rm.W < 5) break;
					Put(TEXT("Furniture/SM_Fur_Rug"), SX, CY() + 60, 90, 0, 2);
					Sofa(SX, CY() + 200, -90);
					Sofa(SX, CY() - 90, 90);
					Try(TEXT("Furniture/SM_Fur_CoffeeTable"), SX, CY() + 55, 90, 32, 58);
				}
				// planters mark the way from the doors to the desk
				if (Rm.W >= 5)
				{
					Put(TEXT("Furniture/SM_Fur_Rug"), DX, CY() + 260, 90, 0, 2, 1.5f);
					for (int32 s = -1; s <= 1; s += 2) for (int32 k = 0; k < 3; ++k) Try(TEXT("Objects/SM_Obj_Plant"), DX + s * 330, CY() - 60 + k * 270, 0, 30, 30, 0);
					Hang(TEXT("Furniture/SM_Fur_WallScreen"), 360);
				}
				for (int32 i = 0; i < 6; ++i) Wall(TEXT("Objects/SM_Obj_Plant"), 60, 60, true, 0);
				for (int32 i = 0; i < 2; ++i) if (Wall(TEXT("Objects/SM_Obj_Flag"), 60, 60, true, 0)) {}
				for (int32 i = 0; i < 2; ++i) Wall(TEXT("Objects/SM_Obj_Vending"), 90, 100, false, 60);
				double BX, BY;
				float BYaw;
				for (int32 i = 0; i < 3; ++i) if (Wall(TEXT("Objects/SM_Obj_Bench"), 66, 180, true, 60, &BX, &BY, &BYaw)) { Spot(ETCSpot::Relax, BX, BY, BYaw, 2, -40, 0, TEXT("SitIdle"), 0, 60, 0); Spot(ETCSpot::Relax, BX, BY, BYaw, 2, 40, 0, TEXT("SitTalk"), 0, 60, 0); }
				Wall(TEXT("Furniture/SM_Fur_WaterCooler"), 40, 40, true, 50);
				Hang(TEXT("Furniture/SM_Fur_Clock"), 40);
				Posters(4);
				Chats(Rm.Area() / 4);
			}
			void Hallway()
			{
				const int32 N = Rm.Area();
				Chats(N / 9);
				for (int32 i = 0; i < N / 4; ++i)
				{
					const float K = Rng.FRand();
					if (K < .28f) Wall(TEXT("Objects/SM_Obj_Plant"), 60, 60, true, 0);
					else if (K < .42f) Wall(TEXT("Furniture/SM_Fur_WaterCooler"), 40, 40, true, 60);
					else if (K < .56f) Wall(TEXT("Furniture/SM_Fur_TrashBin"), 36, 36, true, 0);
					else if (K < .70f) Wall(TEXT("Furniture/SM_Fur_FilingCabinet"), 66, 48, true, 60);
					else if (K < .80f) Wall(TEXT("Objects/SM_Obj_Vending"), 90, 100, false, 90);
					else Hang(TEXT("Furniture/SM_Fur_Extinguisher"), 40);
				}
				Posters(N / 3);
			}
			void Site()
			{
				for (int32 i = 0; i < 2 + Rm.Area() / 2; ++i)
				{
					const double X = Rng.FRandRange(X0 + 90, X1 - 90), Y = Rng.FRandRange(Y0 + 90, Y1 - 90);
					static const TCHAR* K[] = {TEXT("Objects/SM_Obj_Crate"), TEXT("Objects/SM_Obj_Barrel"), TEXT("Objects/SM_Obj_Barrier"), TEXT("Parts/SM_Part_Plank")};
					Try(K[Rng.RandRange(0, 3)], X, Y, Rng.RandRange(0, 3) * 90.f, 60, 60, 20);
				}
				Try(TEXT("Objects/SM_Obj_Floodlight"), CX(), CY(), 45, 60, 60);
				Spot(ETCSpot::Bench, CX(), CY(), 0, 150, 60, 180, TEXT("Repair"));
			}
			void Furnish()
			{
				using E = ETCRoom;
				if (Rm.Built < 1.f) { Site(); return; }
				switch (Rm.Type)
				{
				case E::OpenOffice: Office(); break;
				case E::Lab: Lab(); break;
				case E::ServerRoom: Servers(); break;
				case E::Infirmary: Infirmary(); break;
				case E::Cafeteria: Cafeteria(); break;
				case E::Dormitory: Dorm(false); break;
				case E::Barracks: Dorm(true); break;
				case E::Storage: Storage(); break;
				case E::Armory: Armory(); break;
				case E::Workshop: Workshop(); break;
				case E::Recreation: Recreation(); break;
				case E::Meeting: Meeting(); break;
				case E::Command: Command(); break;
				case E::Radio: Radio(); break;
				case E::Restroom: Restroom(); break;
				case E::Containment: Containment(); break;
				case E::Hydroponics: Hydro(); break;
				case E::PowerPlant: Power(); break;
				case E::WaterPlant: Water(); break;
				case E::Bunker: Bunker(); break;
				case E::SuperweaponLab: Super(); break;
				case E::Counseling: Counsel(); break;
				case E::Garage: Garage(); break;
				case E::Lobby: Lobby(); break;
				case E::Corridor: Hallway(); break;
				default: break;
				}
				// a few standing places so people can meet anywhere
				if (Rm.Type != E::Stairs && Rm.Type != E::Corridor)
				{
					for (int32 i = 0, n = 0; i < 24 && n < 1 + Rm.Area() / 6; ++i)
					{
						const double X = Rng.FRandRange(X0 + 90, X1 - 90), Y = Rng.FRandRange(Y0 + 90, Y1 - 90);
						if (Free(X, Y, 40, 40, 0, 10))
						{
							Block(X, Y, 30, 30);
							Spot(ETCSpot::Stand, X, Y, 45.f * Rng.RandRange(0, 7), 0, 0, 0, n % 2 ? TEXT("Clipboard") : TEXT("CrossArms"));
							++n;
						}
					}
				}
			}
		};
	}

	int32 Lowest(const TArray<FTCRoom>& Rooms)
	{
		int32 L = 0;
		for (const FTCRoom& Q : Rooms) L = FMath::Min(L, int32(Q.Floor));
		return L;
	}

	// ------------------------------------------------------------------ starting plans
	TArray<FTCRoom> Initial(ETCOfficeType Type, const FString& Spec, int32 Seed)
	{
		using E = ETCRoom;
		TArray<FTCRoom> A;
		FRandomStream Rng(Seed * 7919 + 13);
		auto Fill = [&](int32 F, int32 X, int32 Y, int32 W, int32 Hh, TArray<TPair<E, int32>> Parts)
		{
			for (const TPair<E, int32>& P : Parts)
			{
				const int32 Q = FMath::Min(P.Value, W);
				if (Q <= 0) break;
				A.Add(R(P.Key, F, X, Y, Q, Hh));
				X += Q;
				W -= Q;
			}
		};
		if (Type == ETCOfficeType::HQ)
		{
			for (int32 F = 0; F < 2; ++F)
			{
				A.Add(R(E::Stairs, F, -1, -1, 2, 2));
				A.Add(R(E::Corridor, F, -9, 1, 18, 1));
				A.Add(R(E::Corridor, F, -9, -2, 18, 1));
				A.Add(R(E::Corridor, F, 1, -1, 1, 2));
			}
			Fill(0, -9, -6, 18, 4, {{E::Lab, 6}, {E::ServerRoom, 2}, {E::Infirmary, 5}, {E::Workshop, 5}});
			Fill(0, -9, -1, 8, 2, {{E::Storage, 3}, {E::Restroom, 2}, {E::Radio, 3}});
			Fill(0, 2, -1, 7, 2, {{E::Meeting, 3}, {E::Counseling, 2}, {E::Restroom, 2}});
			A.Add(R(E::Cafeteria, 0, -9, 2, 6, 4));
			A.Add(R(E::Lobby, 0, -3, 2, 7, 4));
			A.Add(R(E::Barracks, 0, 4, 2, 5, 2));
			A.Add(R(E::Armory, 0, 4, 4, 5, 2));
			Fill(1, -9, -6, 18, 4, {{E::Dormitory, 6}, {E::Recreation, 5}, {E::OpenOffice, 7}});
			Fill(1, -9, -1, 8, 2, {{E::Restroom, 2}, {E::Dormitory, 6}});
			Fill(1, 2, -1, 7, 2, {{E::Storage, 2}, {E::Restroom, 2}, {E::Dormitory, 3}});
			Fill(1, -9, 2, 18, 4, {{E::Dormitory, 5}, {E::Command, 8}, {E::Lab, 5}});
			A.Add(R(E::Stairs, -1, -1, -1, 2, 2));
			A.Add(R(E::Corridor, -1, 1, -2, 1, 4));
			A.Add(R(E::Corridor, -1, -5, 1, 6, 1));
			A.Add(R(E::Storage, -1, 2, -2, 3, 2));
			A.Add(R(E::Bunker, -1, 2, 0, 5, 3));
			A.Add(R(E::Storage, -1, -5, 2, 4, 3));
		}
		else
		{
			const bool bTall = Type == ETCOfficeType::Bustling || Type == ETCOfficeType::Military || Rng.FRand() < .5f;
			const E Pool[] = {E::Lab, E::OpenOffice, E::Recreation, E::Storage, E::Dormitory, E::Infirmary, E::Workshop, E::Meeting};
			auto Pick = [&]() -> E
			{
				const float K = Rng.FRand();
				if (Spec == TEXT("Medical") && K < .4f) return E::Infirmary;
				if (Spec == TEXT("Technology") && K < .4f) return K < .2f ? E::ServerRoom : E::Lab;
				if (Spec == TEXT("Science") && K < .4f) return E::Lab;
				if (Spec == TEXT("Military") && K < .5f) return K < .3f ? E::Barracks : E::Armory;
				if (Spec == TEXT("Trade") && K < .4f) return E::Storage;
				return Pool[Rng.RandRange(0, 7)];
			};
			for (int32 F = 0; F < (bTall ? 2 : 1); ++F)
			{
				A.Add(R(E::Stairs, F, -1, -1, 2, 2));
				A.Add(R(E::Corridor, F, -6, 1, 12, 1));
				A.Add(R(E::Corridor, F, -6, -2, 12, 1));
				A.Add(R(E::Corridor, F, 1, -1, 1, 2));
				Fill(F, -6, -4, 12, 2, {{F ? E::Dormitory : Pick(), 4}, {Pick(), 3}, {F ? E::Dormitory : E::Infirmary, 5}});
				Fill(F, -6, -1, 5, 2, {{E::Restroom, 2}, {F ? E::Counseling : E::Radio, 3}});
				Fill(F, 2, -1, 4, 2, {{Pick(), 4}});
				if (F == 0)
				{
					A.Add(R(E::Cafeteria, 0, -6, 2, 4, 2));
					A.Add(R(E::Lobby, 0, -2, 2, 5, 2));
					A.Add(R(Type == ETCOfficeType::Military ? E::Armory : E::Storage, 0, 3, 2, 3, 2));
				}
				else
				{
					Fill(1, -6, 2, 12, 2, {{E::Recreation, 4}, {E::Command, 4}, {E::OpenOffice, 4}});
				}
			}
			if (Type == ETCOfficeType::Military || Rng.FRand() < .5f)
			{
				A.Add(R(E::Stairs, -1, -1, -1, 2, 2));
				A.Add(R(E::Corridor, -1, 1, -1, 1, 3));
				A.Add(R(Type == ETCOfficeType::Military ? E::Bunker : E::Storage, -1, 2, -1, 3, 3));
			}
		}
		for (int32 i = 0; i < A.Num(); ++i) A[i].Id = i + 1;
		return A;
	}

	bool CanPlace(const TArray<FTCRoom>& Rooms, const FTCRoom& Q, bool bWings, FString& Reason)
	{
		const FTCRoomDef* D = TCCat::Room(Q.Type);
		if (!D || !D->bBuildable) { Reason = TEXT("This room cannot be built."); return false; }
		if (Q.Floor > 1) { Reason = TEXT("Only two floors above ground: the roof is yours to build on."); return false; }
		if (D->bUnderOnly && Q.Floor >= 0) { Reason = TEXT("This room must be underground."); return false; }
		if (Q.Type == ETCRoom::Garage && Q.Floor != 0) { Reason = TEXT("A garage needs the ground floor."); return false; }
		if (!((Q.W >= D->MinW && Q.H >= D->MinH) || (Q.W >= D->MinH && Q.H >= D->MinW))) { Reason = FString::Printf(TEXT("Needs at least %d x %d cells."), D->MinW, D->MinH); return false; }
		const int32 Low = Lowest(Rooms);
		if (Q.Floor < Low) { Reason = TEXT("Dig a new basement level first."); return false; }
		if (Q.Floor >= 0)
		{
			const int32 E = bWings ? 5 : 3;
			if (Q.X < -9 - E || Q.Y < -6 - E || Q.X + Q.W > 9 + E || Q.Y + Q.H > 6 + E) { Reason = bWings ? TEXT("The plateau ends here.") : TEXT("Research Structural Extension to build further out."); return false; }
		}
		else if (Q.X < -40 || Q.Y < -40 || Q.X + Q.W > 40 || Q.Y + Q.H > 40) { Reason = TEXT("Too far from the elevator."); return false; }
		bool bTouch = false;
		for (const FTCRoom& O : Rooms)
		{
			if (O.Floor != Q.Floor) continue;
			if (Q.X < O.X + O.W && O.X < Q.X + Q.W && Q.Y < O.Y + O.H && O.Y < Q.Y + Q.H) { Reason = TEXT("Overlaps another room."); return false; }
			const bool bX = (Q.X + Q.W == O.X || O.X + O.W == Q.X) && Q.Y < O.Y + O.H && O.Y < Q.Y + Q.H;
			const bool bY = (Q.Y + Q.H == O.Y || O.Y + O.H == Q.Y) && Q.X < O.X + O.W && O.X < Q.X + Q.W;
			bTouch |= (bX || bY) && O.Type != ETCRoom::Stairs && O.Type != ETCRoom::Restroom;
		}
		if (!bTouch) { Reason = TEXT("Must touch a corridor or another room."); return false; }
		if (Q.Floor == 1)
		{
			for (int32 y = Q.Y; y < Q.Y + Q.H; ++y)
			{
				for (int32 x = Q.X; x < Q.X + Q.W; ++x)
				{
					if (!Rooms.ContainsByPredicate([&](const FTCRoom& O) { return O.Floor == 0 && O.Contains(x, y); })) { Reason = TEXT("Needs a ground floor room underneath."); return false; }
				}
			}
		}
		return true;
	}

	// ------------------------------------------------------------------ geometry
	void Build(const TArray<FTCRoom>& Rooms, const TSet<uint32>& Broken, int32 Seed, ETCOfficeType Type, bool bSign, FTCLayout& Out)
	{
		using E = ETCRoom;
		Out = FTCLayout();
		if (Rooms.Num() == 0) return;
		const bool bDead = Type == ETCOfficeType::Abandoned || Type == ETCOfficeType::Overrun;
		TMap<int32, TMap<FIntPoint, int32>> Map;
		int32 Lo = 0, Hi = 0;
		FIntRect B(1000, 1000, -1000, -1000);
		for (int32 i = 0; i < Rooms.Num(); ++i)
		{
			const FTCRoom& Q = Rooms[i];
			TMap<FIntPoint, int32>& M = Map.FindOrAdd(Q.Floor);
			for (int32 y = Q.Y; y < Q.Y + Q.H; ++y)
			{
				for (int32 x = Q.X; x < Q.X + Q.W; ++x)
				{
					M.Add(FIntPoint(x, y), i);
				}
			}
			Lo = FMath::Min(Lo, int32(Q.Floor));
			Hi = FMath::Max(Hi, int32(Q.Floor));
			if (Q.Floor >= 0)
			{
				B.Min.X = FMath::Min(B.Min.X, int32(Q.X)); B.Min.Y = FMath::Min(B.Min.Y, int32(Q.Y));
				B.Max.X = FMath::Max(B.Max.X, int32(Q.X) + Q.W); B.Max.Y = FMath::Max(B.Max.Y, int32(Q.Y) + Q.H);
			}
		}
		Out.Bounds = B;
		Out.Lowest = Lo;
		Out.Highest = Hi;
		Out.RoofZ = (Hi + 1) * H;
		TArray<TArray<FWall>> RoomWalls;
		RoomWalls.SetNum(Rooms.Num());

		auto Piece = [&](const TCHAR* Mesh, const FVector& P, float Yaw, int32 F, uint32 Edge0 = 0, const TCHAR* Mat = nullptr, uint8 Kind = 0) -> FTCPiece&
		{
			FTCPiece& Q = Out.Pieces.AddDefaulted_GetRef();
			Q.Mesh = Mesh; Q.Mat = Mat; Q.T = FTransform(FRotator(0, Yaw, 0), P); Q.Edge = Edge0; Q.Floor = int8(F); Q.Kind = Kind;
			return Q;
		};
		struct FEdge { int32 A = -1, B = -1; FVector P; float Yaw = 0; uint32 Key = 0; FIntPoint Ca, Cb; };

		for (int32 F = Lo; F <= Hi; ++F)
		{
			const TMap<FIntPoint, int32>* MP = Map.Find(F);
			if (!MP) continue;
			const TMap<FIntPoint, int32>& M = *MP;
			const TMap<FIntPoint, int32>* Above = Map.Find(F + 1);
			const double Z = F * H;
			TArray<FEdge> Inner;
			TMap<int32, TArray<int32>> DoorCand;

			for (const TPair<FIntPoint, int32>& It : M)
			{
				const FIntPoint Cc = It.Key;
				const FTCRoom& Q = Rooms[It.Value];
				const FVector Ctr = CellCenter(F, Cc.X, Cc.Y);
				const bool bCore = Q.Type == E::Stairs;
				if (!bCore)
				{
					Piece(TEXT("Building/SM_Bld_Floor"), Ctr, 0, F, 0, Q.Built < 1.f ? TEXT("Concrete") : FloorMat(Q.Type, F));
					const bool bLit = ((Cc.X + Cc.Y) & 1) == 0;
					if (F < 0)
					{
						Piece(TEXT("Building/SM_Bld_CeilingBase"), Ctr, (Cc.X & 1) ? 180.f : 0.f, F, 0, nullptr, 2);
					}
					else
					{
						Piece(bLit && !bDead ? TEXT("Building/SM_Bld_CeilingLight") : TEXT("Building/SM_Bld_Ceiling"), Ctr, 0, F, 0, nullptr, 2);
					}
					if (bLit && !bDead)
					{
						FTCLampDef& Lm = Out.Lamps.AddDefaulted_GetRef();
						Lm.P = Ctr + FVector(0, 0, F < 0 ? 335 : 300);
						Lm.C = LampColor(Q.Type);
						Lm.Floor = int8(F);
						Lm.Lumens = Q.Type == E::Corridor ? 1500.f : 2100.f;
					}
				}
				// roof over the top floor
				if (F >= 0 && !(Above && Above->Contains(Cc)))
				{
					const bool bStairCell = bCore && Cc.Y == 0;
					const bool bLiftCell = bCore && Cc.X == 0 && Cc.Y == -1;
					if (!bStairCell && !bLiftCell)
					{
						Piece(TEXT("Building/SM_Bld_Roof"), Ctr + FVector(0, 0, H), 0, F + 1);
					}
				}
				static const FIntPoint DirV[4] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
				static const float DirYaw[4] = {0, 90, 180, -90};
				for (int32 d = 0; d < 4; ++d)
				{
					const FIntPoint N = Cc + DirV[d];
					const int32* Other = M.Find(N);
					FEdge Eg;
					Eg.A = It.Value;
					Eg.Ca = Cc;
					Eg.Cb = N;
					Eg.P = Ctr + FVector(DirV[d].X * C * .5, DirV[d].Y * C * .5, 0);
					Eg.Yaw = DirYaw[d];
					Eg.Key = d < 2 ? Edge(F, Cc.X, Cc.Y, d) : Edge(F, N.X, N.Y, d - 2);
					const FVector2D In(-DirV[d].X, -DirV[d].Y);
					if (!Other)
					{
						// ---- outside
						const bool bIsBroken = Broken.Contains(Eg.Key);
						uint8 WK = 0;
						const TCHAR* Mesh = nullptr;
						if (F < 0)
						{
							Mesh = TEXT("Building/SM_Bld_WallBase");
						}
						else if (Q.Type == E::Lobby && d == 1 && FMath::Abs(Cc.X * 2 + 1) <= (Rooms[It.Value].W >= 7 ? 3 : 1) && F == 0)
						{
							Mesh = TEXT("Building/SM_Bld_ExtEntry");
							WK = 3;
							FTCDoorDef& D = Out.Doors.AddDefaulted_GetRef();
							D.Edge = Eg.Key; D.P = Eg.P; D.Yaw = Eg.Yaw; D.Kind = 1; D.Floor = int8(F); D.Room = Q.Id;
							Out.Entrances.Add(Eg.P - FVector(In.X, In.Y, 0) * 260);
							for (int32 k = 0; k < 2; ++k)
							{
								Piece(TEXT("Building/SM_Bld_Plaza"), FVector(Ctr.X, Ctr.Y, Z) - FVector(In.X, In.Y, 0) * C * (k + 1) - FVector(0, 0, 3 + k * 6), 0, F);
							}
						}
						else if (Q.Type == E::Garage && F == 0 && Q.Built >= 1.f && (Cc.X + Cc.Y) % 2 == 0)
						{
							Mesh = TEXT("Building/SM_Bld_ExtGarage");
							WK = 3;
							FTCDoorDef& D = Out.Doors.AddDefaulted_GetRef();
							D.Edge = Eg.Key; D.P = Eg.P; D.Yaw = Eg.Yaw; D.Kind = 2; D.Floor = int8(F); D.Room = Q.Id;
							Piece(TEXT("Building/SM_Bld_Plaza"), FVector(Ctr.X, Ctr.Y, Z) - FVector(In.X, In.Y, 0) * C - FVector(0, 0, 4), 0, F);
						}
						else if (Q.Type == E::Restroom || Q.Type == E::Storage || Q.Type == E::ServerRoom || Q.Type == E::Armory || bCore)
						{
							Mesh = TEXT("Building/SM_Bld_ExtSolid");
						}
						else
						{
							Mesh = TEXT("Building/SM_Bld_ExtWin");
							WK = 1;
						}
						if (bIsBroken)
						{
							Mesh = F < 0 ? Mesh : TEXT("Building/SM_Bld_ExtBroken");
							WK = 1;
						}
						Piece(Mesh, Eg.P, Eg.Yaw, F, Eg.Key);
						if (WK == 1 && !bIsBroken)
						{
							// the pane: keeps bodies out until it is smashed, lets bullets through
							Piece(TEXT("Basic/SM_Cube"), Eg.P + FVector(0, 0, 184), Eg.Yaw, F, Eg.Key, nullptr, 3).T.SetScale3D(FVector(.05, 4.0, 2.06));
						}
						Out.EdgeKind.Add(Eg.Key, bIsBroken ? 9 : WK == 1 ? 1 : 0);
						RoomWalls[It.Value].Add({FVector2D(Eg.P.X, Eg.P.Y), In, WK, F < 0 ? 17.0 : 14.0});
						if (F >= 0)
						{
							// parapet where the roof ends
							if (!(Above && Above->Contains(Cc)))
							{
								Piece(TEXT("Building/SM_Bld_Parapet"), Eg.P + FVector(0, 0, H), Eg.Yaw, F + 1);
							}
							const FIntPoint Side(DirV[d].Y, DirV[d].X);
							if (!M.Contains(Cc + Side) || M.Contains(N + Side))
							{
								const FVector Pp = Eg.P + FVector(Side.X * C * .5, Side.Y * C * .5, 0);
								Piece(TEXT("Building/SM_Bld_Pillar"), Pp, 0, F);
								if (!(Above && Above->Contains(Cc))) Piece(TEXT("Building/SM_Bld_ParapetCorner"), Pp + FVector(0, 0, H), 0, F + 1);
							}
							const FIntPoint Side2(-Side.X, -Side.Y);
							if (!M.Contains(Cc + Side2) && d >= 2)
							{
								const FVector Pp = Eg.P + FVector(Side2.X * C * .5, Side2.Y * C * .5, 0);
								Piece(TEXT("Building/SM_Bld_Pillar"), Pp, 0, F);
								if (!(Above && Above->Contains(Cc))) Piece(TEXT("Building/SM_Bld_ParapetCorner"), Pp + FVector(0, 0, H), 0, F + 1);
							}
						}
						continue;
					}
					if (*Other == It.Value)
					{
						if (bCore && d < 2)
						{
							// inside the core: seal the duct and the elevator from the stairs
							Piece(F < 0 ? TEXT("Building/SM_Bld_WallBase") : TEXT("Building/SM_Bld_WallInt"), Eg.P, Eg.Yaw, F, Eg.Key);
							if (d == 0 && Cc.Y == 0) Out.Pieces.Pop();          // both stair cells belong together
						}
						continue;
					}
					if (d >= 2) continue;
					Eg.B = *Other;
					Inner.Add(Eg);
				}
			}

			// ---- which inner edges get doors
			for (int32 i = 0; i < Inner.Num(); ++i)
			{
				const FEdge& Eg = Inner[i];
				const E Ta = Rooms[Eg.A].Type, Tb = Rooms[Eg.B].Type;
				if (Ta == E::Stairs || Tb == E::Stairs) continue;
				if (IsHall(Tb) && !IsHall(Ta)) DoorCand.FindOrAdd(Eg.A).Add(i);
				if (IsHall(Ta) && !IsHall(Tb)) DoorCand.FindOrAdd(Eg.B).Add(i);
			}
			TSet<int32> Doors;
			TSet<int32> Reached;
			for (int32 r = 0; r < Rooms.Num(); ++r)
			{
				if (Rooms[r].Floor != F) continue;
				if (IsHall(Rooms[r].Type) || Rooms[r].Type == E::Stairs) { Reached.Add(r); continue; }
				if (TArray<int32>* Cd = DoorCand.Find(r))
				{
					FRandomStream Rs(Seed + Rooms[r].Id * 31);
					const int32 Mid = Cd->Num() / 2;
					Doors.Add((*Cd)[Mid]);
					if (Cd->Num() >= 5) Doors.Add((*Cd)[Rs.RandRange(0, 1) ? 0 : Cd->Num() - 1]);
					Reached.Add(r);
				}
			}
			for (int32 Pass = 0; Pass < 6; ++Pass)                       // rooms behind rooms
			{
				for (int32 r = 0; r < Rooms.Num(); ++r)
				{
					if (Rooms[r].Floor != F || Reached.Contains(r)) continue;
					TArray<int32> Cd;
					for (int32 i = 0; i < Inner.Num(); ++i)
					{
						if ((Inner[i].A == r && Reached.Contains(Inner[i].B) && Rooms[Inner[i].B].Type != E::Stairs) || (Inner[i].B == r && Reached.Contains(Inner[i].A) && Rooms[Inner[i].A].Type != E::Stairs)) Cd.Add(i);
					}
					if (Cd.Num())
					{
						Doors.Add(Cd[Cd.Num() / 2]);
						Reached.Add(r);
					}
				}
			}

			for (int32 i = 0; i < Inner.Num(); ++i)
			{
				const FEdge& Eg = Inner[i];
				const FTCRoom& Ra = Rooms[Eg.A];
				const FTCRoom& Rb = Rooms[Eg.B];
				const FVector2D N(FMath::RoundToDouble(FMath::Cos(FMath::DegreesToRadians(Eg.Yaw))), FMath::RoundToDouble(FMath::Sin(FMath::DegreesToRadians(Eg.Yaw))));
				uint8 Kind = 0;
				const bool bCoreEdge = Ra.Type == E::Stairs || Rb.Type == E::Stairs;
				if (bCoreEdge)
				{
					const FIntPoint Cs = Ra.Type == E::Stairs ? Eg.Ca : Eg.Cb;
					const FIntPoint Co = Ra.Type == E::Stairs ? Eg.Cb : Eg.Ca;
					if (Co.X == 1 && Cs.X == 0 && Cs.Y == 0)
					{
						Kind = 4;                                        // open stairwell
					}
					else if (Co.X == 1 && Cs.X == 0 && Cs.Y == -1)
					{
						Piece(TEXT("Building/SM_Bld_ElevatorFront"), Eg.P, 0, F, Eg.Key);
						Out.Uses.Add({ETCUse::Elevator, Eg.P + FVector(30, 102, 120), 120.f, Ra.Id});
						Kind = 3;
					}
					else
					{
						Piece(F < 0 ? TEXT("Building/SM_Bld_WallBase") : TEXT("Building/SM_Bld_WallInt"), Eg.P, Eg.Yaw, F, Eg.Key);
					}
				}
				else if (IsHall(Ra.Type) && IsHall(Rb.Type))
				{
					Kind = 4;
				}
				else if (Doors.Contains(i))
				{
					Kind = 3;
					const E In0 = IsHall(Ra.Type) ? Rb.Type : Ra.Type;
					if (F < 0)
					{
						Piece(TEXT("Building/SM_Bld_WallBaseDoor"), Eg.P, Eg.Yaw, F, Eg.Key);
						FTCDoorDef& D = Out.Doors.AddDefaulted_GetRef();
						D.Edge = Eg.Key; D.P = Eg.P; D.Yaw = Eg.Yaw; D.Kind = 3; D.Floor = int8(F); D.Room = IsHall(Ra.Type) ? Rb.Id : Ra.Id;
					}
					else if (GlassFront(In0) && In0 != E::Lab)
					{
						Piece(TEXT("Building/SM_Bld_WallGlassDoor"), Eg.P, Eg.Yaw, F, Eg.Key);
					}
					else
					{
						Piece(TEXT("Building/SM_Bld_WallDoor"), Eg.P, Eg.Yaw, F, Eg.Key);
						FTCDoorDef& D = Out.Doors.AddDefaulted_GetRef();
						D.Edge = Eg.Key; D.P = Eg.P; D.Yaw = Eg.Yaw; D.Kind = 0; D.Floor = int8(F); D.Room = IsHall(Ra.Type) ? Rb.Id : Ra.Id;
					}
				}
				else if (F < 0)
				{
					Piece(TEXT("Building/SM_Bld_WallBase"), Eg.P, Eg.Yaw, F, Eg.Key);
				}
				else if ((IsHall(Ra.Type) && GlassFront(Rb.Type)) || (IsHall(Rb.Type) && GlassFront(Ra.Type)))
				{
					Piece(TEXT("Building/SM_Bld_WallGlass"), Eg.P, Eg.Yaw, F, Eg.Key);
					Kind = 2;
				}
				else
				{
					Piece(TEXT("Building/SM_Bld_WallInt"), Eg.P, Eg.Yaw, F, Eg.Key);
				}
				const double Off = F < 0 ? 17.0 : 8.0;
				RoomWalls[Eg.A].Add({FVector2D(Eg.P.X, Eg.P.Y), -N, Kind, Off});
				RoomWalls[Eg.B].Add({FVector2D(Eg.P.X, Eg.P.Y), N, Kind, Off});
			}

			// ---- vertical core
			if (Rooms.ContainsByPredicate([F](const FTCRoom& Q) { return Q.Floor == F && Q.Type == E::Stairs; }))
			{
				const FVector Sc(0, C * .5, Z);
				const bool bUp = F < Hi || F >= 0;
				if (bUp)
				{
					Piece(F < 0 ? TEXT("Building/SM_Bld_StairsBase") : TEXT("Building/SM_Bld_Stairs"), Sc, 0, F);
				}
				if (F == Lo)
				{
					Piece(TEXT("Building/SM_Bld_Floor"), FVector(-C * .5, C * .5, Z), 0, F, 0, TEXT("Concrete"));
					Piece(TEXT("Building/SM_Bld_Floor"), FVector(C * .5, C * .5, Z), 0, F, 0, TEXT("Concrete"));
				}
				if (F == Hi)
				{
					Piece(TEXT("Building/SM_Bld_StairHouse"), Sc + FVector(0, 0, H), 0, F + 1);
					Piece(TEXT("Building/SM_Bld_StairsRail"), Sc, 0, F + 1);
					// elevator head on the roof
					const FVector Lc(C * .5, -C * .5, Z + H);
					Piece(TEXT("Building/SM_Bld_ElevatorFront"), Lc + FVector(C * .5, 0, 0), 0, F + 1);
					Piece(TEXT("Building/SM_Bld_ExtSolid"), Lc + FVector(0, -C * .5, 0), -90, F + 1);
					Piece(TEXT("Building/SM_Bld_ExtSolid"), Lc + FVector(-C * .5, 0, 0), 180, F + 1);
					Piece(TEXT("Building/SM_Bld_Roof"), Lc + FVector(0, 0, H), 0, F + 1);
					Piece(TEXT("Building/SM_Bld_Roof"), FVector(-C * .5, -C * .5, Z + H), 0, F + 1);
					Out.Uses.Add({ETCUse::Elevator, Lc + FVector(C * .5 + 30, 102, 120), 120.f, 0});
				}
				FTCLampDef& Lm = Out.Lamps.AddDefaulted_GetRef();
				Lm.P = FVector(290, C * .5, Z + 330);
				Lm.C = FLinearColor(1.f, .9f, .75f);
				Lm.Floor = int8(F);
				Lm.Lumens = bDead ? 0.f : 1300.f;
			}
		}
		if (bSign)
		{
			Piece(TEXT("Building/SM_Bld_Sign"), FVector(0, B.Max.Y * C + 26, H + 330), 90, 1, 0, nullptr, 2);
		}

		// ---- interiors
		for (int32 r = 0; r < Rooms.Num(); ++r)
		{
			const FTCRoom& Q = Rooms[r];
			if (Q.Type == E::Stairs) continue;
			FBuilder Bd(Out, Q, Seed * 131 + Q.Id * 977 + int32(Q.Type) * 17);
			Bd.Walls = RoomWalls[r];
			for (const FWall& W : Bd.Walls)
			{
				if (W.Kind == 3)
				{
					const FVector2D P = W.P + W.N * 95;
					Bd.Block(P.X, P.Y, 95, 85, FMath::RadiansToDegrees(FMath::Atan2(W.N.Y, W.N.X)), 2);
				}
				else if (W.Kind == 4)
				{
					const FVector2D P = W.P + W.N * 50;
					Bd.Block(P.X, P.Y, 50, 200, FMath::RadiansToDegrees(FMath::Atan2(W.N.Y, W.N.X)), 2);
				}
			}
			// structural columns in big halls
			if (Q.Floor >= 0 && Q.W >= 5 && Q.H >= 4)
			{
				for (int32 y = Q.Y + 2; y < Q.Y + Q.H; y += 2)
				{
					for (int32 x = Q.X + 1; x < Q.X + Q.W; x += 3)
					{
						if (y == Q.Y + Q.H) continue;
						const bool bCentral = Q.Type == E::Command || Q.Type == E::SuperweaponLab || Q.Type == E::Meeting || Q.Type == E::Lobby;
						if (bCentral && FMath::Abs(x * 2 - (Q.X * 2 + Q.W)) < 4 && FMath::Abs(y * 2 - (Q.Y * 2 + Q.H)) < 4) continue;
						Piece(TEXT("Building/SM_Bld_Column"), FVector(x * C, y * C, Q.Floor * H), 0, Q.Floor);
						Bd.Block(x * C, y * C, 30, 30);
					}
				}
			}
			Bd.Furnish();
			if (bDead)
			{
				// ransacked: papers everywhere, half the places unusable
				for (int32 i = 0; i < 1 + Q.Area() / 5; ++i)
				{
					Bd.Put(TEXT("Furniture/SM_Fur_Papers"), Bd.Rng.FRandRange(Bd.X0 + 120, Bd.X1 - 120), Bd.Rng.FRandRange(Bd.Y0 + 120, Bd.Y1 - 120), Bd.Rng.FRandRange(0, 360), 0, 2);
				}
			}
			if (Q.Type == E::Lobby)
			{
				for (const FTCDoorDef& D : Out.Doors)
				{
					if (D.Kind == 1)
					{
						for (int32 s = -1; s <= 1; s += 2)
						{
							FTCSpotDef& S = Out.Spots.AddDefaulted_GetRef();
							S.Type = ETCSpot::Post;
							S.P = S.Entry = D.P + FVector(s * 175.0, 150.0, -10);
							S.Yaw = 90;
							S.Anim = TEXT("AtEase");
							S.Room = Q.Id;
							S.RoomType = Q.Type;
						}
					}
				}
			}
		}
	}
}
