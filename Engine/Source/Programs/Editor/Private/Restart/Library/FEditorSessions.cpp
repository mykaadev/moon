#include "Restart/Library/FEditorSessions.h"

#include "Application/MApplication.h"
#include "AssetTabs/MAssetTabsTool.h"
#include "Assets/MAssetRegistry.h"
#include "Common/Library/FEditorUserFiles.h"
#include "Documents/MEditorDocument.h"
#include "FileSystem/Library/FFileSystem.h"
#include "MEditor.h"
#include "Panels/FEditorPanels.h"
#include "Reflection/Library/FPropertyText.h"
#include "Reflection/Library/FReflection.h"
#include "SceneEditing/MSceneDocument.h"
#include "UI/MUIContext.h"
#include "ViewportPanel/UI/SViewportPanel.h"

// The log category of the session's messages
static constexpr FLogCategory LogEditorSessions = FLogCategory("EditorSessions");

FEditorSession FEditorSessions::Capture(MEditor& Editor)
{
    FEditorSession Session;
    Session.Scene = Editor.GetSceneDocument().GetAssetId();
    const TArray<MEditorDocument*> Documents = Editor.GetDocuments();
    for (int32 Index = 1; Index < Documents.Num(); ++Index)
    {
        Session.Prefabs.Add(Documents[Index]->GetFile().GetAssetId());
    }
    Session.Assets = Editor.GetTool<MAssetTabsTool>().GetOpen();
    Session.ActiveDocument = Editor.GetActiveDocument();
    for (const MEntity Entity : Editor.GetSelectedEntities())
    {
        if (Entity.GetId().IsValid())
        {
            Session.Selection.Add(FEntityRef::To(Entity));
        }
    }
    Session.Views = Editor.GetTool<SViewportPanel>().WriteViews();
    return Session;
}

void FEditorSessions::Restore(MEditor& Editor, const FEditorSession& Session)
{
    Open(Editor, Session);
    Show(Editor, Session);
}

void FEditorSessions::Open(MEditor& Editor, const FEditorSession& Session)
{
    // Opens the scene unless already open, then the prefab tabs
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Scene = Registry.FindAsset(Session.Scene);
    if (Scene != nullptr && MAssetRegistry::CheckCanChange(*Scene).IsOk() && Session.Scene != Editor.GetSceneDocument().GetAssetId())
    {
        if (const TResult<int32> Opened = Editor.GetSceneDocument().Open(Scene->SourcePath); Opened.IsError())
        {
            FLog::Warning(LogEditorSessions, "{}", Opened.GetError().Message);
        }
    }
    for (const FAssetId Prefab : Session.Prefabs)
    {
        const FAssetEntry* const Entry = Registry.FindAsset(Prefab);
        if (Entry == nullptr)
        {
            FLog::Warning(LogEditorSessions, "A prefab of the session is gone: {}.", Prefab.ToString());
            continue;
        }
        if (MAssetRegistry::CheckCanChange(*Entry).IsError())
        {
            continue;
        }
        if (const TResult<int32> Opened = Editor.OpenPrefabDocument(Entry->SourcePath); Opened.IsError())
        {
            FLog::Warning(LogEditorSessions, "{}", Opened.GetError().Message);
        }
    }
}

void FEditorSessions::Show(MEditor& Editor, const FEditorSession& Session)
{
    const int32 DocumentCount = Editor.GetDocuments().Num();
    for (const FAssetId Asset : Session.Assets)
    {
        if (const TResult<FCommandResult> Opened = Editor.GetTool<MAssetTabsTool>().Open(Asset.ToString()); Opened.IsError())
        {
            FLog::Warning(LogEditorSessions, "{}", Opened.GetError().Message);
        }
    }
    Editor.ActivateDocument(FMath::Clamp(Session.ActiveDocument, 0, DocumentCount - 1));
    Editor.GetApplication().GetUI().FocusPanel(FEditorPanels::Viewport);

    // The selection, skipping the entities that are gone
    TArray<MEntity> Entities;
    for (const FEntityRef& Reference : Session.Selection)
    {
        if (const MEntity Entity = Reference.Resolve(Editor.GetShownWorld()); Entity.IsValid())
        {
            Entities.Add(Entity);
        }
    }
    Editor.SelectMany(Entities);
    Editor.GetTool<SViewportPanel>().ReadViews(Session.Views);
    FLog::Info(LogEditorSessions, "Restored the session: {}, {} open, {} selected.",
        Editor.GetSceneDocument().GetName(),
        FString::FormatCount(DocumentCount, "tab", "tabs"), Entities.Num());
}

TResult<void> FEditorSessions::Save(const FEditorSession& Session, FStringView ProjectName)
{
    return FEditorUserFiles::Save(Folder, ProjectName, Write(Session));
}

TResult<FEditorSession> FEditorSessions::Load(FStringView ProjectName)
{
    const TResult<TOptional<FString>> Text = FEditorUserFiles::Load(Folder, ProjectName);
    ENGINE_RETURN_IF_ERROR(Text);
    if (!Text.GetValue().IsSet())
    {
        return MakeError("There is no saved session.");
    }
    if (const TResult<FString> File = FEditorUserFiles::GetFile(Folder, ProjectName); File.IsOk())
    {
        (void)FFileSystem::DeleteFile(File.GetValue());
    }
    return Read(Text.GetValue().GetValue());
}

FString FEditorSessions::Write(const FEditorSession& Session)
{
    return FPropertyText::WriteDocument(FReflection::GetStruct<FEditorSession>(), &Session, "Session");
}

TResult<FEditorSession> FEditorSessions::Read(FStringView Text)
{
    FEditorSession Session;
    ENGINE_RETURN_IF_ERROR(FPropertyText::ReadDocument(FReflection::GetStruct<FEditorSession>(), &Session, Text, "Session"));
    return Session;
}
