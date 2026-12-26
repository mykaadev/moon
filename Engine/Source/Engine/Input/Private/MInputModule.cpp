#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Input/Libraries/LInputDeveloperLibrary.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "Input/Types/FInputAssetTypes.h"
#include "World/Registries/MComponentRegistry.h"

// The input: the input actions asset type, the session's input and the developer tools
class MInputModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FInputAssetTypes::Register(Registries.GetRegistry<MAssetTypeRegistry>());
        SInputSubsystem::RegisterSubsystem(Registries.GetRegistry<MComponentRegistry>());
        LInputDeveloperLibrary::Register(Registries);
    }
};

IMPLEMENT_MODULE(MInputModule)
