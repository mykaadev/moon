#include "Game/MOutpostGame.h"

#include "Scatter/MRockScatter.h"

IMPLEMENT_GAME(MOutpostGame)

void MOutpostGame::RegisterComponents(MComponentRegistry& Types)
{
    MRockScatter::RegisterComponents(Types);
}

void MOutpostGame::OnStart(MApplication& Application)
{
    MRockScatter::AddTo(Application);
}
