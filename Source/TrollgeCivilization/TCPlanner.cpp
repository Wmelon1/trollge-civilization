#include "TCLayout.h"
#include "TCCatalog.h"
#include "TrollgeCivilization.h"

/**
 * Random floor plans. The shell of a building never changes, everything inside it does:
 * 1. what is always there: the stairs and the elevator in the middle, the reception behind the front doors,
 * 2. corridors grow at random until every corner of the floor is close to one,
 * 3. the rest is cut into rows of rooms along the corridors, so every room has a door to one,
 * 4. rooms that belong somewhere are placed first (see Wishes), the others fill what is left,
 * 5. a finished plan is walked through on paper (FTCPlanReport); anything that is not reachable is rolled again.
 */
namespace TCPlan
{
	namespace
	{
		using E = ETCRoom;
		constexpr int8 CellOut = -1, CellFree = 0, CellHall = 1, CellCore = 2, CellRoom = 3;
		const FIntPoint Way4[4] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};

		/** One floor on squared paper. */
		struct FSheet
		{
			int32 X0 = 0, Y0 = 0, W = 0, H = 0, Floor = 0;
			TArray<int8> G;
			FTCRoom Lobby;
			void Open(int32 InX0, int32 InY0, int32 InW, int32 InH, int32 F) { X0 = InX0; Y0 = InY0; W = InW; H = InH; Floor = F; G.Init(CellFree, W * H); }
			int8 At(const FIntPoint& P) const { return P.X < X0 || P.Y < Y0 || P.X >= X0 + W || P.Y >= Y0 + H ? CellOut : G[(P.Y - Y0) * W + P.X - X0]; }
			void Set(const FIntPoint& P, int8 V) { if (At(P) != CellOut) G[(P.Y - Y0) * W + P.X - X0] = V; }
			/** Free cells in a straight line from here, not counting this one. */
			int32 Run(FIntPoint P, const FIntPoint& D) const { int32 N = 0; while (At(P + D) == CellFree) { P += D; ++N; } return N; }
			int32 Count(int8 V) const { int32 N = 0; for (int8 Q : G) N += Q == V; return N; }
			template <typename F> void Each(F Fn) const { for (int32 y = Y0; y < Y0 + H; ++y) for (int32 x = X0; x < X0 + W; ++x) Fn(FIntPoint(x, y)); }
		};

		FTCRoom Make(E T, int32 F, int32 X, int32 Y, int32 W, int32 H)
		{
			FTCRoom Q;
			Q.Type = T; Q.Floor = int8(F); Q.X = int16(X); Q.Y = int16(Y); Q.W = uint8(W); Q.H = uint8(H);
			return Q;
		}

		/** Straight way to the nearest corridor in cells, 99 when there is none in sight. */
		int32 Reach(const FSheet& S, const FIntPoint& P)
		{
			int32 Best = 99;
			for (const FIntPoint& D : Way4)
			{
				const int32 N = S.Run(P, D);
				if (S.At(P + D * (N + 1)) == CellHall) Best = FMath::Min(Best, N + 1);
			}
			return Best;
		}

		struct FHallway { FIntPoint A, D; int32 N = 0; float Score = -1.f; bool bJoins = false; };

		/** Every straight corridor that could branch off the ones that are there. */
		void Branches(const FSheet& S, TArray<FHallway>& Out)
		{
			Out.Reset();
			S.Each([&](const FIntPoint& P)
			{
				if (S.At(P) != CellHall) return;
				for (const FIntPoint& D : Way4)
				{
					const FIntPoint Side(D.Y, D.X);
					FIntPoint C = P;
					for (int32 n = 1; n < 24; ++n)
					{
						C += D;
						if (S.At(C) != CellFree) break;
						bool bOk = true;
						for (int32 s = -1; s <= 1 && bOk; s += 2)
						{
							// beside a corridor there is either a wall or room for a room
							const FIntPoint Q = Side * s;
							const int32 Gap = S.Run(C, Q);
							const int8 Next = S.At(C + Q * (Gap + 1));
							bOk = Gap >= 2 || (Gap == 0 && Next != CellHall);
						}
						if (!bOk) break;
						const int32 Ahead = S.Run(C, D);
						const bool bJoin = Ahead == 0 && S.At(C + D) == CellHall;
						if (n >= 2 && Ahead != 1) Out.Add({P, D, n, 0.f, bJoin});
					}
				}
			});
		}

		void Lay(FSheet& S, const FHallway& H) { for (int32 i = 1; i <= H.N; ++i) S.Set(H.A + H.D * i, CellHall); }

		bool GrowHalls(FSheet& S, FRandomStream& R, int32 Deep)
		{
			TArray<FHallway> L;
			// the first one goes anywhere: it decides what kind of building this is
			Branches(S, L);
			if (L.Num() == 0) return false;
			for (FHallway& H : L) H.Score = R.FRand() * FMath::Pow(float(H.N), .7f);
			L.Sort([](const FHallway& A, const FHallway& B) { return A.Score > B.Score; });
			Lay(S, L[0]);
			for (int32 Guard = 0; Guard < 14; ++Guard)
			{
				TArray<FIntPoint> Far;
				S.Each([&](const FIntPoint& P) { if (S.At(P) == CellFree && Reach(S, P) > Deep) Far.Add(P); });
				if (Far.Num() == 0) break;
				Branches(S, L);
				FHallway Best;
				for (FHallway& H : L)
				{
					int32 Gain = 0;
					for (const FIntPoint& P : Far)
					{
						const FIntPoint Q = P - H.A;
						const int32 Along = Q.X * H.D.X + Q.Y * H.D.Y, Off = FMath::Abs(Q.X * H.D.Y - Q.Y * H.D.X);
						Gain += (Along >= 1 && Along <= H.N && Off <= Deep) || (Off == 0 && Along > H.N && Along <= H.N + Deep);
					}
					if (Gain == 0) continue;
					H.Score = Gain / (H.N + 2.5f) * R.FRandRange(.45f, 1.55f) * (H.bJoins ? 1.25f : 1.f);
					if (H.Score > Best.Score) Best = H;
				}
				if (Best.Score <= 0.f) return false;
				Lay(S, Best);
			}
			// a second way round makes a building feel like one
			if (R.FRand() < .55f)
			{
				Branches(S, L);
				L.RemoveAll([](const FHallway& H) { return !H.bJoins || H.N < 3; });
				if (L.Num()) Lay(S, L[R.RandRange(0, L.Num() - 1)]);
			}
			return true;
		}

		/** A row of rooms along a corridor. Rooms are added from both ends until nothing is left. */
		struct FRow
		{
			int32 Floor = 0;
			/** First cell at the corridor, direction along it and away from it. */
			FIntPoint A, Along, Deep;
			int32 N = 0, K = 0, Left = 0;
			struct FPart { E T; int32 W; };
			TArray<FPart> Lo, Hi;
			/** Middle of a part that would be added at this end. */
			FVector2D Mid(bool bHi, int32 W) const
			{
				int32 Used = 0;
				for (const FPart& P : bHi ? Hi : Lo) Used += P.W;
				const double I = bHi ? N - Used - W * .5 - .5 : Used + W * .5 - .5;
				return FVector2D(A) + FVector2D(Along) * I + FVector2D(Deep) * ((K - 1) * .5);
			}
		};

		bool CutRows(FSheet& S, FRandomStream& R, int32 Deep, TArray<FRow>& Out)
		{
			int32 Niches = 0;
			while (S.Count(CellFree) > 0)
			{
				FRow Best;
				float Top = -1.f;
				for (const FIntPoint& D : Way4)
				{
					const FIntPoint Al(FMath::Abs(D.Y), FMath::Abs(D.X));
					auto Front = [&](const FIntPoint& P) { return S.At(P) == CellFree && S.At(P - D) == CellHall; };
					S.Each([&](const FIntPoint& P)
					{
						if (!Front(P) || Front(P - Al)) return;
						TArray<int32, TInlineAllocator<24>> Dep;
						for (FIntPoint Q = P; Front(Q); Q += Al) Dep.Add(1 + S.Run(Q, D));
						for (int32 k = 1; k <= Deep + 1; ++k)
						{
							for (int32 a = 0; a < Dep.Num(); ++a)
							{
								if (Dep[a] < k) continue;
								int32 b = a;
								while (b + 1 < Dep.Num() && Dep[b + 1] >= k) ++b;
								const int32 n = b - a + 1;
								// what stays behind must still have a corridor of its own
								int32 Lost = 0;
								for (int32 i = a; i <= b; ++i)
								{
									const int32 Rest = Dep[i] - k;
									if (Rest == 0) continue;
									bool bWay = false;
									for (int32 j = 0; j < Rest && !bWay; ++j) for (const FIntPoint& Q : Way4) if (Q != FIntPoint(-D.X, -D.Y) || j > 0) bWay |= S.At(P + Al * i + D * (k + j) + Q) == CellHall;
									Lost += Rest == 1 || !bWay;
								}
								const float Score = FMath::Pow(float(n * k), .75f) * R.FRandRange(.6f, 1.4f) * (Lost ? .05f : 1.f) * (k == 1 ? .12f : k == 2 ? .7f : 1.f) * (k > Deep ? .45f : 1.f) * (n == 1 && k > 2 ? .2f : 1.f);
								if (Score > Top)
								{
									Top = Score;
									Best = FRow();
									Best.Floor = S.Floor; Best.A = P + Al * a; Best.Along = Al; Best.Deep = D; Best.N = Best.Left = n; Best.K = k;
								}
								a = b;
							}
						}
					});
				}
				if (Top < 0.f) return false;
				if (Best.N * Best.K == 1)
				{
					// a single cell becomes a niche of the corridor
					if (++Niches > 2) return false;
					S.Set(Best.A, CellHall);
					continue;
				}
				for (int32 i = 0; i < Best.N; ++i) for (int32 j = 0; j < Best.K; ++j) S.Set(Best.A + Best.Along * i + Best.Deep * j, CellRoom);
				Out.Add(Best);
			}
			return true;
		}

		/** A room the building needs: size in cells, floor (-1 = any), close to the stairs, and who has to be next door. */
		struct FWish
		{
			E T;
			int32 Lo, Hi;
			int32 Floor = -1;
			bool bCore = false;
			E With = E::None;
			int32 WLo = 0, WHi = 0;
		};

		bool Fits(E T, int32 W, int32 K)
		{
			const FTCRoomDef* D = TCCat::Room(T);
			if (!D || !((W >= D->MinW && K >= D->MinH) || (W >= D->MinH && K >= D->MinW))) return false;
			const int32 Big = FMath::Max(W, K), Small = FMath::Min(W, K);
			return Big * Small <= 4 || (Small >= 2 && Big <= Small * 3 + 1);
		}

		bool Place(TArray<FRow>& Rows, const FWish& Q, FRandomStream& R)
		{
			float Top = -1e9f;
			int32 Bi = -1, Bw = 0, Bw2 = 0;
			bool bHi = false;
			for (int32 i = 0; i < Rows.Num(); ++i)
			{
				const FRow& S = Rows[i];
				if (Q.Floor >= 0 && S.Floor != Q.Floor) continue;
				for (int32 w = 1; w <= S.Left; ++w)
				{
					if (w * S.K < Q.Lo || w * S.K > Q.Hi || !Fits(Q.T, w, S.K)) continue;
					for (int32 w2 = Q.With == E::None ? 0 : 1; w2 <= (Q.With == E::None ? 0 : S.Left - w); ++w2)
					{
						if (w2 && (w2 * S.K < Q.WLo || w2 * S.K > Q.WHi || !Fits(Q.With, w2, S.K))) continue;
						const int32 Rest = S.Left - w - w2;
						if (Rest > 0 && Rest * S.K < 4) continue;
						for (int32 e = 0; e < 2; ++e)
						{
							const float Score = R.FRand() + (Rest == 0 ? .25f : 0.f) - (Q.bCore ? float(FVector2D::Distance(S.Mid(e == 1, w), FVector2D(.5, -.5))) * .30f : 0.f);
							if (Score > Top) { Top = Score; Bi = i; Bw = w; Bw2 = w2; bHi = e == 1; }
						}
					}
				}
			}
			if (Bi < 0) return false;
			FRow& S = Rows[Bi];
			TArray<FRow::FPart>& L = bHi ? S.Hi : S.Lo;
			// the partner may stand on either side
			if (Bw2 && R.FRand() < .5f && !Q.bCore) { L.Add({Q.With, Bw2}); L.Add({Q.T, Bw}); }
			else { L.Add({Q.T, Bw}); if (Bw2) L.Add({Q.With, Bw2}); }
			S.Left -= Bw + Bw2;
			return true;
		}

		/** Whatever is still empty gets rooms nobody can have enough of. */
		bool FillRows(TArray<FRow>& Rows, const TArray<FWish>& Pool, FRandomStream& R)
		{
			for (FRow& S : Rows)
			{
				for (int32 Guard = 0; S.Left > 0 && Guard < 40; ++Guard)
				{
					struct FPick { E T; int32 W; float Score; };
					FPick Best = {E::None, 0, -1.f};
					for (const FWish& Q : Pool)
					{
						if (Q.Floor >= 0 && Q.Floor != S.Floor) continue;
						for (int32 w = 1; w <= S.Left; ++w)
						{
							if (w * S.K < Q.Lo || w * S.K > Q.Hi || !Fits(Q.T, w, S.K)) continue;
							const int32 Rest = S.Left - w;
							const float Score = R.FRand() * (Rest == 0 ? 1.4f : Rest * S.K < 4 ? .05f : 1.f);
							if (Score > Best.Score) Best = {Q.T, w, Score};
						}
					}
					if (Best.T == E::None) break;
					(R.FRand() < .5f ? S.Lo : S.Hi).Add({Best.T, Best.W});
					S.Left -= Best.W;
				}
				if (S.Left > 0)
				{
					// a leftover slice widens the room beside it
					TArray<FRow::FPart>& L = S.Lo.Num() ? S.Lo : S.Hi;
					if (L.Num() == 0 || S.Left > 2) return false;
					L.Last().W += S.Left;
					S.Left = 0;
				}
			}
			return true;
		}

		void Collect(const TArray<FRow>& Rows, TArray<FTCRoom>& Out)
		{
			for (const FRow& S : Rows)
			{
				int32 I = 0;
				auto Add = [&](const FRow::FPart& P)
				{
					const FIntPoint A = S.A + S.Along * I, B = S.A + S.Along * (I + P.W - 1) + S.Deep * (S.K - 1);
					Out.Add(Make(P.T, S.Floor, FMath::Min(A.X, B.X), FMath::Min(A.Y, B.Y), FMath::Abs(A.X - B.X) + 1, FMath::Abs(A.Y - B.Y) + 1));
					I += P.W;
				};
				for (const FRow::FPart& P : S.Lo) Add(P);
				for (int32 i = S.Hi.Num() - 1; i >= 0; --i) Add(S.Hi[i]);
			}
		}

		/** Corridors as few straight pieces as possible. */
		void CollectHalls(FSheet S, TArray<FTCRoom>& Out)
		{
			if (S.Lobby.W > 1) for (int32 y = S.Lobby.Y; y < S.Lobby.Y + S.Lobby.H; ++y) for (int32 x = S.Lobby.X; x < S.Lobby.X + S.Lobby.W; ++x) S.Set(FIntPoint(x, y), CellRoom);
			while (S.Count(CellHall) > 0)
			{
				FIntPoint A(0, 0), D(1, 0);
				int32 N = 0;
				S.Each([&](const FIntPoint& P)
				{
					if (S.At(P) != CellHall) return;
					for (int32 d = 0; d < 2; ++d)
					{
						if (S.At(P - Way4[d]) == CellHall) continue;
						int32 n = 1;
						while (S.At(P + Way4[d] * n) == CellHall) ++n;
						if (n > N) { N = n; A = P; D = Way4[d]; }
					}
				});
				for (int32 i = 0; i < N; ++i) S.Set(A + D * i, CellRoom);
				Out.Add(Make(E::Corridor, S.Floor, A.X, A.Y, D.X ? N : 1, D.X ? 1 : N));
			}
		}

		/** What belongs where. Everything that is not listed here may end up anywhere. */
		void Wishes(ETCOfficeType Type, const FString& Spec, int32 Floors, FRandomStream& R, TArray<FWish>& Must, TArray<FWish>& Pool)
		{
			const bool bTall = Floors > 1;
			if (Type == ETCOfficeType::HQ)
			{
				Must = {
					// ground floor: what the wounded, the soldiers and the trucks need
					{E::Infirmary, 15, 22, 0}, {E::Workshop, 12, 20, 0}, {E::Storage, 6, 12, 0},
					{E::Barracks, 9, 15, 0, false, E::Armory, 6, 12},
					// upstairs: the command room, and quiet for those who sleep
					{E::Command, 18, 32, 1}, {E::Dormitory, 12, 24, 1}, {E::Dormitory, 12, 24, 1}, {E::Dormitory, 9, 20, 1},
					// next to the stairs
					{E::Restroom, 3, 6, 0, true}, {E::Restroom, 3, 6, 1, true},
					// anywhere
					{E::Cafeteria, 18, 28}, {E::Lab, 16, 26, -1, false, E::ServerRoom, 4, 10}, {E::Lab, 12, 22}, {E::Recreation, 12, 24}, {E::OpenOffice, 15, 30},
					{E::Radio, 4, 9}, {E::Meeting, 6, 12}, {E::Counseling, 3, 6},
					// an office for the first Director, upstairs
					{E::Director, 4, 9, 1}};
				Pool = {{E::Dormitory, 6, 20, 1}, {E::Dormitory, 6, 20, 1}, {E::Dormitory, 6, 16, 1}, {E::Storage, 2, 8}, {E::Meeting, 6, 10}, {E::OpenOffice, 9, 20}, {E::Recreation, 9, 16}, {E::Restroom, 2, 4}, {E::Counseling, 2, 6}, {E::Workshop, 6, 14, 0}, {E::Infirmary, 6, 12, 0}, {E::Lab, 9, 18}};
				return;
			}
			Must = {{E::Infirmary, 6, 12, 0}, {E::Restroom, 2, 4, 0, true}, {E::Cafeteria, 6, 12}, {E::Radio, 2, 6}};
			if (Type == ETCOfficeType::Military) Must.Add({E::Barracks, 6, 14, -1, false, E::Armory, 4, 10});
			else Must.Add({E::Storage, 4, 12, 0});
			if (Spec == TEXT("Medical")) Must.Add({E::Infirmary, 8, 16});
			else if (Spec == TEXT("Technology") || Spec == TEXT("Science")) Must.Add({E::Lab, 6, 14, -1, false, E::ServerRoom, 2, 8});
			else if (Spec == TEXT("Trade")) Must.Add({E::Storage, 6, 16, 0});
			else if (Spec == TEXT("Farming")) Must.Add({E::Hydroponics, 6, 14});
			else Must.Add({E::Workshop, 4, 12, 0});
			if (bTall)
			{
				Must.Append({{E::Command, 6, 14, 1}, {E::Dormitory, 8, 16, 1}, {E::Dormitory, 6, 14, 1}, {E::Restroom, 2, 4, 1, true}, {E::Recreation, 6, 14}});
			}
			else Must.Add({E::Dormitory, 6, 14});
			Pool = {{E::Dormitory, 6, 14, bTall ? 1 : -1}, {E::OpenOffice, 6, 16}, {E::Lab, 6, 14}, {E::Recreation, 6, 12}, {E::Storage, 2, 9}, {E::Workshop, 4, 12, 0}, {E::Meeting, 4, 9}, {E::Counseling, 2, 6}, {E::Restroom, 2, 4}, {E::Infirmary, 6, 10, 0}};
			if (Spec == TEXT("Medical")) Pool.Add({E::Infirmary, 6, 14});
			if (Spec == TEXT("Technology")) Pool.Append({{E::ServerRoom, 2, 8}, {E::Lab, 6, 14}});
			if (Spec == TEXT("Science")) Pool.Append({{E::Lab, 6, 16}, {E::Lab, 6, 14}});
			if (Spec == TEXT("Trade")) Pool.Append({{E::Storage, 4, 14}, {E::OpenOffice, 6, 16}});
			if (Spec == TEXT("Farming")) Pool.Add({E::Hydroponics, 6, 14});
			if (Type == ETCOfficeType::Military) Pool.Append({{E::Barracks, 6, 14}, {E::Armory, 4, 10}});
		}

		/** Corridors and rows of rooms for every floor. */
		bool Sketch(ETCOfficeType Type, int32 Floors, FRandomStream& R, TArray<FSheet>& Sheets, TArray<FRow>& Rows, TMap<FString, int32>& Why)
		{
			const bool bHQ = Type == ETCOfficeType::HQ;
			Sheets.Reset();
			Rows.Reset();
			for (int32 F = 0; F < Floors; ++F)
			{
				bool bOk = false;
				for (int32 Tries = 0; Tries < 200 && !bOk; ++Tries)
				{
					FSheet S;
					if (bHQ) S.Open(-9, -6, 18, 12, F);
					else S.Open(-6, -4, 12, 8, F);
					for (int32 y = -1; y <= 0; ++y) { S.Set({-1, y}, CellCore); S.Set({0, y}, CellCore); S.Set({1, y}, CellHall); }
					if (F == 0)
					{
						// the reception: behind the front doors, and straight on to the stairs
						const int32 Lw = bHQ ? R.RandRange(7, 9) : R.RandRange(4, 6), Lh = bHQ ? R.RandRange(3, 4) : 2;
						const int32 Lx = bHQ ? R.RandRange(2 - Lw, -2) : R.RandRange(FMath::Max(-5, 2 - Lw), -1);
						S.Lobby = Make(E::Lobby, 0, Lx, S.Y0 + S.H - Lh, Lw, Lh);
						for (int32 y = S.Lobby.Y; y < S.Lobby.Y + Lh; ++y) for (int32 x = Lx; x < Lx + Lw; ++x) S.Set({x, y}, CellHall);
						for (int32 y = 1; y < S.Lobby.Y; ++y) S.Set({1, y}, CellHall);
					}
					const int32 Deep = bHQ ? R.RandRange(3, 5) : R.RandRange(3, 4);
					if (!GrowHalls(S, R, Deep)) { ++Why.FindOrAdd(TEXT("- corridors do not reach everything")); continue; }
					const int32 Halls = S.Count(CellHall) - S.Lobby.Area() * (F == 0);
					if (Halls > S.W * S.H * (bHQ ? 24 : 27) / 100) { ++Why.FindOrAdd(TEXT("- too much corridor")); continue; }
					TArray<FRow> L;
					FSheet Cut = S;
					if (!CutRows(Cut, R, Deep, L)) { ++Why.FindOrAdd(TEXT("- a corner without a corridor")); continue; }
					for (int32 i = 0; i < Cut.G.Num(); ++i) S.G[i] = Cut.G[i];
					Rows.Append(L);
					Sheets.Add(S);
					bOk = true;
				}
				if (!bOk) return false;
			}
			return true;
		}

		/** Deals the rooms out to the rows. False when something important found no place. */
		bool Deal(ETCOfficeType Type, const FString& Spec, int32 Floors, FRandomStream& R, const TArray<FSheet>& Sheets, TArray<FRow> Rows, TArray<FTCRoom>& Out, TMap<FString, int32>& Why)
		{
			Out.Reset();
			TArray<FWish> Must, Pool;
			Wishes(Type, Spec, Floors, R, Must, Pool);
			// the big and the particular ones first
			for (int32 i = Must.Num() - 1; i > 0; --i) Must.Swap(i, R.RandRange(0, i));
			Must.StableSort([](const FWish& A, const FWish& B)
			{
				auto Key = [](const FWish& Q) { return (Q.bCore ? 1000 : 0) + (Q.With != E::None ? 200 : 0) + (Q.Floor >= 0 ? 40 : 0) + Q.Lo; };
				return Key(A) > Key(B);
			});
			for (const FWish& Q : Must) if (!Place(Rows, Q, R)) { ++Why.FindOrAdd(FString::Printf(TEXT("- no place for: %s"), TC::RoomName(Q.T))); return false; }
			if (!FillRows(Rows, Pool, R)) { ++Why.FindOrAdd(TEXT("- a gap nothing fits into")); return false; }
			for (const FSheet& S : Sheets)
			{
				Out.Add(Make(E::Stairs, S.Floor, -1, -1, 2, 2));
				if (S.Floor == 0) Out.Add(S.Lobby);
				CollectHalls(S, Out);
			}
			Collect(Rows, Out);
			return true;
		}

		void Basement(ETCOfficeType Type, FRandomStream& R, TArray<FTCRoom>& A)
		{
			// under the ground everything stays as it always was: the players dig their own rooms there
			if (Type == ETCOfficeType::HQ)
			{
				A.Append({Make(E::Stairs, -1, -1, -1, 2, 2), Make(E::Corridor, -1, 1, -2, 1, 4), Make(E::Corridor, -1, -5, 1, 6, 1), Make(E::Storage, -1, 2, -2, 3, 2), Make(E::Bunker, -1, 2, 0, 5, 3), Make(E::Storage, -1, -5, 2, 4, 3)});
			}
			else if (Type == ETCOfficeType::Military || R.FRand() < .5f)
			{
				A.Append({Make(E::Stairs, -1, -1, -1, 2, 2), Make(E::Corridor, -1, 1, -1, 1, 3), Make(Type == ETCOfficeType::Military ? E::Bunker : E::Storage, -1, 2, -1, 3, 3)});
			}
		}
	}

	int32 CountBeds(const FTCLayout& L) { int32 N = 0; for (const FTCSpotDef& S : L.Spots) N += S.Type == ETCSpot::Bed; return N; }

	/** Is there enough of everything the office starts with? Why = the first thing that is missing. */
	bool Serves(ETCOfficeType Type, const FTCLayout& L, FString& Why)
	{
		if (Type != ETCOfficeType::HQ) return true;
		int32 N[int32(ETCSpot::Count)] = {0}, U[16] = {0};
		for (const FTCSpotDef& S : L.Spots) ++N[int32(S.Type)];
		for (const FTCUseDef& Q : L.Uses) ++U[int32(Q.Type)];
		// 80 people arrive with the first world: beds for all, and a place to work for every trade
		const struct { ETCSpot T; int32 Min; const TCHAR* Name; } Need[] = {{ETCSpot::Bed, 98, TEXT("beds")}, {ETCSpot::Lab, 24, TEXT("lab places")}, {ETCSpot::Desk, 16, TEXT("desks")}, {ETCSpot::Eat, 22, TEXT("seats in the cafeteria")}, {ETCSpot::Bench, 5, TEXT("workbenches")}, {ETCSpot::Treat, 5, TEXT("treatment places")}, {ETCSpot::Patient, 4, TEXT("sick beds")}, {ETCSpot::Cook, 2, TEXT("stoves")}, {ETCSpot::Command, 4, TEXT("places at the war table")}, {ETCSpot::Relax, 12, TEXT("places to relax")}, {ETCSpot::Toilet, 4, TEXT("toilets")}, {ETCSpot::Counsel, 1, TEXT("a counselor's chair")}};
		if (!L.Pieces.ContainsByPredicate([](const FTCPiece& P) { return P.Mesh && FCString::Strcmp(P.Mesh, TEXT("Furniture/SM_Fur_ConferenceTableLong")) == 0; })) { Why = TEXT("0 long meeting tables"); return false; }
		if (N[int32(ETCSpot::Bed)] > 150) { Why = FString::Printf(TEXT("%d beds are too many"), N[int32(ETCSpot::Bed)]); return false; }
		for (const auto& Q : Need) if (N[int32(Q.T)] < Q.Min) { Why = FString::Printf(TEXT("%d %s"), N[int32(Q.T)], Q.Name); return false; }
		for (ETCUse Q : {ETCUse::Loadout, ETCUse::Ammo, ETCUse::Research, ETCUse::Radio, ETCUse::WarTable, ETCUse::Heal, ETCUse::Eat, ETCUse::Drink, ETCUse::Sleep, ETCUse::Relax}) if (U[int32(Q)] == 0) { Why = FString::Printf(TEXT("nothing to use of kind %d"), int32(Q)); return false; }
		return true;
	}

	TArray<FTCRoom> Random(ETCOfficeType Type, const FString& Spec, int32 Seed, int32 Layout, FTCRollStats* Stats)
	{
		FRandomStream R(int32(uint32(Layout) * 92821u + uint32(Seed) * 7919u));
		R.FRand();
		const int32 Floors = Type == ETCOfficeType::HQ || Type == ETCOfficeType::Bustling || Type == ETCOfficeType::Military || R.FRand() < .5f ? 2 : 1;
		const FRandomStream Below(int32(uint32(Layout) * 31u + uint32(Seed)));
		FTCRollStats Mine;
		FTCRollStats& St = Stats ? *Stats : Mine;
		TArray<FSheet> Sheets;
		TArray<FRow> Rows;
		for (St.Tries = 1; St.Tries <= 900; ++St.Tries)
		{
			TArray<FTCRoom> A;
			// a sketch is worth a few attempts to furnish it with rooms
			if (St.Tries % 6 == 1 && !Sketch(Type, Floors, R, Sheets, Rows, St.Why)) { ++St.Misfits; St.Tries += 5; continue; }
			if (!Deal(Type, Spec, Floors, R, Sheets, Rows, A, St.Why)) { ++St.Misfits; continue; }
			FRandomStream Q = Below;
			Basement(Type, Q, A);
			for (int32 i = 0; i < A.Num(); ++i) A[i].Id = i + 1;
			// furnish it, walk through it, and push the furniture around where somebody cannot get through
			FTCLayout L;
			FTCPlanReport Rep;
			bool bOk = false;
			for (int32 Round = 0; Round < 7; ++Round)
			{
				if (Round > 0) for (FTCRoom& X : A) if (X.Floor >= 0 && Rep.Cramped.Contains(X.Id)) ++X.Look;
				Rep = FTCPlanReport();
				Build(A, {}, FurnishSeed(Seed - 1), Type, false, L, Layout, &Rep);
				if (Rep.Shut > 0) break;
				if (Rep.Cramped.Num() == 0) { bOk = true; break; }
			}
			// what is left over may not be more than a chair in a corner
			if (!bOk && Rep.Shut == 0 && Rep.Blocked == 0 && Rep.CutOff < 5.f && Rep.Lost * 100 <= Rep.Places) bOk = true;
			if (!bOk)
			{
				++St.Unreachable;
				++St.Why.FindOrAdd(Rep.Shut ? TEXT("rooms shut") : Rep.Blocked ? TEXT("doors blocked") : Rep.CutOff >= 5.f ? TEXT("part of a room cut off") : TEXT("places lost"));
				for (int32 Id : Rep.Cramped) if (const FTCRoom* X = A.FindByPredicate([Id](const FTCRoom& Q) { return Q.Id == Id; })) ++St.Why.FindOrAdd(FString::Printf(TEXT("cramped %s %dx%d floor %d"), TC::RoomName(X->Type), FMath::Max(X->W, X->H), FMath::Min(X->W, X->H), X->Floor));
				continue;
			}
			FString Why;
			if (!Serves(Type, L, Why)) { ++St.Lacking; St.Why.FindOrAdd(Why.RightChop(Why.Find(TEXT(" ")) + 1))++; continue; }
			St.Beds = CountBeds(L);
			St.Lost = Rep.Lost;
			return A;
		}
		UE_LOG(LogTC, Warning, TEXT("No random floor plan found for layout %d, using the fixed one (%d misfits, %d not reachable, %d lacking something)"), Layout, St.Misfits, St.Unreachable, St.Lacking);
		return {};
	}
}
