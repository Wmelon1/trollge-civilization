#include "TrollgeCivilization.h"
#include "Misc/NetworkVersion.h"
#include "Modules/ModuleManager.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <processthreadsapi.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

DEFINE_LOG_CATEGORY(LogTC);

class FTrollgeCivilizationModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
		// a server compiled from source and a game made with Epic's ready-made engine are the same version when we say so
		FNetworkVersion::GetLocalNetworkVersionOverride.BindLambda([] { return FCrc::StrCrc32(*(TEXT("Trollge Civilization ") + FNetworkVersion::GetProjectVersion())); });
#if PLATFORM_WINDOWS
		// ask Windows for full clock speed and precise timers, also when the window is covered
		if (!IsRunningCommandlet())
		{
			PROCESS_POWER_THROTTLING_STATE S;
			FMemory::Memzero(S);
			S.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
			S.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED | 0x4 /* ignore timer resolution */;
			S.StateMask = 0;
			::SetProcessInformation(::GetCurrentProcess(), ProcessPowerThrottling, &S, sizeof(S));
		}
#endif
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE(FTrollgeCivilizationModule, TrollgeCivilization, "TrollgeCivilization");
