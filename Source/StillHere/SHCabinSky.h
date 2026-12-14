#pragma once

#include "CoreMinimal.h"

struct FSHCabinSky
{
    FName Id;
    const TCHAR* Label;
    const TCHAR* Description;
    int32 Price;
    FLinearColor SkyTint;
    FLinearColor LightTint;
    float Haze;
    float CloudOffset;
    float FogMultiplier;
    float StarGain;
};

namespace SHCabinSky
{
    inline const FSHCabinSky Themes[] = {
        {TEXT("Lakeside"), TEXT("호숫가"), TEXT("옅은 푸른 하늘과 낮게 흐르는 구름"), 0,
            FLinearColor::White, FLinearColor::White, 1.0f, 0.0f, 1.0f, 1.0f},
        {TEXT("Apricot"), TEXT("살구빛 수평선"), TEXT("따뜻한 빛이 물드는 구름과 물가"), 80,
            {1.45f, 0.91f, 0.68f}, {1.0f, 0.80f, 0.65f}, 2.6f, 0.10f, 1.18f, 0.85f},
        {TEXT("Mist"), TEXT("물안개"), TEXT("은빛 하늘 아래 안개에 잠긴 능선"), 120,
            {0.82f, 1.08f, 1.01f}, {0.84f, 0.97f, 0.93f}, 5.0f, 0.22f, 2.5f, 0.55f},
        {TEXT("Indigo"), TEXT("별무리"), TEXT("짙푸른 낮을 지나 별이 선명해지는 밤"), 180,
            {0.52f, 0.77f, 1.27f}, {0.89f, 0.94f, 1.0f}, 0.40f, -0.13f, 0.68f, 2.2f}
    };

    inline const FSHCabinSky* Find(FName Id)
    {
        for (const auto& Theme : Themes) { if (Theme.Id == Id) { return &Theme; } }
        return nullptr;
    }
}
