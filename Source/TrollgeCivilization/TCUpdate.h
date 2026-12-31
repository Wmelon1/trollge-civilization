#pragma once

#include "CoreMinimal.h"

class SWidget;

/** Looks for a newer release on GitHub at every start of the game, and replaces the game's files with it when the player wants that. Windows, packaged games only. */
class FTCUpdate
{
public:
	enum class EStep : uint8 { Nothing, Found, Loading, Ready, Failed };
	static FTCUpdate& Get();
	/** Once per start. */
	void Look();
	void Download();
	void Cancel();
	/** Closes the game, exchanges the files and starts it again. */
	void Install();
	/** The card in the main menu. */
	static TSharedRef<SWidget> Card();
	/** "0.10.0" is newer than "0.9.3". */
	static bool Newer(const FString& A, const FString& B);
	EStep Step = EStep::Nothing;
	FString Version, Why;
	bool bLater = false;

private:
	void Fail(const FString& Text);
	FString Zip() const;
	FString Home() const;
	FString Url, Hash;
	int64 Size = 0, Got = 0;
	bool bLooked = false;
	TSharedPtr<class IHttpRequest, ESPMode::ThreadSafe> Load;
};
