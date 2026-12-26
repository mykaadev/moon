#include "Application/Libraries/LApplicationDeveloperLibrary.h"
#include "Application/Types/FLogSettings.h"
#include "Application/Types/FTimeSettings.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Platform/Types/FWindowSettings.h"

// The application: its time, log and window settings, and the developer tools
class MApplicationModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MSettingRegistry& Settings = Registries.GetRegistry<MSettingRegistry>();
        static_cast<void>(Settings.Register<FTimeSettings>());
        static_cast<void>(Settings.Register<FLogSettings>());
        static_cast<void>(Settings.Register<FWindowSettings>());
        LApplicationDeveloperLibrary::Register(Registries);
    }
};

IMPLEMENT_MODULE(MApplicationModule)
