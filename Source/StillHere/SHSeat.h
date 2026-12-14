#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SHSeat.generated.h"

class UBoxComponent;
class USceneComponent;

UCLASS()
class STILLHERE_API ASHSeat : public AActor
{
    GENERATED_BODY()

public:
    ASHSeat();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SH|Seat")
    TObjectPtr<UBoxComponent> InteractionBounds;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SH|Seat")
    TObjectPtr<USceneComponent> ViewAnchor;
};
