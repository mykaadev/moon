#include "EditorRegistries/MAssetEditors.h"
#include "EditorRegistries/MComponentEditors.h"
#include "EditorRegistries/MEditorTools.h"
#include "EditorRegistries/MPropertyOptions.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

// What every editor module builds on: it makes the editor registries that editor modules fill
class MEditorFrameworkModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        Registries.Add<MAssetEditors>();
        Registries.Add<MComponentEditors>();
        Registries.Add<MPropertyOptions>();
        Registries.Add<MEditorTools>();
    }
};

IMPLEMENT_MODULE(MEditorFrameworkModule)
