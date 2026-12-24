#include "EditorRegistries/MAssetEditors.h"
#include "EditorRegistries/MAssetValues.h"
#include "EditorRegistries/MComponentEditors.h"
#include "EditorRegistries/MEditorModes.h"
#include "EditorRegistries/MEditorTools.h"
#include "EditorRegistries/MGraphPanes.h"
#include "EditorRegistries/MGraphViews.h"
#include "EditorRegistries/MGroundFinders.h"
#include "EditorRegistries/MPropertyOptions.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

// What every editor module builds on: it makes the editor registries that editor modules fill
class MEditorFrameworkModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        Registries.AddRegistry<MAssetEditors>();
        Registries.AddRegistry<MAssetValues>();
        Registries.AddRegistry<MComponentEditors>();
        Registries.AddRegistry<MPropertyOptions>();
        Registries.AddRegistry<MEditorTools>();
        Registries.AddRegistry<MEditorModes>();
        Registries.AddRegistry<MGroundFinders>();
        Registries.AddRegistry<MGraphViews>();
        Registries.AddRegistry<MGraphPanes>();
    }
};

IMPLEMENT_MODULE(MEditorFrameworkModule)
