#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class STextBlock;

class SSHStoryNarration : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SSHStoryNarration) {}
    SLATE_END_ARGS()

    void Construct(const FArguments& Args);
    void SetLine(const FText& Line);
    bool HasLine() const { return GetVisibility().IsVisible(); }

private:
    TSharedPtr<STextBlock> Label;
};
