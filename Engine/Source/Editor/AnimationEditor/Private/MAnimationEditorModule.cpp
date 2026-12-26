#include "AnimationEditor/AnimationGraphEditor/Libraries/LAnimationGraphPaneLibrary.h"
#include "AnimationEditor/AnimationGraphEditor/Objects/MAnimationGraphPane.h"
#include "AnimationEditor/Libraries/LAnimationAssetsLibrary.h"
#include "AnimationEditor/SetEditor/Libraries/LSetEditorLibrary.h"
#include "AnimationEditor/SetEditor/Objects/MAnimationSetEditor.h"
#include "AnimationEditor/Tools/MAnimationTool.h"
#include "Application/Objects/MApplication.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/EditorRegistries/Registries/MAssetEditorRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MEditorToolRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MGraphPaneRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MPropertyOptionsRegistry.h"
#include "World/Libraries/LEntityPropertiesLibrary.h"

// The windows of animation assets, and Animators in the viewport
class MAnimationEditorModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FAssetEditorDesc Set;
        Set.Type = "AnimationSet";
        Set.Create = [](IEditorContext& Editor, FAssetId Asset) -> TUniquePtr<MAssetEditor>
        {
            return MakeUnique<MAnimationSetEditor>(Editor, Asset);
        };
        Set.GetPlaced = &LAnimationAssetsLibrary::GetPlaced;
        Set.Describe = &LAnimationAssetsLibrary::Describe;
        Registries.GetRegistry<MAssetEditorRegistry>().Register(MoveTemp(Set));

        // Its window is the one of all graphs, with a panel for the character
        FAssetEditorDesc Graph;
        Graph.Type = "AnimationGraph";
        Graph.GetPlaced = &LAnimationAssetsLibrary::GetPlacedGraph;
        Graph.Describe = &LAnimationAssetsLibrary::DescribeGraph;
        Registries.GetRegistry<MAssetEditorRegistry>().Register(MoveTemp(Graph));
        FGraphPaneDesc Pane;
        Pane.Id = "AnimationGraph.Preview";
        Pane.Kind = "AnimationGraph";
        Pane.Title = "Preview";
        Pane.Create = [](IEditorContext& Editor, FAssetId Asset) -> TUniquePtr<MGraphPane>
        {
            return MakeUnique<MAnimationGraphPane>(Editor, Asset);
        };
        Pane.Check = &LAnimationGraphPaneLibrary::Check;
        Registries.GetRegistry<MGraphPaneRegistry>().Register(MoveTemp(Pane));

        FEditorToolDesc Tool;
        Tool.Id = MAnimationTool::ToolId;
        Tool.Create = [](IEditorContext& Editor) -> TUniquePtr<MEditorTool>
        {
            return MakeUnique<MAnimationTool>(Editor);
        };
        Registries.GetRegistry<MEditorToolRegistry>().Register(MoveTemp(Tool));

        MPropertyOptionsRegistry& Options = Registries.GetRegistry<MPropertyOptionsRegistry>();
        const auto AddOptions = [&Options](FName Name, auto GetChoices)
        {
            FPropertyOptionsDesc Desc;
            Desc.Name = Name;
            Desc.GetChoices = MoveTemp(GetChoices);
            Options.Register(MoveTemp(Desc));
        };
        AddOptions("AnimatorSequences", &LAnimationAssetsLibrary::GetSequences);
        AddOptions("AnimationLayers", &LAnimationAssetsLibrary::GetLayers);
        AddOptions("AnimationSetClips", &LSetEditorLibrary::GetClips);
        AddOptions("AnimationGraphSequences", &LAnimationGraphPaneLibrary::GetSequences);
        AddOptions("AnimationGraphLayers", &LAnimationGraphPaneLibrary::GetLayers);
        AddOptions("AnimationGraphFollows", [](IEditorContext& Editor, const FPropertyRowView&) -> TOptional<TArray<FString>>
        {
            return LEntityPropertiesLibrary::GetPaths(Editor.GetApplication().GetComponentTypes(), true);
        });
        AddOptions("AnimationGraphResults", [](IEditorContext&, const FPropertyRowView& Row) { return LAnimationGraphPaneLibrary::GetResults(Row); });
        AddOptions("AnimationGraphBones", &LAnimationGraphPaneLibrary::GetBones);
        const auto AddValues = [&AddOptions](FName Name, const TArray<EValueKind>& Kinds)
        {
            AddOptions(Name, [Kinds](IEditorContext&, const FPropertyRowView& Row) { return LAnimationGraphPaneLibrary::GetValues(Row, Kinds); });
        };
        AddValues("AnimationGraphNumbers", {EValueKind::Number});
        AddValues("AnimationGraphDirections", {EValueKind::Direction});
        AddValues("AnimationGraphPlaces", {EValueKind::Place});
        AddValues("AnimationGraphShares", {EValueKind::Flag, EValueKind::Number});
        AddValues("AnimationGraphSpaces", {EValueKind::Number, EValueKind::Direction});
    }
};

IMPLEMENT_MODULE(MAnimationEditorModule)
