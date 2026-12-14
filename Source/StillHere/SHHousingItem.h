#pragma once

#include "CoreMinimal.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/SaveGame.h"
#include "SHHousingItem.generated.h"

class ASHCabinStove;
class ASHSeat;
class UChildActorComponent;
class UPointLightComponent;

UCLASS(Blueprintable)
class STILLHERE_API ASHHousingItem : public AStaticMeshActor
{
    GENERATED_BODY()
public:
    ASHHousingItem();
    UPROPERTY(EditDefaultsOnly, Category="Housing")
    TObjectPtr<UMaterialInterface> PlacementMaterial;
    UPROPERTY(EditInstanceOnly, Category="Housing")
    FName LayoutId;
    UPROPERTY(EditAnywhere, Category="Housing")
    bool bFixedFixture = false;
    UPROPERTY(EditAnywhere, Category="Housing")
    bool bFloorCovering = false;

    bool IsFloorCovering() const;
    FName GetFurnitureType() const;
    ASHSeat* GetSeat() const;
    ASHCabinStove* GetStove() const;
    void InitializeInteraction();
    bool IsFurnitureLamp() const;
    bool HasLamp() const { return Lamp != nullptr; }
    bool IsLampOn() const;
    void ToggleLamp();

protected:
    virtual void BeginPlay() override;

private:
    UPROPERTY(Transient)
    TObjectPtr<UChildActorComponent> StoveMount;
    UPROPERTY(Transient)
    TObjectPtr<UPointLightComponent> Lamp;
};

UCLASS()
class USHHousingSave : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame)
    TMap<FName, FTransform> Placements;
    UPROPERTY(SaveGame)
    int32 FurnitureBudget = 300000;
    // Negative only until the original won-denominated balance has been converted.
    UPROPERTY(SaveGame)
    int32 RestPoints = -1;
    UPROPERTY(SaveGame)
    double FractionalPoint = 0.0;
    UPROPERTY(SaveGame)
    FName SkyTheme = TEXT("Lakeside");
    UPROPERTY(SaveGame)
    TSet<FName> PurchasedSkies;
    UPROPERTY(SaveGame)
    FName FloorFinish;
    UPROPERTY(SaveGame)
    FName WallFinish;
    UPROPERTY(SaveGame)
    FName CeilingFinish;
    UPROPERTY(SaveGame)
    TMap<FName, FName> PurchasedItems;
    UPROPERTY(SaveGame)
    TSet<FName> StoredItems;
};
