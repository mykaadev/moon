#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Input/Libraries/LInputDeveloperLibrary.h"
#include "Input/Types/FInputAssetTypes.h"

// The input: the input actions asset type and the developer tools
class MInputModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FInputAssetTypes::Register(Registries.GetRegistry<MAssetTypeRegistry>());
        LInputDeveloperLibrary::Register(Registries);
    }
};

IMPLEMENT_MODULE(MInputModule)
