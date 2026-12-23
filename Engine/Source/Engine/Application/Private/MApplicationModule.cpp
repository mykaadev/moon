#include "Application/Data/FLogSettings.h"
#include "Application/Data/FTimeSettings.h"
#include "Developer/FApplicationDeveloper.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Platform/Data/FWindowSettings.h"
#include "Settings/MSettings.h"

// The application: its time, log and window settings, and the developer tools
class MApplicationModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MSettings& Settings = Registries.GetRegistry<MSettings>();
        static_cast<void>(Settings.Register<FTimeSettings>());
        static_cast<void>(Settings.Register<FLogSettings>());
        static_cast<void>(Settings.Register<FWindowSettings>());
        FApplicationDeveloper::Register(Registries);
    }
};

IMPLEMENT_MODULE(MApplicationModule)
