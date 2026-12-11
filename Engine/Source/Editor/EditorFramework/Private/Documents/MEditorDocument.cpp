#include "Documents/MEditorDocument.h"

#include "Prefabs/MPrefabLibrary.h"
#include "SceneEditing/MSceneDocument.h"
#include "Transactions/MTransactions.h"
#include "World/MWorld.h"

MEditorDocument::MEditorDocument(const MComponentRegistry& Types, MSession& Session, FStringView ContentDirectory)
    : World(MWorld::Create(&Types, EWorldKind::Edit, &Session)), Transactions(MakeUnique<MTransactions>(*World, Types)), File(MakeUnique<MSceneDocument>(*Transactions, Types, ContentDirectory, Session.Find<MPrefabLibrary>()))
{
}

MEditorDocument::~MEditorDocument()
{
    File.Reset();
    Transactions.Reset();
    World.Reset();
}
