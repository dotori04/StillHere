#pragma once

#include "Widgets/SCompoundWidget.h"

class STextBlock;

class SSHGameplayCards : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SSHGameplayCards) {}
    SLATE_END_ARGS()

    void Construct(const FArguments& Args);
    void SetStatus(const FString& Title, const FString& Detail, const FString& Controls, bool bWarning = false);
    void SetInteraction(const FString& Prompt, float Opacity = 1.0f);

private:
    TSharedPtr<STextBlock> StatusTitle;
    TSharedPtr<STextBlock> StatusDetail;
    TSharedPtr<STextBlock> StatusControls;
    TSharedPtr<STextBlock> ActionLabel;
    TSharedPtr<SWidget> KeyBadge;
    TSharedPtr<SWidget> ActionCard;
};
