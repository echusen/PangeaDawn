#include "Modules/ModuleManager.h"

class FPangeaEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		// Game features load ACF animation Blueprints during engine init, before AscentEditor's PostEngineInit
		// phase. Without its graph nodes ACF_SimpleTemplate_ABP compiles to a frozen reference pose.
		FModuleManager::Get().LoadModule(TEXT("AscentEditor"));
	}
};

IMPLEMENT_MODULE(FPangeaEditorModule, PangeaEditor)
