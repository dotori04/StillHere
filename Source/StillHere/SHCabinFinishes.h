#pragma once

#include "CoreMinimal.h"
#include "SHCabinFinishes.generated.h"

UENUM(BlueprintType)
enum class ESHCabinSurface : uint8
{
    Floor,
    Walls,
    Ceiling
};

struct FSHCabinFinish
{
    FName Id;
    ESHCabinSurface Surface;
    const TCHAR* Label;
    const TCHAR* MaterialPath;
    FLinearColor Swatch;
};

namespace SHCabinFinishes
{
    struct FGroup
    {
        ESHCabinSurface Surface;
        const TCHAR* Label;
        FName Original;
    };

    inline const FGroup Groups[] = {
        {ESHCabinSurface::Floor, TEXT("바닥재"), TEXT("OriginalFloor")},
        {ESHCabinSurface::Walls, TEXT("벽지"), TEXT("OriginalWalls")},
        {ESHCabinSurface::Ceiling, TEXT("천장"), TEXT("OriginalCeiling")},
    };

    inline const FSHCabinFinish Options[] = {
        {TEXT("OriginalFloor"), ESHCabinSurface::Floor, TEXT("베이지 석재"), nullptr, {0.70f, 0.53f, 0.34f}},
        {TEXT("OakBoards"), ESHCabinSurface::Floor, TEXT("내추럴 오크"), TEXT("/Game/StillHere/Materials/SH_M_CabinFloorPBR"), {0.51f, 0.29f, 0.13f}},
        {TEXT("Herringbone"), ESHCabinSurface::Floor, TEXT("헤링본 마루"), TEXT("/Game/StillHere/Materials/SH_M_CabinHerringbone"), {0.35f, 0.19f, 0.09f}},
        {TEXT("OriginalWalls"), ESHCabinSurface::Walls, TEXT("기존 목재 벽"), nullptr, {0.50f, 0.26f, 0.10f}},
        {TEXT("LimePlaster"), ESHCabinSurface::Walls, TEXT("아이보리 회벽"), TEXT("/Game/StillHere/Materials/SH_M_LimePlaster"), {0.77f, 0.72f, 0.62f}},
        {TEXT("SagePaper"), ESHCabinSurface::Walls, TEXT("세이지 벽지"), TEXT("/Game/StillHere/Materials/SH_M_CabinSageWallpaper"), {0.33f, 0.43f, 0.35f}},
        {TEXT("OriginalCeiling"), ESHCabinSurface::Ceiling, TEXT("기존 목재 천장"), nullptr, {0.52f, 0.29f, 0.12f}},
        {TEXT("WhitewashedCeiling"), ESHCabinSurface::Ceiling, TEXT("백색 목재"), TEXT("/Game/StillHere/Materials/SH_M_WhitewashedCeiling"), {0.80f, 0.79f, 0.74f}},
        {TEXT("IvoryCeiling"), ESHCabinSurface::Ceiling, TEXT("아이보리 천장"), TEXT("/Game/StillHere/Materials/SH_M_LimePlaster"), {0.77f, 0.72f, 0.62f}},
    };

    inline const FSHCabinFinish* Find(FName Id)
    {
        for (const FSHCabinFinish& Option : Options)
        {
            if (Option.Id == Id) { return &Option; }
        }
        return nullptr;
    }
}
