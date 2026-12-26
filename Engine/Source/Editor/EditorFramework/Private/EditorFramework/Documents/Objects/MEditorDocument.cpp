#include "EditorFramework/Documents/Objects/MEditorDocument.h"

#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "World/Objects/MWorld.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"

MEditorDocument::MEditorDocument(const MComponentRegistry& Types, MSession& Session, FStringView ContentDirectory)
    : World(MWorld::Create(&Types, EWorldType::Edit, &Session)), Transactions(MakeUnique<MTransactions>(*World, Types)), File(MakeUnique<MSceneDocument>(*Transactions, Types, ContentDirectory, Session.FindSubsystem<SPrefabLibrarySubsystem>(), Session.FindSubsystem<MJobSystem>()))
{
}

MEditorDocument::~MEditorDocument()
{
    File.Reset();
    Transactions.Reset();
    World.Reset();
}
