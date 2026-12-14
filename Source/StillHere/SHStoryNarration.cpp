#include "SHStoryNarration.h"
#include "SHGlass.h"

#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

void SSHStoryNarration::Construct(const FArguments& Args)
{
    static constexpr float SubtitleAnchor = 0.80f;
    const FSlateFontInfo Font = SHInterface::KoreanFont(23.0f);
    ChildSlot
    [
        SNew(SConstraintCanvas)
        + SConstraintCanvas::Slot()
        .Anchors(FAnchors(0.12f, SubtitleAnchor, 0.88f, SubtitleAnchor))
        .Alignment(FVector2D(0.5, 0.5)).Offset(FMargin(0)).AutoSize(true)
        [
            SNew(SOverlay)
            + SOverlay::Slot().HAlign(HAlign_Center)
            [
                SHGlass::Panel(
                    SAssignNew(Label, STextBlock)
                    .Font(Font).ColorAndOpacity(SHGlass::White)
                    .ShadowOffset(FVector2D(0, 1)).ShadowColorAndOpacity(SHGlass::Shadow)
                    .Justification(ETextJustify::Center)
                    .LineHeightPercentage(1.19f)
                    .WrapTextAt_Lambda([this]
                    {
                        constexpr float MaxWidth = 740.0f;
                        const float ViewWidth = GetCachedGeometry().GetLocalSize().X;
                        if (ViewWidth <= 0.0f) { return MaxWidth; }
                        return FMath::Clamp(ViewWidth * 0.76f - 30.0f, 80.0f, MaxWidth);
                    }), FMargin(15, 9))
            ]
        ]
    ];
    SetLine(FText::GetEmpty());
}

void SSHStoryNarration::SetLine(const FText& Line)
{
    Label->SetText(Line);
    SetVisibility(Line.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
}
