#include "Documents/MEditorDocument.h"

#include "SceneEditing/MSceneDocument.h"
#include "Transactions/MTransactions.h"
#include "World/MWorld.h"

MEditorDocument::MEditorDocument(const MComponentRegistry& Types, FStringView ContentDirectory, MPrefabLibrary* Prefabs)
    : World(MWorld::Create(&Types, EWorldKind::Edit)), Transactions(MakeUnique<MTransactions>(*World, Types)), File(MakeUnique<MSceneDocument>(*Transactions, Types, ContentDirectory, Prefabs))
{
}

MEditorDocument::~MEditorDocument()
{
    File.Reset();
    Transactions.Reset();
    World.Reset();
}
