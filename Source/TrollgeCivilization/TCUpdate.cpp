#include "TCUpdate.h"
#include "TrollgeCivilization.h"
#include "TCStyle.h"
#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/NetworkVersion.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

static const TCHAR* const UpdateLatest = TEXT("https://api.github.com/repos/Wmelon1/trollge-civilization/releases/latest");
static const TCHAR* const UpdateFrom = TEXT("https://github.com/Wmelon1/trollge-civilization/releases/download/");

/** Runs after the game has closed: checks the download, puts the new files in the place of the old ones, and puts everything back when something goes wrong. */
static const TCHAR* const UpdateScript = TEXT(R"PS(param([int]$GamePid, [string]$Zip, [string]$Hash, [string]$To, [string]$Version)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
try { $Host.UI.RawUI.WindowTitle = 'Trollge Civilization ' + $Version } catch {}
Write-Host ''
Write-Host ('  Trollge Civilization is being updated to ' + $Version + '.')
Write-Host '  Your worlds and settings stay as they are. The game starts again by itself.'
Write-Host ''
$New = Join-Path $To '.update_new'
$Old = Join-Path $To '.update_old'
$Done = @()
$Now = $null
try {
    try { Wait-Process -Id $GamePid -Timeout 180 } catch {}
    Start-Sleep -Milliseconds 800
    Write-Host '  Checking the download...'
    if ($Hash -and ((Get-FileHash -Algorithm SHA256 -LiteralPath $Zip).Hash -ne $Hash)) { throw 'The download is damaged. Please try again.' }
    foreach ($d in $New, $Old) { if (Test-Path -LiteralPath $d) { Remove-Item -LiteralPath $d -Recurse -Force } ; New-Item -ItemType Directory -Path $d | Out-Null }
    Write-Host '  Unpacking...'
    $tar = Join-Path $env:SystemRoot 'System32\tar.exe'
    $ok = $false
    if (Test-Path -LiteralPath $tar) { & $tar -xf $Zip -C $New ; $ok = ($LASTEXITCODE -eq 0) }
    if (-not $ok) { Expand-Archive -LiteralPath $Zip -DestinationPath $New -Force }
    $Src = $New
    if (-not (Test-Path -LiteralPath (Join-Path $Src 'TrollgeCivilization.exe'))) {
        $Src = Get-ChildItem -LiteralPath $New -Directory | Where-Object { Test-Path -LiteralPath (Join-Path $_.FullName 'TrollgeCivilization.exe') } | Select-Object -First 1 -ExpandProperty FullName
        if (-not $Src) { throw 'There is no game in the download.' }
    }
    Write-Host '  Exchanging the files...'
    foreach ($i in Get-ChildItem -LiteralPath $Src -Force) {
        $Now = $i.Name
        $t = Join-Path $To $Now
        if (Test-Path -LiteralPath $t) {
            for ($k = 0; ; $k++) { try { Move-Item -LiteralPath $t -Destination (Join-Path $Old $Now) ; break } catch { if ($k -ge 20) { throw } ; Start-Sleep -Milliseconds 500 } }
        }
        Move-Item -LiteralPath $i.FullName -Destination $t
        $Done += $Now
        $Now = $null
    }
    # worlds that live inside the game's own folder
    $s = Join-Path $Old 'TrollgeCivilization\Saved'
    if ((Test-Path -LiteralPath $s) -and -not (Test-Path -LiteralPath (Join-Path $To 'TrollgeCivilization\Saved'))) { Move-Item -LiteralPath $s -Destination (Join-Path $To 'TrollgeCivilization\Saved') }
    foreach ($d in $New, $Old) { try { Remove-Item -LiteralPath $d -Recurse -Force } catch {} }
    try { Remove-Item -LiteralPath $Zip -Force } catch {}
    Write-Host '  Done.'
}
catch {
    $what = $_.Exception.Message
    foreach ($n in $Done) {
        try {
            if (Test-Path -LiteralPath (Join-Path $Old $n)) { Remove-Item -LiteralPath (Join-Path $To $n) -Recurse -Force ; Move-Item -LiteralPath (Join-Path $Old $n) -Destination (Join-Path $To $n) }
        } catch {}
    }
    if ($Now -and (Test-Path -LiteralPath (Join-Path $Old $Now)) -and -not (Test-Path -LiteralPath (Join-Path $To $Now))) { try { Move-Item -LiteralPath (Join-Path $Old $Now) -Destination (Join-Path $To $Now) } catch {} }
    try { Remove-Item -LiteralPath $New -Recurse -Force } catch {}
    try { if ((Test-Path -LiteralPath $Old) -and -not (Get-ChildItem -LiteralPath $Old -Force)) { Remove-Item -LiteralPath $Old -Force } } catch {}
    Write-Host ''
    Write-Host ('  The update did not work: ' + $what)
    Write-Host '  Nothing has been changed. You can also download the new version from GitHub.'
    if (-not $env:TC_UPDATE_TEST) { Read-Host '  Press Enter to start the game' | Out-Null }
}
Start-Process -FilePath (Join-Path $To 'TrollgeCivilization.exe') -WorkingDirectory $To
)PS");

FTCUpdate& FTCUpdate::Get()
{
	static FTCUpdate U;
	return U;
}

bool FTCUpdate::Newer(const FString& A, const FString& B)
{
	TArray<FString> X, Y;
	A.ParseIntoArray(X, TEXT("."));
	B.ParseIntoArray(Y, TEXT("."));
	for (int32 i = 0; i < FMath::Max(X.Num(), Y.Num()); ++i)
	{
		const int32 N = X.IsValidIndex(i) ? FCString::Atoi(*X[i]) : 0, M = Y.IsValidIndex(i) ? FCString::Atoi(*Y[i]) : 0;
		if (N != M) return N > M;
	}
	return false;
}

FString FTCUpdate::Zip() const { return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Update") / FString::Printf(TEXT("TrollgeCivilization-%s.zip"), *Version)); }

/** The folder the player unpacked the game into. */
FString FTCUpdate::Home() const
{
	const FString R = FPaths::ConvertRelativePathToFull(FPaths::RootDir());
	return FPaths::FileExists(R / TEXT("TrollgeCivilization.exe")) ? R : FString();
}

void FTCUpdate::Fail(const FString& Text)
{
	Why = Text;
	Step = EStep::Failed;
	Load.Reset();
	UE_LOG(LogTC, Display, TEXT("Update: %s"), *Text);
}

void FTCUpdate::Look()
{
	if (bLooked) return;
	bLooked = true;
#if PLATFORM_WINDOWS
	FString From = UpdateLatest, Test;
	// tests: only from this computer
	const bool bTest = FParse::Value(FCommandLine::Get(), TEXT("-TCUpdate="), Test) && Test.StartsWith(TEXT("http://127.0.0.1:"));
	if (bTest) From = Test;
	else if (Home().IsEmpty() || FParse::Param(FCommandLine::Get(), TEXT("NoUpdate")) || FParse::Value(FCommandLine::Get(), TEXT("-TCScript="), Test)) return;
	const auto R = FHttpModule::Get().CreateRequest();
	R->SetURL(From);
	R->SetVerb(TEXT("GET"));
	R->SetHeader(TEXT("User-Agent"), TEXT("TrollgeCivilization-Updater"));
	R->SetHeader(TEXT("Accept"), TEXT("application/vnd.github+json"));
	R->SetTimeout(12.f);
	R->OnProcessRequestComplete().BindLambda([this, bTest](FHttpRequestPtr, FHttpResponsePtr A, bool bOk)
	{
		if (!bOk || !A.IsValid() || A->GetResponseCode() != 200) { UE_LOG(LogTC, Display, TEXT("Update: nothing heard from GitHub (%d)"), A.IsValid() ? A->GetResponseCode() : 0); return; }
		TSharedPtr<FJsonObject> J;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(A->GetContentAsString()), J) || !J.IsValid()) return;
		FString Tag;
		J->TryGetStringField(TEXT("tag_name"), Tag);
		Tag.RemoveFromStart(TEXT("v"));
		const FString Mine = FNetworkVersion::GetProjectVersion();
		UE_LOG(LogTC, Display, TEXT("Update: this is %s, the newest release is %s"), *Mine, *Tag);
		if (Tag.IsEmpty() || !Newer(Tag, Mine)) return;
		const TArray<TSharedPtr<FJsonValue>>* L = nullptr;
		if (!J->TryGetArrayField(TEXT("assets"), L)) return;
		for (const TSharedPtr<FJsonValue>& V : *L)
		{
			const TSharedPtr<FJsonObject>* O = nullptr;
			if (!V.IsValid() || !V->TryGetObject(O)) continue;
			FString Name, Link, Sum;
			(*O)->TryGetStringField(TEXT("name"), Name);
			(*O)->TryGetStringField(TEXT("browser_download_url"), Link);
			(*O)->TryGetStringField(TEXT("digest"), Sum);
			if (!Name.EndsWith(TEXT("-Windows.zip")) || !(Link.StartsWith(UpdateFrom) || (bTest && Link.StartsWith(TEXT("http://127.0.0.1:"))))) continue;
			// without the number to compare with nothing is installed
			if (!Sum.RemoveFromStart(TEXT("sha256:")) || Sum.Len() != 64) continue;
			double Bytes = 0.0;
			(*O)->TryGetNumberField(TEXT("size"), Bytes);
			Url = Link;
			Hash = Sum;
			Size = int64(Bytes);
			Version = Tag;
			// downloaded last time, but the game was closed before it could be put in place
			Step = Size > 0 && IFileManager::Get().FileSize(*Zip()) == Size ? EStep::Ready : EStep::Found;
			break;
		}
	});
	R->ProcessRequest();
#endif
}

void FTCUpdate::Download()
{
	if (Step != EStep::Found && Step != EStep::Failed) return;
	Got = 0;
	Why.Empty();
	const FString To = Home();
	if (To.IsEmpty()) { Fail(TEXT("The game's folder was not found. Please download the new version from GitHub.")); return; }
	// may we write there at all?
	const FString Probe = To / TEXT(".update_probe");
	if (!FFileHelper::SaveStringToFile(TEXT("x"), *Probe)) { Fail(TEXT("Windows does not let the game change its own folder. Move it out of Program Files, or download the new version from GitHub.")); return; }
	IFileManager::Get().Delete(*Probe);
	uint64 Total = 0, Free1 = 0, Free2 = 0;
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(Zip()), true);
	FPlatformMisc::GetDiskTotalAndFreeSpace(FPaths::GetPath(Zip()), Total, Free1);
	FPlatformMisc::GetDiskTotalAndFreeSpace(To, Total, Free2);
	if (Free1 < uint64(Size) * 11 / 10 || Free2 < uint64(Size) * 3) { Fail(FString::Printf(TEXT("Not enough space on the disk: %.0f GB are needed for a moment."), FMath::CeilToDouble(Size * 4.0 / 1e9))); return; }
	FArchive* F = IFileManager::Get().CreateFileWriter(*(Zip() + TEXT(".part")));
	if (!F) { Fail(TEXT("The download could not be written.")); return; }
	const TSharedRef<FArchive> File = MakeShareable(F);
	Load = FHttpModule::Get().CreateRequest();
	Load->SetURL(Url);
	Load->SetVerb(TEXT("GET"));
	Load->SetHeader(TEXT("User-Agent"), TEXT("TrollgeCivilization-Updater"));
	Load->SetTimeout(6.f * 3600.f);
	Load->SetActivityTimeout(60.f);
	Load->SetResponseBodyReceiveStream(File);
	Load->OnRequestProgress64().BindLambda([this](FHttpRequestPtr, uint64, uint64 N) { Got = int64(N); });
	Load->OnProcessRequestComplete().BindLambda([this, File](FHttpRequestPtr, FHttpResponsePtr A, bool bOk)
	{
		File->Close();
		if (Step != EStep::Loading) { IFileManager::Get().Delete(*(Zip() + TEXT(".part"))); return; }
		const int64 N = IFileManager::Get().FileSize(*(Zip() + TEXT(".part")));
		if (!bOk || !A.IsValid() || A->GetResponseCode() != 200 || N != Size) { IFileManager::Get().Delete(*(Zip() + TEXT(".part"))); Fail(TEXT("The download broke off. Is the internet still there?")); return; }
		if (!IFileManager::Get().Move(*Zip(), *(Zip() + TEXT(".part")), true)) { Fail(TEXT("The download could not be written.")); return; }
		Load.Reset();
		Step = EStep::Ready;
		UE_LOG(LogTC, Display, TEXT("Update: %s has arrived"), *Version);
	});
	Step = EStep::Loading;
	Load->ProcessRequest();
}

void FTCUpdate::Cancel()
{
	if (Step != EStep::Loading) return;
	Step = EStep::Found;
	if (Load.IsValid()) Load->CancelRequest();
	Load.Reset();
}

void FTCUpdate::Install()
{
	if (Step != EStep::Ready) return;
	const FString To = Home(), Script = FPaths::GetPath(Zip()) / TEXT("update.ps1");
	if (To.IsEmpty() || !FFileHelper::SaveStringToFile(UpdateScript, *Script, FFileHelper::EEncodingOptions::ForceUTF8)) { Fail(TEXT("The update could not be started.")); return; }
	auto Q = [](FString S) { FPaths::NormalizeFilename(S); S.RemoveFromEnd(TEXT("/")); return TEXT("\"") + S + TEXT("\""); };
	const FString Args = FString::Printf(TEXT("-NoProfile -ExecutionPolicy Bypass -File %s -GamePid %u -Zip %s -Hash %s -To %s -Version %s"), *Q(Script), FPlatformProcess::GetCurrentProcessId(), *Q(Zip()), *Hash, *Q(To), *Version);
	const FString Shell = FPlatformMisc::GetEnvironmentVariable(TEXT("SystemRoot")) / TEXT("System32/WindowsPowerShell/v1.0/powershell.exe");
	FProcHandle P = FPlatformProcess::CreateProc(*Shell, *Args, true, false, false, nullptr, 0, nullptr, nullptr);
	if (!P.IsValid()) { Fail(TEXT("The update could not be started.")); return; }
	UE_LOG(LogTC, Display, TEXT("Update: closing for %s"), *Version);
	FPlatformMisc::RequestExit(false);
}

TSharedRef<SWidget> FTCUpdate::Card()
{
	using namespace TCS;
	FTCUpdate* U = &Get();
	auto When = [U](std::initializer_list<EStep> L) { TArray<EStep> S(L); return TAttribute<EVisibility>::CreateLambda([U, S] { return S.Contains(U->Step) ? EVisibility::Visible : EVisibility::Collapsed; }); };
	auto Gb = [](int64 B) { return FString::Printf(TEXT("%.2f GB"), B / 1e9); };
	return SNew(SBox).WidthOverride(400).Visibility_Lambda([U] { return U->Step == EStep::Nothing || U->bLater ? EVisibility::Collapsed : EVisibility::Visible; })
	[
		SNew(SBorder).BorderImage(Box(Panel, 10.f, Accent, 1.5f)).Padding(18)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Live([U] { return FString::Printf(TEXT("Version %s is out"), *U->Version); }, 18, White, true)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 5, 0, 12)[SNew(STextBlock).AutoWrapText(true).Font(Font(12)).ColorAndOpacity(Dim).Text_Lambda([U, Gb]
			{
				switch (U->Step)
				{
				case EStep::Found: return FText::FromString(FString::Printf(TEXT("You have %s. The game downloads %s, closes, and starts again. Your worlds and settings stay."), *FNetworkVersion::GetProjectVersion(), *Gb(U->Size)));
				case EStep::Loading: return FText::FromString(FString::Printf(TEXT("%s of %s. You can play meanwhile."), *Gb(U->Got), *Gb(U->Size)));
				case EStep::Ready: return FText::FromString(TEXT("Everything has arrived. The game closes for a minute and starts again by itself."));
				default: return FText::FromString(U->Why);
				}
			})]
			+ SVerticalBox::Slot().AutoHeight()[SNew(SBox).Visibility(When({EStep::Loading}))[SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)[Bar([U] { return U->Size > 0 ? float(double(U->Got) / U->Size) : 0.f; }, [] { return Accent; }, 7.f)]
				+ SVerticalBox::Slot().AutoHeight()[Btn(TEXT("Stop"), [U] { U->Cancel(); }, &Ghost(), 13)]]]
			+ SVerticalBox::Slot().AutoHeight()[SNew(SBox).Visibility(When({EStep::Found, EStep::Failed}))[SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, 8, 0)[Btn(TEXT("Update now"), [U] { U->Download(); }, &Primary(), 14)]
				+ SHorizontalBox::Slot().FillWidth(.7f)[Btn(TEXT("Later"), [U] { U->bLater = true; }, nullptr, 14)]]]
			+ SVerticalBox::Slot().AutoHeight()[SNew(SBox).Visibility(When({EStep::Ready}))[SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, 8, 0)[Btn(TEXT("Restart and update"), [U] { U->Install(); }, &Primary(), 14)]
				+ SHorizontalBox::Slot().FillWidth(.7f)[Btn(TEXT("Later"), [U] { U->bLater = true; }, nullptr, 14)]]]
		]
	];
}
