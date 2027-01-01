#include "TCServer.h"
#include "TrollgeCivilization.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"

bool FTCServer::Is() { return IsRunningDedicatedServer(); }

FString FTCServer::Key(const FString& Password)
{
	if (Password.IsEmpty()) return FString();
	const FTCHARToUTF8 U(*(TEXT("Trollge Civilization|") + Password));
	FSHAHash H;
	FSHA1::HashBuffer(U.Get(), U.Length(), H.Hash);
	return H.ToString();
}

static const TCHAR* GServerIni = TEXT(R"(; Trollge Civilization, settings of this server. Restart the server after a change.

; the world is kept in SaveGames/<World>.sav; another name here starts another world
World = ServerWorld
Name = Our office

; Directors have to type this in the join screen. Empty = everybody who knows the address may come in
Password = %s

MaxPlayers = 4

; how often per second the world is computed; 20 is enough for a slow processor
TickRate = 30

; after this many seconds without a Director the world rests: no raids, nobody dies.
; The staff's work for that time is added when somebody comes back, see OfflineHours
RestAfter = 60

; changes the difficulty of the world that is already there: 0 Calm, 1 Normal, 2 Hard, 3 Nightmare. Empty = it stays as it is
WorldDifficulty =
; the same for how fast the Trollge multiply (0 to 4; Normal is 1, Nightmare 2) and for how many there can be (200 to 6000)
WorldGrowth =
WorldTrollCap =
; 1 = the colleague who was fired is back at his desk the next time the world is loaded. Set it back to 0 afterwards
RehireTroy = 0

; ---- everything below only counts when a new world is made

; 0 Calm, 1 Normal, 2 Hard, 3 Nightmare. Sets health, damage and growth of the Trollge
Difficulty = 2
; how many Trollge there are at the start, and the most there can be
StartTrolls = 36
TrollCap = 3000
; real minutes per game day
DayMinutes = 24
; game hours the staff work on for every real hour nobody is online (0 = the world stands still). At most 3 game days are added at once
OfflineHours = 24
; the dead rise as Trollge
Infection = true
; everything unlocked and free
Sandbox = false
; the offices keep the names they always had
OriginalNames = false
)");

const FTCServer& FTCServer::Get()
{
	static FTCServer S;
	static bool bRead = false;
	if (bRead) return S;
	bRead = true;
	const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Server.ini"));
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *Path))
	{
		// never open to everybody by accident: the first password is made up
		static const TCHAR Pool[] = TEXT("abcdefghjkmnpqrstuvwxyz23456789");
		FString P;
		const FGuid A = FGuid::NewGuid(), B = FGuid::NewGuid();
		for (int32 i = 0; i < 12; ++i) P.AppendChar(Pool[((i < 4 ? A.A >> (i * 8) : i < 8 ? A.D >> ((i - 4) * 8) : B.A >> ((i - 8) * 8)) & 255) % 31]);
		Text = FString(GServerIni).Replace(TEXT("%s"), *P);
		const bool b = FFileHelper::SaveStringToFile(Text, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		UE_LOG(LogTC, Display, TEXT("%s: %s. The password to join is in there."), b ? TEXT("New settings file") : TEXT("COULD NOT WRITE the settings file"), *Path);
	}
	TMap<FString, FString> V;
	TArray<FString> Lines;
	Text.ParseIntoArrayLines(Lines);
	for (const FString& L : Lines)
	{
		FString K, X;
		if (!L.TrimStart().StartsWith(TEXT(";")) && L.Split(TEXT("="), &K, &X)) V.Add(K.TrimStartAndEnd().ToLower(), X.TrimStartAndEnd());
	}
	auto Str = [&](const TCHAR* K, const TCHAR* D) { const FString* X = V.Find(FString(K).ToLower()); return X ? *X : FString(D); };
	auto Num = [&](const TCHAR* K, double D, double Lo, double Hi) { const FString* X = V.Find(FString(K).ToLower()); return FMath::Clamp(X && !X->IsEmpty() ? FCString::Atod(**X) : D, Lo, Hi); };
	auto Yes = [&](const TCHAR* K, bool D) { const FString* X = V.Find(FString(K).ToLower()); return X && !X->IsEmpty() ? X->ToBool() : D; };
	S.World = FPaths::MakeValidFileName(Str(TEXT("World"), TEXT("ServerWorld"))).Replace(TEXT(" "), TEXT("_"));
	if (S.World.IsEmpty()) S.World = TEXT("ServerWorld");
	S.Name = Str(TEXT("Name"), TEXT("Our office")).Left(40);
	S.Password = Str(TEXT("Password"), TEXT(""));
	S.MaxPlayers = int32(Num(TEXT("MaxPlayers"), 4, 1, 16));
	S.TickRate = int32(Num(TEXT("TickRate"), 30, 10, 60));
	S.RestAfter = float(Num(TEXT("RestAfter"), 60, 5, 86400));
	S.Change = int32(Num(TEXT("WorldDifficulty"), -1, -1, 3));
	S.ChangeGrowth = float(Num(TEXT("WorldGrowth"), -1, -1, 4));
	S.bRehire = Num(TEXT("RehireTroy"), 0, 0, 1) > 0;
	S.ChangeCap = int32(Num(TEXT("WorldTrollCap"), -1, -1, 6000));
	S.Rules.SetDifficulty(uint8(Num(TEXT("Difficulty"), 2, 0, 3)));
	S.Rules.StartTrolls = int32(Num(TEXT("StartTrolls"), 36, 4, 400));
	S.Rules.TrollCap = int32(Num(TEXT("TrollCap"), 3000, 200, 6000));
	S.Rules.DayMinutes = float(Num(TEXT("DayMinutes"), 24, 6, 90));
	S.Rules.OfflineHours = float(Num(TEXT("OfflineHours"), 24, 0, 48));
	S.Rules.bInfection = Yes(TEXT("Infection"), true);
	S.Rules.bCreative = Yes(TEXT("Sandbox"), false);
	S.Rules.bOriginalNames = Yes(TEXT("OriginalNames"), false);
	UE_LOG(LogTC, Display, TEXT("Server settings from %s: world %s, %d players, %s"), *Path, *S.World, S.MaxPlayers, S.Password.IsEmpty() ? TEXT("NO PASSWORD, everybody who knows the address can join") : TEXT("with a password"));
	return S;
}

void FTCServer::Backup(const FString& Slot)
{
	// one copy for every day of the week
	const FString Dir = FPaths::ProjectSavedDir() / TEXT("SaveGames"), From = Dir / Slot + TEXT(".sav");
	static const TCHAR* Day[] = {TEXT("Monday"), TEXT("Tuesday"), TEXT("Wednesday"), TEXT("Thursday"), TEXT("Friday"), TEXT("Saturday"), TEXT("Sunday")};
	const FString To = FPaths::ProjectSavedDir() / TEXT("Backups") / FString::Printf(TEXT("%s_%s.sav"), *Slot, Day[int32(FDateTime::Now().GetDayOfWeek()) % 7]);
	if (IFileManager::Get().FileExists(*From) && IFileManager::Get().Copy(*To, *From, true) != COPY_OK) UE_LOG(LogTC, Warning, TEXT("No copy of the world could be made at %s"), *To);
}
