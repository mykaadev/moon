#include "EditorRegistries/MAssetEditors.h"
#include "EditorRegistries/MEditorTools.h"
#include "EditorRegistries/MPropertyOptions.h"
#include "Library/FAnimationAssets.h"
#include "MAnimationTool.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "SetEditor/MAnimationSetEditor.h"

// The windows of animation assets, and Animators in the viewport
class MAnimationEditorModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FAssetEditorDesc Set;
        Set.Type = "AnimationSet";
        Set.Create = [](MEditorContext& Editor, FAssetId Asset) -> TUniquePtr<MAssetEditor>
        {
            return MakeUnique<MAnimationSetEditor>(Editor, Asset);
        };
        Set.GetPlaced = &FAnimationAssets::GetPlaced;
        Set.Describe = &FAnimationAssets::Describe;
        Registries.GetRegistry<MAssetEditors>().Register(MoveTemp(Set));

        FEditorToolDesc Tool;
        Tool.Id = MAnimationTool::ToolId;
        Tool.Create = [](MEditorContext& Editor) -> TUniquePtr<MEditorTool>
        {
            return MakeUnique<MAnimationTool>(Editor);
        };
        Registries.GetRegistry<MEditorTools>().Register(MoveTemp(Tool));

        FPropertyOptionsDesc Sequences;
        Sequences.Name = "AnimatorSequences";
        Sequences.GetChoices = &FAnimationAssets::GetSequences;
        Registries.GetRegistry<MPropertyOptions>().Register(MoveTemp(Sequences));
        FPropertyOptionsDesc Layers;
        Layers.Name = "AnimationLayers";
        Layers.GetChoices = &FAnimationAssets::GetLayers;
        Registries.GetRegistry<MPropertyOptions>().Register(MoveTemp(Layers));
    }
};

IMPLEMENT_MODULE(MAnimationEditorModule)
