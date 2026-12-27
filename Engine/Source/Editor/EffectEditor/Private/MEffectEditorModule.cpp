#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/EditorRegistries/Registries/MAssetEditorRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MPropertyFieldRegistry.h"
#include "EffectEditor/Libraries/LEffectEditorLibrary.h"
#include "EffectEditor/Objects/MEffectEditor.h"
#include "EffectEditor/Widgets/WParticleGradientWidget.h"
#include "EffectEditor/Widgets/WParticleNumberWidget.h"

// The window of effects, and the fields of their numbers and colors
class MEffectEditorModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FAssetEditorDesc Effect;
        Effect.Type = "Effect";
        Effect.Create = [](IEditorContext& Editor, FAssetId Asset) -> TUniquePtr<MAssetEditor>
        {
            return MakeUnique<MEffectEditor>(Editor, Asset);
        };
        Effect.GetPlaced = &LEffectEditorLibrary::GetPlaced;
        Registries.GetRegistry<MAssetEditorRegistry>().Register(MoveTemp(Effect));
        MPropertyFieldRegistry& Fields = Registries.GetRegistry<MPropertyFieldRegistry>();
        Fields.RegisterField<FParticleNumber>(&WParticleNumberWidget::Draw);
        Fields.RegisterField<FParticleGradient>(&WParticleGradientWidget::Draw);
    }
};

IMPLEMENT_MODULE(MEffectEditorModule)
