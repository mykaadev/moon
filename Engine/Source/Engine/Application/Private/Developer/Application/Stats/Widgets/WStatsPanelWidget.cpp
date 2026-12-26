#include "Application/Stats/Widgets/WStatsPanelWidget.h"

#include "Application/Stats/Libraries/LStatsLibrary.h"
#include "Application/Stats/Subsystems/SStatsToolSubsystem.h"
#include "UI/Libraries/LUILibrary.h"

WStatsPanelWidget::WStatsPanelWidget(SStatsToolSubsystem& InTool)
    : Tool(InTool)
{
}

void WStatsPanelWidget::Draw()
{
    if (!LUILibrary::BeginProperties("Stats"))
    {
        return;
    }
    for (const FStatRow& Row : LStatsLibrary::GetRows(Tool.GetClock(), Tool.GetSettings(), Tool.GetRenderer(), LUILibrary::Scaled(1.0f)))
    {
        LUILibrary::Property(Row.Label);
        if (Row.bMono)
        {
            LUILibrary::TextMono(Row.Value);
        }
        else
        {
            LUILibrary::Text(Row.Value);
        }
    }
    LUILibrary::EndProperties();
}
