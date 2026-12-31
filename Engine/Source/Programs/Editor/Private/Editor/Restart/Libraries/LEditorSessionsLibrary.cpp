#include "Editor/Restart/Libraries/LEditorSessionsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Editor/AssetTabs/Tools/MAssetTabsTool.h"
#include "Editor/Common/Libraries/LEditorUserFilesLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/ViewportPanel/Tools/MViewportTool.h"
#include "EditorFramework/Documents/Objects/MEditorDocument.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "UI/Objects/MUIContext.h"

// The log category of the session's messages
static constexpr FLogCategory LogEditorSessions = FLogCategory("EditorSessions");

FEditorSession LEditorSessionsLibrary::Capture(MEditor& Editor)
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
    for (const FEntity Entity : Editor.GetSelectedEntities())
    {
        if (Entity.GetId().IsValid())
        {
            Session.Selection.Add(FEntityRef::To(Entity));
        }
    }
    Session.Views = Editor.GetTool<MViewportTool>().WriteViews();
    return Session;
}

void LEditorSessionsLibrary::Restore(MEditor& Editor, const FEditorSession& Session)
{
    Open(Editor, Session);
    Show(Editor, Session);
}

void LEditorSessionsLibrary::Open(MEditor& Editor, const FEditorSession& Session)
{
    // Opens the scene unless already open, then the prefab tabs
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Scene = Registry.FindAsset(Session.Scene);
    if (Scene != nullptr && MAssetRegistry::CheckCanChange(*Scene).IsOk() && Session.Scene != Editor.GetSceneDocument().GetAssetId())
    {
        if (const TResult<int32> Opened = Editor.GetSceneDocument().Open(Scene->File); Opened.IsError())
        {
            LLogLibrary::Warning(LogEditorSessions, "{}", Opened.GetError().Message);
        }
    }
    for (const FAssetId Prefab : Session.Prefabs)
    {
        const FAssetEntry* const Entry = Registry.FindAsset(Prefab);
        if (Entry == nullptr)
        {
            LLogLibrary::Warning(LogEditorSessions, "A prefab of the session is gone: {}.", Prefab.ToString());
            continue;
        }
        if (MAssetRegistry::CheckCanChange(*Entry).IsError())
        {
            continue;
        }
        if (const TResult<int32> Opened = Editor.OpenPrefabDocument(Entry->File); Opened.IsError())
        {
            LLogLibrary::Warning(LogEditorSessions, "{}", Opened.GetError().Message);
        }
    }
}

void LEditorSessionsLibrary::Show(MEditor& Editor, const FEditorSession& Session)
{
    const int32 DocumentCount = Editor.GetDocuments().Num();
    for (const FAssetId Asset : Session.Assets)
    {
        if (const TResult<FCommandResult> Opened = Editor.GetTool<MAssetTabsTool>().Open(Asset.ToString()); Opened.IsError())
        {
            LLogLibrary::Warning(LogEditorSessions, "{}", Opened.GetError().Message);
        }
    }
    Editor.ActivateDocument(LMathLibrary::Clamp(Session.ActiveDocument, 0, DocumentCount - 1));
    Editor.GetApplication().GetUI().FocusPanel(FEditorPanels::Viewport);

    // The selection, skipping the entities that are gone
    TArray<FEntity> Entities;
    for (const FEntityRef& Reference : Session.Selection)
    {
        if (const FEntity Entity = Reference.Resolve(Editor.GetShownWorld()); Entity.IsValid())
        {
            Entities.Add(Entity);
        }
    }
    Editor.GetSelected().SelectMany(Entities);
    Editor.GetTool<MViewportTool>().ReadViews(Session.Views);
    LLogLibrary::Info(LogEditorSessions, "Restored the session: {}, {} open, {} selected.",
        Editor.GetSceneDocument().GetName(),
        FString::FormatCount(DocumentCount, "tab", "tabs"), Entities.Num());
}

TResult<void> LEditorSessionsLibrary::Save(const FEditorSession& Session, FStringView ProjectName)
{
    return LEditorUserFilesLibrary::Save(Folder, ProjectName, Write(Session));
}

TResult<FEditorSession> LEditorSessionsLibrary::Load(FStringView ProjectName)
{
    const TResult<TOptional<FString>> Text = LEditorUserFilesLibrary::Load(Folder, ProjectName);
    ENGINE_RETURN_IF_ERROR(Text);
    if (!Text.GetValue().IsSet())
    {
        return MakeError("There is no saved session.");
    }
    if (const TResult<FString> File = LEditorUserFilesLibrary::GetFile(Folder, ProjectName); File.IsOk())
    {
        (void)LFileSystemLibrary::DeleteFile(File.GetValue());
    }
    return Read(Text.GetValue().GetValue());
}

FString LEditorSessionsLibrary::Write(const FEditorSession& Session)
{
    return LPropertyTextLibrary::WriteDocument(LReflectionLibrary::GetStruct<FEditorSession>(), &Session, "Session");
}

TResult<FEditorSession> LEditorSessionsLibrary::Read(FStringView Text)
{
    FEditorSession Session;
    ENGINE_RETURN_IF_ERROR(LPropertyTextLibrary::ReadDocument(LReflectionLibrary::GetStruct<FEditorSession>(), &Session, Text, "Session"));
    return Session;
}
