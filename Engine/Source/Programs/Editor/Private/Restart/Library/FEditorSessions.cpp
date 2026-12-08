#include "Restart/Library/FEditorSessions.h"

#include "Documents/MEditorDocument.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Reflection/Library/FPropertyText.h"
#include "Reflection/Library/FReflection.h"
#include "SceneEditing/MSceneDocument.h"
#include "ViewportPanel/UI/SViewportPanel.h"

// The log category of the session's messages
static constexpr FLogCategory LogEditorSessions{"Editor"};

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

TResult<FString> FEditorSessions::GetFile(FStringView ProjectName)
{
    const TResult<FString> UserData = FPlatformPaths::GetUserDataDirectory("Engine");
    ENGINE_RETURN_IF_ERROR(UserData);
    return FPath::Combine(UserData.GetValue(), FString::Format("Sessions/{}Editor.toml", ProjectName));
}

TResult<void> FEditorSessions::Save(const FEditorSession& Session, FStringView ProjectName)
{
    const TResult<FString> File = GetFile(ProjectName);
    ENGINE_RETURN_IF_ERROR(File);
    ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(FPath::GetDirectory(File.GetValue())));
    return FFileSystem::WriteTextFile(File.GetValue(), Write(Session));
}

TResult<FEditorSession> FEditorSessions::Load(FStringView ProjectName)
{
    const TResult<FString> File = GetFile(ProjectName);
    ENGINE_RETURN_IF_ERROR(File);
    const TResult<FString> Text = FFileSystem::ReadTextFile(File.GetValue());
    ENGINE_RETURN_IF_ERROR(Text);
    (void)FFileSystem::DeleteFile(File.GetValue());
    return Read(Text.GetValue());
}

FString FEditorSessions::Write(const FEditorSession& Session)
{
    return FString::Format("[Session]\n{}", FPropertyText::Write(FReflection::GetStruct<FEditorSession>(), &Session, false, "Session"));
}

TResult<FEditorSession> FEditorSessions::Read(FStringView Text)
{
    FEditorSession Session;
    ENGINE_RETURN_IF_ERROR(FPropertyText::Read(FReflection::GetStruct<FEditorSession>(), &Session, Text, "Session"));
    return Session;
}
