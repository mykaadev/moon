#include "AnimationEditor/Models/Libraries/LModelSetsLibrary.h"

#include "Animation/AnimationSets/Libraries/LAnimationSetsLibrary.h"
#include "Animation/AnimationSets/Types/FAnimationSet.h"
#include "Application/Objects/MApplication.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/Menus/Types/FEditorMenus.h"
#include "World/DataFiles/Libraries/LDataFilesLibrary.h"

// How near the last pose of a clip is to its first one when it goes round, in centimeters and as the cosine of half an angle
static constexpr float RoundDistance = 1.0f;
static constexpr float RoundTurn = 0.999f;

TArray<FString> LModelSetsLibrary::FindFreeClips(const FAnimationSet& Set, const FMeshData& Mesh, FAssetId From)
{
    TArray<FString> Names;
    for (const FMeshClip& Clip : Mesh.Clips)
    {
        const bool bPlayed = Set.Sequences.ContainsByPredicate([&Set, &Clip, From](const FAnimationSequence& Each)
        {
            return (Each.Model.IsValid() ? Each.Model : Set.Model) == From && Each.Clip.Equals(Clip.Name, ECaseSensitivity::Insensitive);
        });
        if (!bPlayed)
        {
            Names.Add(Clip.Name);
        }
    }
    return Names;
}

int32 LModelSetsLibrary::AddClips(FAnimationSet& Set, const FAnimationSet& Merged, const FMeshData& Mesh, FAssetId From)
{
    const TArray<FString> Free = FindFreeClips(Merged, Mesh, From);
    for (const FString& Name : Free)
    {
        FAnimationSequence& Added = Set.Sequences.Emplace();
        const auto IsUsed = [&Set, &Merged, &Added](const FString& Wanted)
        {
            return LAnimationSetsLibrary::FindSequence(Merged, Wanted) != nullptr || Set.Sequences.ContainsByPredicate([&Wanted, &Added](const FAnimationSequence& Each)
            {
                return &Each != &Added && Each.Name == Wanted;
            });
        };
        FString Unused = Name;
        for (int32 Number = 2; IsUsed(Unused); ++Number)
        {
            Unused = FString::Format("{} {}", Name, Number);
        }
        Added.Name = Unused;
        Added.Clip = Name;
        Added.Model = Merged.Model == From ? FAssetId() : From;
        const FMeshClip* const Clip = Mesh.Clips.FindByPredicate([&Name](const FMeshClip& Each) { return Each.Name == Name; });
        Added.bLoop = Clip == nullptr || IsRound(*Clip);
    }
    return Free.Num();
}

bool LModelSetsLibrary::IsRound(const FMeshClip& Clip)
{
    return !Clip.Tracks.ContainsByPredicate([](const FMeshTrack& Track)
    {
        const bool bMoved = !Track.Locations.IsEmpty() && (Track.Locations.Last() - Track.Locations[0]).Length() > RoundDistance;
        bool bTurned = false;
        if (!Track.Rotations.IsEmpty())
        {
            const FQuat& First = Track.Rotations[0];
            const FQuat& Last = Track.Rotations.Last();
            bTurned = LMathLibrary::Abs(First.X * Last.X + First.Y * Last.Y + First.Z * Last.Z + First.W * Last.W) < RoundTurn;
        }
        return bMoved || bTurned;
    });
}

FCommandDesc LModelSetsLibrary::MakeCommand(IEditorContext& Editor)
{
    FCommandDesc Desc("animation.model", "Make Animation Set");
    Desc.Category = "Animation";
    Desc.Description = "Makes an animation set of a model with clips: a sequence for each clip. It lies beside the model, and opens.";
    Desc.Inputs = {FCommandInput::MakeRequired("asset", "asset", "A model with clips"), FCommandInput::MakeOptional("name", "text", "The name of the set; left out, that of the model with Set")};
    Desc.CanRun = [&Editor]() { return !Editor.IsPlaying(); };
    Desc.RunsWhen = "while the game is stopped";
    Desc.bUndoable = true;
    Desc.bBuiltIn = true;
    Desc.Menus = {FString::Format("{}.{}", FEditorMenus::ContentBrowserContext.GetText(), FAssetsAssetTypes::Mesh.GetText())};
    Desc.Run = [&Editor](const FCommandArguments& Arguments) { return Make(Editor, Arguments); };
    return Desc;
}

TResult<FCommandResult> LModelSetsLibrary::Make(IEditorContext& Editor, const FCommandArguments& Arguments)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const TResult<FAssetEntry> Model = Registry.Resolve(Arguments.GetArgument("asset"), FAssetsAssetTypes::Mesh);
    ENGINE_RETURN_IF_ERROR(Model);
    const TResult<TSharedPtr<const FMeshData>> Mesh = Editor.GetApplication().GetSubsystem<MAssetLoader>().LoadMeshData(Model->Id);
    ENGINE_RETURN_IF_ERROR(Mesh);
    const FString Name = MAssetRegistry::GetDisplayName(*Model);
    if ((*Mesh)->Clips.IsEmpty())
    {
        return MakeError("{} has no clips, so there is nothing that it can play.", Name);
    }
    FAnimationSet Set;
    Set.Model = Model->Id;
    const FAnimationSet Empty = Set;
    const int32 Count = AddClips(Set, Empty, **Mesh, Model->Id);
    const TResult<FString> Text = LDataFilesLibrary::Write(LReflectionLibrary::GetStruct<FAnimationSet>(), &Set, "");
    ENGINE_RETURN_IF_ERROR(Text);
    FCommandArguments Asset;
    Asset.SetArgument("name", Arguments.GetArgumentOr("name", FString::Format("{}Set", Name)));
    Asset.SetArgument("type", "AnimationSet");
    Asset.SetArgument("text", *Text);
    if (MAssetRegistry::CheckCanChange(*Model).IsOk())
    {
        Asset.SetArgument("folder", LPathLibrary::GetDirectory(Registry.GetDisplayPath(*Model)));
    }
    TResult<FCommandResult> Made = Editor.GetCommands().Run("asset.create", Asset, EChangeSource::Editor);
    ENGINE_RETURN_IF_ERROR(Made);
    (void)Editor.RunCommand("asset.open", FCommandArguments().SetArgument("asset", FAssetId(Made->Asset).ToString()));
    FCommandResult Result;
    Result.Asset = Made->Asset;
    Result.Message = FString::Format("Made a set with {} sequences.", Count);
    return Result;
}
