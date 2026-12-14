#include "SHRewardToast.h"
#include "SHLanguage.h"
#include "SHGlass.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

void SSHRewardToast::Construct(const FArguments&)
{
    SetVisibility(EVisibility::HitTestInvisible);
    Card = SHGlass::Panel(
        SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(STextBlock)
            .Text(SHLanguage::Text(TEXT("새 노트가 열렸어요")))
            .Font(SHInterface::KoreanFont(14))
            .ColorAndOpacity(SHGlass::Muted)
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SAssignNew(Label, STextBlock).Font(SHInterface::KoreanFont(16))
            .ColorAndOpacity(SHGlass::White).WrapTextAt(260)
            .ShadowOffset(FVector2D(0, 1)).ShadowColorAndOpacity(SHGlass::Shadow)
        ], FMargin(15, 9));
    Card->SetVisibility(EVisibility::Collapsed);
    ChildSlot
    [
        SNew(SOverlay)
        + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(16)
        [Card.ToSharedRef()]
    ];
}

void SSHRewardToast::AddMemo(const FText& Title)
{
    PendingMemos.Add(Title);
    if (Remaining <= 0) { ShowNext(); }
}

void SSHRewardToast::ShowNext()
{
    if (!PendingMemos.IsEmpty())
    {
        Label->SetText(PendingMemos[0]);
        PendingMemos.RemoveAt(0);
        Remaining = 3.0f;
    }
    else
    {
        Card->SetVisibility(EVisibility::Collapsed);
        return;
    }
    Card->SetRenderOpacity(1.0f);
    Card->SetVisibility(EVisibility::HitTestInvisible);
}

void SSHRewardToast::Tick(const FGeometry& Geometry, double Now, float DeltaSeconds)
{
    SCompoundWidget::Tick(Geometry, Now, DeltaSeconds);
    if (Remaining <= 0) { return; }
    Remaining -= DeltaSeconds;
    if (Remaining <= 0) { ShowNext(); }
    else { Card->SetRenderOpacity(FMath::Min(1.0f, Remaining / 0.28f)); }
}
