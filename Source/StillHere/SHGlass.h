#pragma once

#include "SHInterfaceFont.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"

namespace SHGlass
{
    inline const FLinearColor White(0.98f, 0.99f, 1.0f);
    inline const FLinearColor Muted(0.79f, 0.85f, 0.88f);
    inline const FLinearColor Shadow(0.0f, 0.0f, 0.0f, 0.58f);
    inline const FLinearColor Edge = White.CopyWithNewOpacity(0.39f);

    inline const FSlateRoundedBoxBrush Card(FLinearColor(0.027f, 0.039f, 0.047f, 0.58f), 20.0f, Edge, 1.0f);
    inline const FSlateRoundedBoxBrush Pill(FLinearColor(0.027f, 0.039f, 0.047f, 0.61f), 24.0f, Edge, 1.0f);

    inline float ReadableScale(const FGeometry& Geometry)
    {
        constexpr float MinimumScale = 0.78f;
        const float InheritedScale = Geometry.GetAccumulatedLayoutTransform().GetScale();
        return MinimumScale / FMath::Clamp(InheritedScale, 0.25f, MinimumScale);
    }

    inline TSharedRef<SBackgroundBlur> Panel(const TSharedRef<SWidget>& Content, FMargin Padding, bool bPill = false)
    {
        const double Radius = bPill ? 24.0 : 20.0;
        return SNew(SBackgroundBlur)
            .BlurStrength(bPill ? 11.0f : 14.0f)
            .CornerRadius(FVector4(Radius, Radius, Radius, Radius))
            [
                SNew(SBorder).BorderImage(bPill ? &Pill : &Card).Padding(Padding)
                [Content]
            ];
    }

    inline const FButtonStyle& ButtonStyle(bool bPrimary = false)
    {
        static const FButtonStyle Primary = FButtonStyle()
            .SetNormal(FSlateRoundedBoxBrush(White.CopyWithNewOpacity(0.21f), 11.0f, Edge, 1.0f))
            .SetHovered(FSlateRoundedBoxBrush(White.CopyWithNewOpacity(0.30f), 11.0f, White.CopyWithNewOpacity(0.72f), 1.0f))
            .SetPressed(FSlateRoundedBoxBrush(White.CopyWithNewOpacity(0.38f), 11.0f, White, 1.0f));
        static const FButtonStyle Secondary = FButtonStyle()
            .SetNormal(FSlateRoundedBoxBrush(White.CopyWithNewOpacity(0.06f), 11.0f, White.CopyWithNewOpacity(0.14f), 1.0f))
            .SetHovered(FSlateRoundedBoxBrush(White.CopyWithNewOpacity(0.15f), 11.0f, Edge, 1.0f))
            .SetPressed(FSlateRoundedBoxBrush(White.CopyWithNewOpacity(0.23f), 11.0f, White.CopyWithNewOpacity(0.65f), 1.0f));
        return bPrimary ? Primary : Secondary;
    }
}
