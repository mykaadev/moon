#include "Sheets/Library/FSheetAnimations.h"

#include "Application/MApplication.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Assets/Library/FAssetFile.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/MCommandArguments.h"
#include "Commands/MCommands.h"
#include "DataFiles/Library/FDataFiles.h"
#include "EditorContext/MEditorContext.h"
#include "FileSystem/Library/FPath.h"
#include "Flipbooks/Library/FFlipbooks.h"
#include "Reflection/Library/FReflection.h"
#include "Sheets/Library/FSheetRows.h"
#include "Transactions/Library/FFileEdits.h"
#include "Transactions/MScopedTransaction.h"
#include "World/FWorldAssetTypes.h"

// The type of the files, as the module Animation registers it
static constexpr FName SetType = FName("AnimationSet");

TResult<void> FSheetAnimations::Read(FSheetDialogData& Data, MEditorContext& Editor, FAssetId Texture)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Texture);
    if (Entry == nullptr || Entry->Type != FAssetsAssetTypes::Texture)
    {
        return MakeError("Animations are made of a texture. Pick one that is cut into pieces.");
    }
    Data = FSheetDialogData();
    Data.Texture = Texture;
    Data.Sheet = FAssetFile::LoadMetaOf(Entry->File).Sprites;
    Data.Name = MAssetRegistry::GetDisplayName(*Entry);
    Data.Rows = FSheetRows::Find(Data.Sheet);
    Data.Options.Order = FSheetRows::FindOrder(Data.Rows);
    if (Data.Rows.IsEmpty())
    {
        return MakeError("{} is not cut into pieces yet. Open it and slice it first.", Data.Name);
    }

    // Hero_Sheet makes Hero, and Hero makes Hero_Set, as two files cannot have one name
    static constexpr FStringView SheetEnd = "_Sheet";
    Data.SetName = FString::Format("{}_Set", Data.Name);
    if (Data.Name.EndsWith(SheetEnd) && Data.Name.Len() > SheetEnd.Len())
    {
        Data.Name = FString(FStringView(Data.Name).LeftChop(SheetEnd.Len()));
        Data.SetName = Data.Name;
    }
    return {};
}

TResult<FCommandResult> FSheetAnimations::Make(const FSheetDialogData& Data, MEditorContext& Editor)
{
    if (CountNamed(Data) == 0)
    {
        return MakeError("Name a row, such as Walk.");
    }

    // The set is worked out before anything is written, so a set that does not fit changes nothing
    MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    FAnimationSet Set;
    if (Data.Options.Set.IsValid())
    {
        const TResult<FString> Text = Registry.LoadText(Data.Options.Set, SetType);
        ENGINE_RETURN_IF_ERROR(Text);
        ENGINE_RETURN_IF_ERROR(FDataFiles::Read(FReflection::GetStruct<FAnimationSet>(), &Set, *Text, "The set"));
        ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Registry.FindAsset(Data.Options.Set)));
    }
    const FString Layer = Data.Options.Layer.TrimStartAndEnd();
    FAnimationSet Trial = Set;
    ENGINE_RETURN_IF_ERROR(FSheetRows::AddTo(Trial, Data.Rows, Layer, Data.Options.bMirror));

    const MScopedTransaction Transaction(Editor.GetTransactions(), FString::Format("Make Animations of {}", Data.Name), EChangeSource::Editor);
    TArray<FSheetRow> Rows = Data.Rows;
    for (FSheetRow& Row : Rows)
    {
        if (Row.Sequence.IsEmpty())
        {
            continue;
        }
        FFlipbook Flipbook;
        Flipbook.Texture = Data.Texture;
        Flipbook.FramesPerSecond = Data.Options.FramesPerSecond;
        Flipbook.bLoop = Row.bLoop;
        for (const FString& Piece : Row.Pieces)
        {
            Flipbook.Frames.Emplace().Piece = Piece;
        }
        const TResult<FCommandResult> Made = MakeAsset(Data, Editor, FSheetRows::MakeName(Data.Name, Row), FWorldAssetTypes::Flipbook.GetText(), FFlipbooks::Write(Flipbook));
        ENGINE_RETURN_IF_ERROR(Made);
        Row.Flipbook = FAssetId(Made->Asset);
    }
    ENGINE_RETURN_IF_ERROR(FSheetRows::AddTo(Set, Rows, Layer, Data.Options.bMirror));
    const FStructInfo& Struct = FReflection::GetStruct<FAnimationSet>();
    FCommandResult Result;
    if (Data.Options.Set.IsValid())
    {
        ENGINE_RETURN_IF_ERROR(FFileEdits::ChangeAsset(Editor.GetTransactions(), Registry, "", Data.Options.Set, SetType, [&Set, &Struct](const FString& Before) -> TResult<FString>
        {
            return FDataFiles::Write(Struct, &Set, Before);
        }));
        Result.Asset = Data.Options.Set.Guid;
    }
    else
    {
        const TResult<FString> Text = FDataFiles::Write(Struct, &Set, "");
        ENGINE_RETURN_IF_ERROR(Text);
        const TResult<FCommandResult> Made = MakeAsset(Data, Editor, Data.SetName, SetType.GetText(), *Text);
        ENGINE_RETURN_IF_ERROR(Made);
        Result.Asset = Made->Asset;
    }
    Result.Message = FString::Format("Made {} flipbooks and put them into {}.", CountNamed(Data), MAssetRegistry::GetDisplayName(*Registry.FindAsset(FAssetId(Result.Asset))));
    return Result;
}

int32 FSheetAnimations::CountNamed(const FSheetDialogData& Data)
{
    int32 Count = 0;
    for (const FSheetRow& Row : Data.Rows)
    {
        Count += Row.Sequence.IsEmpty() ? 0 : 1;
    }
    return Count;
}

TResult<FCommandResult> FSheetAnimations::MakeAsset(const FSheetDialogData& Data, MEditorContext& Editor, FStringView Name, FStringView Type, FStringView Text)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Entry = Registry.FindAsset(Data.Texture);
    MCommandArguments Arguments;
    Arguments.SetArgument("name", Name);
    Arguments.SetArgument("type", Type);
    Arguments.SetArgument("text", Text);
    if (Entry != nullptr && MAssetRegistry::CheckCanChange(*Entry).IsOk())
    {
        Arguments.SetArgument("folder", FPath::GetDirectory(Registry.GetDisplayPath(*Entry)));
    }
    return Editor.GetCommands().Run("asset.create", Arguments, EChangeSource::Editor);
}
