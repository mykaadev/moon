#include "Documents/MEditorDocument.h"

#include "Jobs/MJobSystem.h"
#include "Prefabs/MPrefabLibrary.h"
#include "SceneEditing/MSceneDocument.h"
#include "Transactions/MTransactions.h"
#include "World/MWorld.h"

MEditorDocument::MEditorDocument(const MComponentRegistry& Types, MSession& Session, FStringView ContentDirectory)
    : World(MWorld::Create(&Types, EWorldType::Edit, &Session)), Transactions(MakeUnique<MTransactions>(*World, Types)), File(MakeUnique<MSceneDocument>(*Transactions, Types, ContentDirectory, Session.FindSubsystem<MPrefabLibrary>(), Session.FindSubsystem<MJobSystem>()))
{
}

MEditorDocument::~MEditorDocument()
{
    File.Reset();
    Transactions.Reset();
    World.Reset();
}
