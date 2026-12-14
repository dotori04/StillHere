#pragma once

#include "Widgets/SCompoundWidget.h"

class STextBlock;

class SSHRewardToast : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SSHRewardToast) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&);
    void AddMemo(const FText& Title);
    virtual void Tick(const FGeometry& Geometry, double Now, float DeltaSeconds) override;

private:
    TSharedPtr<SWidget> Card;
    TSharedPtr<STextBlock> Label;
    TArray<FText> PendingMemos;
    float Remaining = 0.0f;
    void ShowNext();
};
