#include "Components/MComponentRegistry.h"
#include "Debug/MDebugCategories.h"
#include "Flipbooks/MFlipbookLibrary.h"
#include "Flipbooks/MFlipbooks.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Tweens/MTweens.h"

// The worlds and scenes: the registries of component types and debug categories, the flipbook
// component, the session's prefab and flipbook libraries, and the flipbook and tween subsystems
class MWorldModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.Add<MComponentRegistry>();
        Registries.Add<MDebugCategories>();
        MFlipbooks::RegisterComponents(Types);

        // Before each frame draws, prefabs forget their changed files first, then flipbooks
        MPrefabLibrary::RegisterSubsystem(Types);
        MFlipbookLibrary::RegisterSubsystem(Types);

        // Both run in the Late group, in this order, so tweens see this step's flipbook frames
        MFlipbooks::RegisterSubsystem(Types);
        MTweens::RegisterSubsystem(Types);
    }
};

IMPLEMENT_MODULE(MWorldModule)
