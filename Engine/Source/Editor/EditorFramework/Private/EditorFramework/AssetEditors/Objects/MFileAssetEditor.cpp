#include "EditorFramework/AssetEditors/Objects/MFileAssetEditor.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Transactions/Libraries/LFileEditsLibrary.h"
#include "Authoring/Transactions/Objects/MHistory.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "EditorFramework/AssetEditors/Types/FOpenAssetFile.h"
#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "UI/Libraries/LUILibrary.h"

// How long the message that an asset stays as it is does not come again, as a drag changes something in each frame
static constexpr double WarningSeconds = 4.0;

MFileAssetEditor::MFileAssetEditor(IEditorContext& InEditor, FOpenAssetFile& InFile, FAssetId InAsset, FName InType)
    : Context(InEditor), File(InFile), Asset(InAsset), Type(InType)
{
}

void MFileAssetEditor::Read()
{
    // Not in the constructor: the state of the type, which holds the file, is made only after it
    File.Asset = Asset;
    const MAssetRegistry& Registry = Context.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Entry = Registry.FindAsset(File.Asset);
    const TResult<FString> Text = Registry.LoadText(File.Asset, Type);
    const TResult<void> Taken = Text.IsOk() ? ReadText(*Text) : TResult<void>(Text.GetError());
    File.Problem = Taken.IsOk() ? FString() : Taken.GetError().Message;
    File.bReadOnly = Entry != nullptr && MAssetRegistry::CheckCanChange(*Entry).IsError();
    File.bChanged = false;
    File.Title = FString();
}

bool MFileAssetEditor::HasChange() const
{
    return File.bChanged && !File.bReadOnly;
}

TResult<FString> MFileAssetEditor::Save()
{
    MAssetRegistry& Registry = Context.GetApplication().GetSubsystem<MAssetRegistry>();
    const TResult<FString> Saved = LFileEditsLibrary::ChangeAsset(
        Context.GetAssetHistory(File.Asset), Registry, File.Title, File.Asset, Type, [this](const FString& Before) { return WriteText(Before); });

    // What the file says counts, also after a change that failed
    Read();
    return Saved;
}

void MFileAssetEditor::DrawView(FVector2 Size)
{
    if (!File.Problem.IsEmpty())
    {
        LUILibrary::BeginRegion("FileEditor.Problem", Size);
        LUILibrary::TextWrapped(FString::Format("The file cannot be read. {}", File.Problem), EUITone::Error);
        LUILibrary::EndRegion();
        return;
    }
    if (!File.bReadOnly)
    {
        DrawFile(Size);
        return;
    }
    LUILibrary::BeginGroup();
    DrawReadOnlyBar();
    DrawFile(FVector2(Size.X, Size.Y - LUILibrary::GetFieldHeight() - LUILibrary::GetItemSpacing().Y));
    LUILibrary::EndGroup();
    if (File.bChanged)
    {
        // No part of the view has to ask whether it may change something: the file stays, and so does what shows
        Read();
        const double Now = Context.GetApplication().GetRunSeconds();
        if (Now >= NextWarning)
        {
            WMenuListWidget::Notify(MakeError("This asset stays as it is. Use Copy to Change."));
            NextWarning = Now + WarningSeconds;
        }
    }
}

void MFileAssetEditor::DrawFields(WAssetFieldsWidget& Fields)
{
    if (File.Problem.IsEmpty())
    {
        DrawFileFields(Fields);
    }
}

void MFileAssetEditor::DrawReadOnlyBar()
{
    LUILibrary::AlignToFields();
    LUILibrary::Text("Comes with the engine", EUITone::Muted);
    LUILibrary::SameLine();
    if (LUILibrary::Button("Copy to Change", EUIButton::Primary, EUIIcon::Copy))
    {
        const TOptional<FCommandResult> Made =
            Context.RunCommand("asset.duplicate", FCommandArguments().SetArgument("asset", File.Asset.ToString()).SetArgument("folder", "Content"));
        if (Made.IsSet())
        {
            (void)Context.RunCommand("asset.open", FCommandArguments().SetArgument("asset", FAssetId(Made->Asset).ToString()));
            WMenuListWidget::Notify(TResult<FString>(Made->Message));
        }
    }
    LUILibrary::Tooltip("Copy to Change\nThis asset comes with the engine, so it stays as it is. Puts a copy into Content and opens it.");
}
