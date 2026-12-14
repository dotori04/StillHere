#include "SHCabinStove.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"

ASHCabinStove::ASHCabinStove()
{
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("StoveAnchor"));
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    PrimaryActorTick.TickInterval = 0.06f;

    UStaticMeshComponent* Wood = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Kindling"));
    Wood->SetupAttachment(RootComponent);
    Wood->SetRelativeLocation(FVector(0, 9, 76));
    Wood->SetRelativeScale3D(FVector(1.35f, 1.15f, 2.2f));
    Wood->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sticks(TEXT("/Game/Fab/Cabin/Mesh/Fishermans_Cabin/SM_Sticks_01"));
    Wood->SetStaticMesh(Sticks.Object);

    Fire = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flames"));
    Fire->SetupAttachment(RootComponent);
    Fire->SetRelativeLocation(FVector(0, 11, 96));
    Fire->SetRelativeRotation(FRotator(0, 0, 90));
    Fire->SetRelativeScale3D(FVector(0.44f, 0.46f, 1.0f));
    Fire->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Fire->SetCastShadow(false);
    Fire->SetVisibility(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Flames(TEXT("/Game/StillHere/Materials/SH_M_StoveFire"));
    Fire->SetStaticMesh(Plane.Object);
    Fire->SetMaterial(0, Flames.Object);

    Firelight = CreateDefaultSubobject<UPointLightComponent>(TEXT("Firelight"));
    Firelight->SetupAttachment(RootComponent);
    Firelight->SetRelativeLocation(FVector(0, 30, 91));
    Firelight->SetLightColor(FLinearColor(1.0f, 0.32f, 0.075f));
    Firelight->SetIntensity(420.0f);
    Firelight->SetAttenuationRadius(300.0f);
    Firelight->SetVisibility(false);

    Crackle = CreateDefaultSubobject<UAudioComponent>(TEXT("Crackle"));
    Crackle->SetupAttachment(RootComponent);
    Crackle->SetRelativeLocation(FVector(0, 12, 76));
    Crackle->SetAutoActivate(false);
    Crackle->SetVolumeMultiplier(0.55f);
    static ConstructorHelpers::FObjectFinder<USoundWave> Loop(TEXT("/Game/Fab/Ambience/Audio/Free_Sounds_Pack/Fire_Burning_Loop_2"));
    static ConstructorHelpers::FObjectFinder<USoundAttenuation> Attenuation(TEXT("/Game/StillHere/Audio/SH_SA_Fire"));
    Crackle->SetSound(Loop.Object);
    Crackle->AttenuationSettings = Attenuation.Object;
}

void ASHCabinStove::ToggleFire()
{
    bLit = !bLit;
    Fire->SetVisibility(bLit);
    Firelight->SetVisibility(bLit);
    SetActorTickEnabled(bLit);
    if (bLit)
    {
        Crackle->FadeIn(0.35f);
    }
    else
    {
        Crackle->FadeOut(0.4f, 0.0f);
    }
}

void ASHCabinStove::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const float Time = GetWorld()->GetTimeSeconds();
    Firelight->SetIntensity(390.0f + 23.0f * FMath::Sin(Time * 7.1f) + 14.0f * FMath::Sin(Time * 11.3f));
}
