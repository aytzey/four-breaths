#include "HAL/IConsoleManager.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "ShaderCore.h"

class FNefesModule : public FDefaultGameModuleImpl
{
	virtual void StartupModule() override
	{
#if WITH_EDITOR
		AddShaderSourceDirectoryMapping(TEXT("/Nefes"), FPaths::Combine(FPaths::ProjectDir(), TEXT("Shaders")));
#endif
		// Whatever a settings file says: Mesa on a Vega dies while the engine compiles shaders that this game never uses.
		if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.PSOPrecaching"))) V->Set(0, ECVF_SetByCode);
	}
};
IMPLEMENT_PRIMARY_GAME_MODULE(FNefesModule, Nefes, "Nefes");
