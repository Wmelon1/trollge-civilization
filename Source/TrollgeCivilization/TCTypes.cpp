#include "TCTypes.h"

namespace TC
{
	const TCHAR* RoleName(ETCRole R)
	{
		static const TCHAR* N[] = {TEXT("Civilian"), TEXT("Researcher"), TEXT("Doctor"), TEXT("Military Director"), TEXT("Civilian Manager"), TEXT("Guard"), TEXT("Soldier"), TEXT("Supersoldier"), TEXT("Engineer"), TEXT("Farmer"), TEXT("Cook"), TEXT("Radio Operator"), TEXT("Counselor")};
		return R < ETCRole::Count ? N[int32(R)] : TEXT("?");
	}
	const TCHAR* RoleShort(ETCRole R)
	{
		static const TCHAR* N[] = {TEXT("CIV"), TEXT("RES"), TEXT("DOC"), TEXT("MIL"), TEXT("MGR"), TEXT("GRD"), TEXT("SOL"), TEXT("SUP"), TEXT("ENG"), TEXT("FRM"), TEXT("COK"), TEXT("RAD"), TEXT("CNS")};
		return R < ETCRole::Count ? N[int32(R)] : TEXT("?");
	}
	FLinearColor RoleColor(ETCRole R)
	{
		static const FLinearColor C[] = {{.62f, .66f, .70f}, {.25f, .75f, .95f}, {.95f, .95f, .95f}, {.95f, .72f, .18f}, {.72f, .55f, .95f}, {.30f, .48f, .85f}, {.48f, .62f, .28f}, {.95f, .30f, .22f}, {.98f, .55f, .12f}, {.45f, .80f, .30f}, {.95f, .82f, .62f}, {.35f, .90f, .75f}, {.95f, .55f, .75f}};
		return R < ETCRole::Count ? C[int32(R)] : FLinearColor::White;
	}
	const TCHAR* ResName(ETCRes R)
	{
		static const TCHAR* N[] = {TEXT("Money"), TEXT("Food"), TEXT("Water"), TEXT("Medicine"), TEXT("Materials"), TEXT("Ammo"), TEXT("Power"), TEXT("Samples")};
		return R < ETCRes::Count ? N[int32(R)] : TEXT("?");
	}
	FLinearColor ResColor(ETCRes R)
	{
		static const FLinearColor C[] = {{.98f, .80f, .25f}, {.95f, .52f, .22f}, {.28f, .66f, .98f}, {.95f, .32f, .38f}, {.72f, .66f, .58f}, {.80f, .78f, .35f}, {.98f, .92f, .38f}, {.70f, .45f, .98f}};
		return R < ETCRes::Count ? C[int32(R)] : FLinearColor::White;
	}
	const TCHAR* PhaseName(ETCPhase P)
	{
		static const TCHAR* N[] = {TEXT("Docile"), TEXT("Hostile"), TEXT("Reformed"), TEXT("Tangled")};
		return P < ETCPhase::Count ? N[int32(P)] : TEXT("?");
	}
	const TCHAR* RoomName(ETCRoom R)
	{
		static const TCHAR* N[] = {TEXT("Empty"), TEXT("Corridor"), TEXT("Lobby"), TEXT("Stairwell"), TEXT("Open Office"), TEXT("Meeting Room"), TEXT("Command Center"), TEXT("Research Lab"), TEXT("Infirmary"), TEXT("Cafeteria"), TEXT("Barracks"), TEXT("Dormitory"), TEXT("Armory"), TEXT("Storage"), TEXT("Radio Room"), TEXT("Workshop"), TEXT("Recreation"), TEXT("Restrooms"), TEXT("Server Room"), TEXT("Containment"), TEXT("Hydroponics"), TEXT("Power Plant"), TEXT("Water Plant"), TEXT("Safe Bunker"), TEXT("Superweapon Lab"), TEXT("Counseling"), TEXT("Garage"), TEXT("Soldier Lab"), TEXT("Director's Office"), TEXT("Shooting Range")};
		return R < ETCRoom::Count ? N[int32(R)] : TEXT("?");
	}
	const TCHAR* TaskName(ETCTask T)
	{
		static const TCHAR* N[] = {TEXT("Idle"), TEXT("Working"), TEXT("Eating"), TEXT("Sleeping"), TEXT("Relaxing"), TEXT("Getting treated"), TEXT("Walking around"), TEXT("Following"), TEXT("Holding position"), TEXT("Guarding"), TEXT("Patrolling"), TEXT("On squad duty"), TEXT("Fighting"), TEXT("Fleeing"), TEXT("Repairing"), TEXT("Boarding"), TEXT("Talking"), TEXT("Dead"), TEXT("In the Soldier Lab")};
		return N[int32(T)];
	}
	const TCHAR* FormationName(ETCFormation F)
	{
		static const TCHAR* N[] = {TEXT("Phalanx"), TEXT("Line"), TEXT("Column"), TEXT("Wedge"), TEXT("Circle"), TEXT("Loose")};
		return F < ETCFormation::Count ? N[int32(F)] : TEXT("?");
	}
	const TCHAR* OrderName(ETCSquadOrder O)
	{
		static const TCHAR* N[] = {TEXT("Follow me"), TEXT("Hold position"), TEXT("Move to"), TEXT("Attack-move"), TEXT("Charge"), TEXT("Defend area"), TEXT("Return home")};
		return O < ETCSquadOrder::Count ? N[int32(O)] : TEXT("?");
	}
	const TCHAR* WeatherName(ETCWeather W)
	{
		static const TCHAR* N[] = {TEXT("Clear"), TEXT("Cloudy"), TEXT("Fog"), TEXT("Rain"), TEXT("Storm"), TEXT("Ink Rain")};
		return N[int32(W)];
	}
	const TCHAR* OfficeTypeName(ETCOfficeType T)
	{
		static const TCHAR* N[] = {TEXT("Headquarters"), TEXT("Bustling"), TEXT("Struggling"), TEXT("Military"), TEXT("Abandoned"), TEXT("Overrun")};
		return N[int32(T)];
	}
	FLinearColor AlertColor(ETCAlert A)
	{
		static const FLinearColor C[] = {{.75f, .80f, .85f}, {.40f, .92f, .50f}, {.98f, .75f, .20f}, {.98f, .25f, .18f}, {.35f, .75f, .98f}, {.40f, .95f, .80f}, {.85f, .65f, .98f}};
		return C[int32(A)];
	}
	FString Num(float V)
	{
		const float A = FMath::Abs(V);
		if (A >= 1000000.f) return FString::Printf(TEXT("%.1fM"), V / 1000000.f);
		if (A >= 10000.f) return FString::Printf(TEXT("%.1fk"), V / 1000.f);
		if (A < 10.f && A > 0.f && FMath::Abs(V - FMath::RoundToFloat(V)) > .05f) return FString::Printf(TEXT("%.1f"), V);
		return FString::Printf(TEXT("%d"), FMath::RoundToInt(V));
	}
	FString Goods(const FTCStock& S)
	{
		FString T;
		for (int32 i = 0; i < 8; ++i) if (S.V[i] >= .5f) T += FString::Printf(TEXT("%s%s %s"), T.IsEmpty() ? TEXT("") : TEXT(", "), *Num(S.V[i]), *FString(ResName(ETCRes(i))).ToLower());
		return T;
	}
	bool IsCombatRole(ETCRole R)
	{
		return R == ETCRole::Guard || R == ETCRole::Soldier || R == ETCRole::Supersoldier || R == ETCRole::MilitaryDirector;
	}
}
