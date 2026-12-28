#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "EditorFramework/EditorRegistries/Registries/MAssetEditorRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MAssetValuesRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MEditorModeRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MEditorToolRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MEntityKindRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MGraphPaneRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MGraphViewRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MGroundFinderRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MPropertyFieldRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MPropertyOptionsRegistry.h"

// What every editor module builds on: it makes the editor registries that editor modules fill
class MEditorFrameworkModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        Registries.AddRegistry<MAssetEditorRegistry>();
        Registries.AddRegistry<MAssetValuesRegistry>();
        Registries.AddRegistry<MPropertyFieldRegistry>();
        Registries.AddRegistry<MPropertyOptionsRegistry>();
        Registries.AddRegistry<MEditorToolRegistry>();
        Registries.AddRegistry<MEditorModeRegistry>();
        Registries.AddRegistry<MEntityKindRegistry>();
        Registries.AddRegistry<MGroundFinderRegistry>();
        Registries.AddRegistry<MGraphViewRegistry>();
        Registries.AddRegistry<MGraphPaneRegistry>();
    }
};

IMPLEMENT_MODULE(MEditorFrameworkModule)
