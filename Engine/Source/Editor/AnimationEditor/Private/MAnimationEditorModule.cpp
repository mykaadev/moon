#include "BlueprintEditor/Library/FBlueprintPane.h"
#include "BlueprintEditor/MBlueprintPane.h"
#include "EditorRegistries/MAssetEditors.h"
#include "EditorRegistries/MEditorTools.h"
#include "EditorRegistries/MGraphPanes.h"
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

        // Its window is the one of all graphs, with a panel for the character
        FAssetEditorDesc Blueprint;
        Blueprint.Type = "AnimationBlueprint";
        Blueprint.GetPlaced = &FAnimationAssets::GetPlacedBlueprint;
        Blueprint.Describe = &FAnimationAssets::DescribeBlueprint;
        Registries.GetRegistry<MAssetEditors>().Register(MoveTemp(Blueprint));
        FGraphPaneDesc Pane;
        Pane.Id = "AnimationBlueprint.Preview";
        Pane.Kind = "AnimationBlueprint";
        Pane.Title = "Preview";
        Pane.Create = [](MEditorContext& Editor, FAssetId Asset) -> TUniquePtr<MGraphPane>
        {
            return MakeUnique<MBlueprintPane>(Editor, Asset);
        };
        Pane.Check = &FBlueprintPane::Check;
        Registries.GetRegistry<MGraphPanes>().Register(MoveTemp(Pane));

        FEditorToolDesc Tool;
        Tool.Id = MAnimationTool::ToolId;
        Tool.Create = [](MEditorContext& Editor) -> TUniquePtr<MEditorTool>
        {
            return MakeUnique<MAnimationTool>(Editor);
        };
        Registries.GetRegistry<MEditorTools>().Register(MoveTemp(Tool));

        MPropertyOptions& Options = Registries.GetRegistry<MPropertyOptions>();
        const auto AddOptions = [&Options](FName Name, auto GetChoices)
        {
            FPropertyOptionsDesc Desc;
            Desc.Name = Name;
            Desc.GetChoices = MoveTemp(GetChoices);
            Options.Register(MoveTemp(Desc));
        };
        AddOptions("AnimatorSequences", &FAnimationAssets::GetSequences);
        AddOptions("AnimationLayers", &FAnimationAssets::GetLayers);
        AddOptions("BlueprintSequences", &FBlueprintPane::GetSequences);
        AddOptions("BlueprintNumbers", [](MEditorContext&, const FPropertyRowView& Row) { return FBlueprintPane::GetValues(Row, EValueKind::Number); });
        AddOptions("BlueprintDirections", [](MEditorContext&, const FPropertyRowView& Row) { return FBlueprintPane::GetValues(Row, EValueKind::Direction); });
    }
};

IMPLEMENT_MODULE(MAnimationEditorModule)
