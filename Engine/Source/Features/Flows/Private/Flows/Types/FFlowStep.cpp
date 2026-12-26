#include "Flows/Types/FFlowStep.h"

#include "Flows/Objects/MFlowRun.h"

void FFlowStep::Update(MFlowRun& Flow) const
{
    Flow.Exit();
}
