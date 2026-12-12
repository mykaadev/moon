#include "Developer/Stats/UI/SStatsPanel.h"

#include "Developer/Stats/Library/FStats.h"
#include "UI/Widgets/SUI.h"

SStatsPanel::SStatsPanel(MApplication& InApplication)
    : Application(InApplication)
{
}

void SStatsPanel::Draw()
{
    if (!SUI::BeginProperties("Stats"))
    {
        return;
    }
    for (const FStatRow& Row : FStats::GetRows(Application))
    {
        SUI::Property(Row.Label);
        if (Row.bMono)
        {
            SUI::TextMono(Row.Value);
        }
        else
        {
            SUI::Text(Row.Value);
        }
    }
    SUI::EndProperties();
}
