#include "SHSeat.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"

ASHSeat::ASHSeat()
{
    PrimaryActorTick.bCanEverTick = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    InteractionBounds = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBounds"));
    InteractionBounds->SetupAttachment(RootComponent);
    InteractionBounds->SetRelativeLocation(FVector(0, 0, 40));
    InteractionBounds->SetBoxExtent(FVector(45, 45, 40));
    InteractionBounds->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    InteractionBounds->SetCollisionResponseToAllChannels(ECR_Ignore);
    InteractionBounds->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

    ViewAnchor = CreateDefaultSubobject<USceneComponent>(TEXT("ViewAnchor"));
    ViewAnchor->SetupAttachment(RootComponent);
    ViewAnchor->SetRelativeLocation(FVector(0, 0, 118));
}
