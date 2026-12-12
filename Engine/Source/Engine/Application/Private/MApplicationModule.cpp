#include "Application/Data/FLogSettings.h"
#include "Application/Data/FTimeSettings.h"
#include "Developer/FApplicationDeveloper.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Settings/MSettings.h"

// The application: its time and log settings, and the developer tools
class MApplicationModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MSettings& Settings = Registries.GetRegistry<MSettings>();
        static_cast<void>(Settings.Register<FTimeSettings>({.Prefix = FString(FTimeSettings::Prefix), .Section = "Physics"}));
        static_cast<void>(Settings.Register<FLogSettings>({.Prefix = FString(FLogSettings::Prefix), .Section = "Logging"}));
        FApplicationDeveloper::Register(Registries);
    }
};

IMPLEMENT_MODULE(MApplicationModule)
