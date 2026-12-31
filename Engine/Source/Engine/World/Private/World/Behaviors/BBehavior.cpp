#include "World/Behaviors/BBehavior.h"

#include "World/Objects/MWorld.h"

void BBehavior::SetEnabled(bool bInEnabled)
{
    if (bEnabled != bInEnabled)
    {
        bEnabled = bInEnabled;
        if (Entity.IsValid())
        {
            Entity.GetWorld()->bBehaviorsChanged = true;
        }
    }
}
