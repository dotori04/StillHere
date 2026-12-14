#include "SHHousingItem.h"
#include "Components/StaticMeshComponent.h"
#include "Components/ChildActorComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "SHCabinStove.h"
#include "SHSeat.h"

ASHHousingItem::ASHHousingItem()
{
    GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
}

bool ASHHousingItem::IsFloorCovering() const
{
    const FString Id = LayoutId.ToString();
    return bFloorCovering || Id.EndsWith(TEXT("Rug")) || Id.EndsWith(TEXT("Carpet")) || Id.EndsWith(TEXT("FloorMat"));
}

void ASHHousingItem::BeginPlay()
{
    Super::BeginPlay();
    InitializeInteraction();
}

FName ASHHousingItem::GetFurnitureType() const
{
    if (GetClass() == StaticClass()) { return LayoutId; }
    FString Name = GetClass()->GetName();
    Name.RemoveFromStart(TEXT("SHBP_"));
    Name.RemoveFromStart(TEXT("BP_"));
    Name.RemoveFromEnd(TEXT("_C"));
    return FName(Name);
}

ASHSeat* ASHHousingItem::GetSeat() const
{
    TArray<AActor*> Attachments;
    GetAttachedActors(Attachments);
    for (AActor* Part : Attachments)
    {
        if (ASHSeat* Seat = Cast<ASHSeat>(Part); IsValid(Seat)) { return Seat; }
    }
    return nullptr;
}

bool ASHHousingItem::IsFurnitureLamp() const
{
    const FName Type = GetFurnitureType();
    return Type == TEXT("LivingFloorLamp") || Type == TEXT("BedLamp_L");
}

void ASHHousingItem::InitializeInteraction()
{
    if (!StoveMount && (GetFurnitureType() == TEXT("CastIronStove") || LayoutId == TEXT("SH_InteriorAsset_CastIronStove")))
    {
        StoveMount = NewObject<UChildActorComponent>(this, TEXT("StoveMount"));
        StoveMount->SetupAttachment(RootComponent);
        StoveMount->SetChildActorClass(ASHCabinStove::StaticClass());
        StoveMount->RegisterComponent();
    }

    const UStaticMesh* Mesh = GetStaticMeshComponent()->GetStaticMesh();
    if (Lamp || !Mesh || !IsFurnitureLamp()) { return; }

    const bool bFloorLamp = GetFurnitureType() == TEXT("LivingFloorLamp");
    const FBox Bounds = Mesh->GetBoundingBox();
    FVector Bulb = Bounds.GetCenter();
    Bulb.Z = Bounds.Max.Z - (bFloorLamp ? 18.0 : 10.0);
    Lamp = NewObject<UPointLightComponent>(this, TEXT("FurnitureLight"));
    Lamp->SetupAttachment(GetStaticMeshComponent());
    Lamp->SetRelativeLocation(Bulb);
    Lamp->SetMobility(EComponentMobility::Movable);
    Lamp->SetLightColor(FLinearColor(1.0f, 0.73f, 0.47f));
    Lamp->SetIntensity(bFloorLamp ? 420.0f : 180.0f);
    Lamp->SetAttenuationRadius(bFloorLamp ? 450.0f : 260.0f);
    Lamp->SetSourceRadius(6.0f);
    Lamp->SetVisibility(false);
    Lamp->RegisterComponent();
}

bool ASHHousingItem::IsLampOn() const
{
    return Lamp && Lamp->IsVisible();
}

void ASHHousingItem::ToggleLamp()
{
    if (Lamp) { Lamp->SetVisibility(!Lamp->IsVisible()); }
}

ASHCabinStove* ASHHousingItem::GetStove() const
{
    return StoveMount ? Cast<ASHCabinStove>(StoveMount->GetChildActor()) : nullptr;
}
