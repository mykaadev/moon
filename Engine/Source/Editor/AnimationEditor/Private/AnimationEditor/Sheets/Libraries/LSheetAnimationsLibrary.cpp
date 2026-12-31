#include "AnimationEditor/Sheets/Libraries/LSheetAnimationsLibrary.h"

#include "AnimationEditor/Sheets/Libraries/LSheetRowsLibrary.h"
#include "Application/Objects/MApplication.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Authoring/Transactions/Libraries/LFileEditsLibrary.h"
#include "Authoring/Transactions/Objects/MHistory.h"
#include "Authoring/Transactions/Objects/MScopedTransaction.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "World/DataFiles/Libraries/LDataFilesLibrary.h"
#include "World/Flipbooks/Libraries/LFlipbooksLibrary.h"
#include "World/Types/FWorldAssetTypes.h"

// The type of the files, as the module Animation registers it
static constexpr FName SetType = FName("AnimationSet");

TResult<void> LSheetAnimationsLibrary::Read(FSheetDialogData& Data, IEditorContext& Editor, FAssetId Texture)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Texture);
    if (Entry == nullptr || Entry->Type != FAssetsAssetTypes::Texture)
    {
        return MakeError("Animations are made of a texture. Pick one that is cut into pieces.");
    }
    Data = FSheetDialogData();
    Data.Texture = Texture;
    Data.Sheet = LAssetFileLibrary::LoadMetaOf(Entry->File).Sprites;
    Data.Name = MAssetRegistry::GetDisplayName(*Entry);
    Data.Rows = LSheetRowsLibrary::Find(Data.Sheet);
    Data.Options.Order = LSheetRowsLibrary::FindOrder(Data.Rows);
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

TResult<FCommandResult> LSheetAnimationsLibrary::Make(const FSheetDialogData& Data, IEditorContext& Editor)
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
        ENGINE_RETURN_IF_ERROR(LDataFilesLibrary::Read(LReflectionLibrary::GetStruct<FAnimationSet>(), &Set, *Text, "The set"));
        ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Registry.FindAsset(Data.Options.Set)));
    }
    const FString Layer = Data.Options.Layer.TrimStartAndEnd();
    FAnimationSet Trial = Set;
    ENGINE_RETURN_IF_ERROR(LSheetRowsLibrary::AddTo(Trial, Data.Rows, Layer, Data.Options.bMirror));

    // The flipbooks are new files, which undo in the Content Browser takes back; the change is that of the set
    MHistory& History = Editor.GetAssetHistory(Data.Options.Set);
    const MScopedTransaction Transaction(History, FString::Format("Make Animations of {}", Data.Name), EChangeSource::Editor);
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
        const TResult<FCommandResult> Made = MakeAsset(Data, Editor, LSheetRowsLibrary::MakeName(Data.Name, Row), FWorldAssetTypes::Flipbook.GetText(), LFlipbooksLibrary::Write(Flipbook));
        ENGINE_RETURN_IF_ERROR(Made);
        Row.Flipbook = FAssetId(Made->Asset);
    }
    ENGINE_RETURN_IF_ERROR(LSheetRowsLibrary::AddTo(Set, Rows, Layer, Data.Options.bMirror));
    const FStructInfo& Struct = LReflectionLibrary::GetStruct<FAnimationSet>();
    FCommandResult Result;
    if (Data.Options.Set.IsValid())
    {
        ENGINE_RETURN_IF_ERROR(LFileEditsLibrary::ChangeAsset(History, Registry, "", Data.Options.Set, SetType, [&Set, &Struct](const FString& Before) -> TResult<FString>
        {
            return LDataFilesLibrary::Write(Struct, &Set, Before);
        }));
        Result.Asset = Data.Options.Set.Guid;
    }
    else
    {
        const TResult<FString> Text = LDataFilesLibrary::Write(Struct, &Set, "");
        ENGINE_RETURN_IF_ERROR(Text);
        const TResult<FCommandResult> Made = MakeAsset(Data, Editor, Data.SetName, SetType.GetText(), *Text);
        ENGINE_RETURN_IF_ERROR(Made);
        Result.Asset = Made->Asset;
    }
    Result.Message = FString::Format("Made {} flipbooks and put them into {}.", CountNamed(Data), MAssetRegistry::GetDisplayName(*Registry.FindAsset(FAssetId(Result.Asset))));
    return Result;
}

int32 LSheetAnimationsLibrary::CountNamed(const FSheetDialogData& Data)
{
    int32 Count = 0;
    for (const FSheetRow& Row : Data.Rows)
    {
        Count += Row.Sequence.IsEmpty() ? 0 : 1;
    }
    return Count;
}

TResult<FCommandResult> LSheetAnimationsLibrary::MakeAsset(const FSheetDialogData& Data, IEditorContext& Editor, FStringView Name, FStringView Type, FStringView Text)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Entry = Registry.FindAsset(Data.Texture);
    FCommandArguments Arguments;
    Arguments.SetArgument("name", Name);
    Arguments.SetArgument("type", Type);
    Arguments.SetArgument("text", Text);
    if (Entry != nullptr && MAssetRegistry::CheckCanChange(*Entry).IsOk())
    {
        Arguments.SetArgument("folder", LPathLibrary::GetDirectory(Registry.GetDisplayPath(*Entry)));
    }
    return Editor.GetCommands().Run("asset.create", Arguments, EChangeSource::Editor);
}
