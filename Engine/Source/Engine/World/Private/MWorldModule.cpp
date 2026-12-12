#include "Assets/MAssetTypes.h"
#include "Components/MComponentRegistry.h"
#include "Debug/MDebugCategories.h"
#include "Debug/MDebugDraw.h"
#include "Flipbooks/MFlipbookLibrary.h"
#include "Flipbooks/MFlipbooks.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Settings/MSettings.h"
#include "Tweens/MTweens.h"
#include "World/Data/FWorldDebugSettings.h"
#include "World/FWorldAssetTypes.h"

// The worlds and scenes: the scene, prefab and flipbook asset types, the registries of component types and debug categories with the physics'
// categories, the flipbook component, the session's debug drawing and its settings, its prefab and
// flipbook libraries, and the flipbook and tween subsystems
class MWorldModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FWorldAssetTypes::Register(Registries.GetRegistry<MAssetTypes>());
        MComponentRegistry& Types = Registries.AddRegistry<MComponentRegistry>();
        Registries.AddRegistry<MDebugCategories>().RegisterPhysics();
        MFlipbooks::RegisterComponents(Types);
#if !ENGINE_BUILD_SHIPPING
        static_cast<void>(Registries.GetRegistry<MSettings>().Register<FWorldDebugSettings>({.Prefix = FString(FWorldDebugSettings::Prefix), .Section = "Debug"}));
#endif
        MDebugDraw::RegisterSubsystem(Types);

        // Before each frame draws, prefabs forget their changed files first, then flipbooks
        MPrefabLibrary::RegisterSubsystem(Types);
        MFlipbookLibrary::RegisterSubsystem(Types);

        // Both run in the Late group, in this order, so tweens see this step's flipbook frames
        MFlipbooks::RegisterSubsystem(Types);
        MTweens::RegisterSubsystem(Types);
    }
};

IMPLEMENT_MODULE(MWorldModule)
