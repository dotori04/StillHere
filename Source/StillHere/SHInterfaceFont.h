#pragma once

#include "Fonts/CompositeFont.h"
#include "Fonts/SlateFontInfo.h"
#include "Misc/Paths.h"

namespace SHInterface
{
    inline const FLinearColor Ink(0.019f, 0.028f, 0.029f);
    inline const FLinearColor SecondaryInk(0.092f, 0.118f, 0.119f);
    inline const FLinearColor Accent(0.024f, 0.142f, 0.137f);
    inline const FLinearColor Frost(0.965f, 0.982f, 0.978f, 0.88f);
    inline const FLinearColor WarningInk(0.38f, 0.049f, 0.028f);
    inline FSlateFontInfo KoreanFont(float Size)
    {
        static const TSharedPtr<const FCompositeFont> Font = []
        {
            auto Composite = MakeShared<FCompositeFont>(
                NAME_None, FPaths::ProjectContentDir() / TEXT("StillHere/UI/Phone/Fonts/NanumGothic.ttf"),
                EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
            Composite->FallbackTypeface.Typeface.AppendFont(NAME_None,
                FPaths::EngineContentDir() / TEXT("Slate/Fonts/DroidSansFallback.ttf"),
                EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
            return Composite;
        }();
        return FSlateFontInfo(Font, Size);
    }
}
