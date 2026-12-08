#include "Restart/Library/FEditorSessions.h"

#include "Common/Library/FEditorUserFiles.h"
#include "Documents/MEditorDocument.h"
#include "FileSystem/Library/FFileSystem.h"
#include "MEditor.h"
#include "Reflection/Library/FPropertyText.h"
#include "Reflection/Library/FReflection.h"
#include "SceneEditing/MSceneDocument.h"
#include "ViewportPanel/UI/SViewportPanel.h"

// The log category of the session's messages
static constexpr FLogCategory LogEditorSessions{"EditorSessions"};

FEditorSession FEditorSessions::Capture(MEditor& Editor)
{
    FEditorSession Session;
    Session.Scene = Editor.GetSceneDocument().IsUntitled() ? FString() : Editor.GetSceneDocument().GetReference();
    const TArray<MEditorDocument*> Documents = Editor.GetDocuments();
    for (int32 Index = 1; Index < Documents.Num(); ++Index)
    {
        Session.Prefabs.Add(Documents[Index]->GetFile().GetReference());
    }
    Session.ActiveDocument = Editor.GetActiveDocument();
    for (const MEntity Entity : Editor.GetSelectedEntities())
    {
        if (Entity.GetId().IsValid())
        {
            Session.Selection.Add(FEntityRef::To(Entity));
        }
    }
    Session.Views = Editor.GetViewport().WriteViews();
    return Session;
}

void FEditorSessions::Restore(MEditor& Editor, const FEditorSession& Session)
{
    // The scene, unless it is the one open already, then the prefab tabs
    if (!Session.Scene.IsEmpty() && Session.Scene != Editor.GetSceneDocument().GetReference())
    {
        if (const TResult<int32> Opened = Editor.GetSceneDocument().Open(Session.Scene); Opened.IsError())
        {
            FLog::Warning(LogEditorSessions, "{}", Opened.GetError().Message);
        }
    }
    for (const FString& Prefab : Session.Prefabs)
    {
        if (const TResult<int32> Opened = Editor.OpenPrefabDocument(Prefab); Opened.IsError())
        {
            FLog::Warning(LogEditorSessions, "{}", Opened.GetError().Message);
        }
    }
    const int32 DocumentCount = Editor.GetDocuments().Num();
    Editor.ActivateDocument(FMath::Clamp(Session.ActiveDocument, 0, DocumentCount - 1));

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
    Editor.GetViewport().ReadViews(Session.Views);
    FLog::Info(LogEditorSessions, "Restored the session: {}, {} open, {} selected.",
        Session.Scene.IsEmpty() ? FString("an untitled scene") : Session.Scene,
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
