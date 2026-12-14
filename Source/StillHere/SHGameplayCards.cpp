#include "SHGameplayCards.h"
#include "SHGlass.h"

#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"

namespace
{
    void SetLine(STextBlock& Label, const FString& Value)
    {
        if (Label.GetText().ToString() != Value) { Label.SetText(FText::FromString(Value)); }
        Label.SetVisibility(Value.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
    }
}

void SSHGameplayCards::Construct(const FArguments& Args)
{
    static const FSlateRoundedBoxBrush KeyFace(SHGlass::White, 5.0f);
    const auto ReadableScale = [this] { return SHGlass::ReadableScale(GetCachedGeometry()); };
    const TSharedRef<SWidget> StatusContent =
        SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()
        [
            SAssignNew(StatusTitle, STextBlock).Font(SHInterface::KoreanFont(17))
            .ColorAndOpacity(SHGlass::White).ShadowOffset(FVector2D(0, 1)).ShadowColorAndOpacity(SHGlass::Shadow)
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 5, 0, 0)
        [
            SAssignNew(StatusDetail, STextBlock).Font(SHInterface::KoreanFont(13))
            .ColorAndOpacity(SHGlass::Muted).ShadowOffset(FVector2D(0, 1)).ShadowColorAndOpacity(SHGlass::Shadow)
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 5, 0, 0)
        [
            SAssignNew(StatusControls, STextBlock).Font(SHInterface::KoreanFont(13))
            .ColorAndOpacity(SHGlass::White).ShadowOffset(FVector2D(0, 1)).ShadowColorAndOpacity(SHGlass::Shadow)
        ];

    const TSharedRef<SWidget> ActionContent =
        SNew(SHorizontalBox)
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 9, 0)
        [
            SAssignNew(KeyBadge, SBorder).BorderImage(&KeyFace).Padding(FMargin(7, 3))
            [
                SNew(STextBlock).Text(FText::FromString(TEXT("F"))).Font(SHInterface::KoreanFont(13))
                .ColorAndOpacity(SHInterface::Ink)
            ]
        ]
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
        [
            SAssignNew(ActionLabel, STextBlock).Font(SHInterface::KoreanFont(15))
            .ColorAndOpacity(SHGlass::White).ShadowOffset(FVector2D(0, 1)).ShadowColorAndOpacity(SHGlass::Shadow)
        ];

    SetVisibility(EVisibility::Collapsed);
    ChildSlot
    [
        SNew(SOverlay)
        + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(20, 20, 20, 0)
        [
            SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
            [
                SNew(SDPIScaler).DPIScale_Lambda(ReadableScale)
                [
                    SHGlass::Panel(StatusContent, FMargin(16, 12))
                ]
            ]
        ]
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(16, 92, 16, 0)
        [
            SAssignNew(ActionCard, SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
            .Visibility(EVisibility::Collapsed)
            [
                SNew(SDPIScaler).DPIScale_Lambda(ReadableScale)
                [
                    SHGlass::Panel(ActionContent, FMargin(12, 7), true)
                ]
            ]
        ]
    ];
}

void SSHGameplayCards::SetStatus(const FString& Title, const FString& Detail, const FString& Controls, bool bWarning)
{
    SetLine(*StatusTitle, Title);
    SetLine(*StatusDetail, Detail);
    SetLine(*StatusControls, Controls);
    StatusTitle->SetColorAndOpacity(bWarning ? FLinearColor(1.0f, 0.68f, 0.64f) : SHGlass::White);
}

void SSHGameplayCards::SetInteraction(const FString& Prompt, float Opacity)
{
    const bool bHasKey = Prompt.StartsWith(TEXT("F  "));
    KeyBadge->SetVisibility(bHasKey ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
    SetLine(*ActionLabel, bHasKey ? Prompt.RightChop(3) : Prompt);
    ActionCard->SetRenderOpacity(Opacity);
    ActionCard->SetVisibility(Prompt.IsEmpty() || Opacity <= 0.0f ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
}
