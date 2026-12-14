#pragma once

#include "GameFramework/Actor.h"
#include "SHCabinStove.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UAudioComponent;

UCLASS()
class STILLHERE_API ASHCabinStove : public AActor
{
    GENERATED_BODY()
public:
    ASHCabinStove();
    virtual void Tick(float DeltaSeconds) override;
    void ToggleFire();
    bool IsLit() const { return bLit; }

private:
    UPROPERTY(VisibleAnywhere, Category="Stove")
    TObjectPtr<UStaticMeshComponent> Fire;
    UPROPERTY(VisibleAnywhere, Category="Stove")
    TObjectPtr<UPointLightComponent> Firelight;
    UPROPERTY(VisibleAnywhere, Category="Stove")
    TObjectPtr<UAudioComponent> Crackle;
    bool bLit = false;
};
