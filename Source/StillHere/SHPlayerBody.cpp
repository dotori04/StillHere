#include "SHPlayerCharacter.h"
#include "SHSeat.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    const FName HeadBone(TEXT("head"));
    constexpr float FootstepSpacing = 71.0f;
    const FVector BodyOffset(0.0, 0.0, -88.0);
    const FRotator BodyRotation(0.0, -90.0, 0.0);
}

void ASHPlayerCharacter::ConfigureCharacterBody()
{
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Body(
        TEXT("/Game/Fab/Character/Mesh/Man17/SK_MAN.SK_MAN"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Idle(
        TEXT("/Game/Fab/Character/Animation/Man17/ThirdPersonIdle.ThirdPersonIdle"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Walk(
        TEXT("/Game/Fab/Character/Animation/Man17/ThirdPersonWalk.ThirdPersonWalk"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> SitDown(
        TEXT("/Game/StillHere/Characters/Father/Animation/A_SH_SitDown.A_SH_SitDown"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> StandUp(
        TEXT("/Game/StillHere/Characters/Father/Animation/A_SH_StandUp.A_SH_StandUp"));
    static ConstructorHelpers::FObjectFinder<USoundBase> StepOne(
        TEXT("/Game/StillHere/Characters/Father/Audio/SH_StepWood_1.SH_StepWood_1"));
    static ConstructorHelpers::FObjectFinder<USoundBase> StepTwo(
        TEXT("/Game/StillHere/Characters/Father/Audio/SH_StepWood_2.SH_StepWood_2"));
    BodyIdle = Idle.Object;
    BodyWalk = Walk.Object;
    BodySit = SitDown.Object;
    BodyStand = StandUp.Object;
    if (StepOne.Object) { FootstepSounds.Add(StepOne.Object); }
    if (StepTwo.Object) { FootstepSounds.Add(StepTwo.Object); }

    USkeletalMeshComponent* BodyMesh = GetMesh();
    BodyMesh->SetRelativeLocationAndRotation(BodyOffset, BodyRotation);
    BodyMesh->SetSkeletalMesh(Body.Object);
    BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BodyMesh->SetGenerateOverlapEvents(false);
    BodyMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

    // The camera mesh hides the head bone. The shadow needs the unmodified pose.
    ShadowBody = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("ShadowBody"));
    ShadowBody->SetupAttachment(BodyMesh);
    ShadowBody->SetSkeletalMesh(Body.Object);
    ShadowBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ShadowBody->SetGenerateOverlapEvents(false);
    ShadowBody->SetHiddenInGame(true);
    ShadowBody->SetCastHiddenShadow(true);
    ShadowBody->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    BodyMesh->SetCastShadow(false);
}

bool ASHPlayerCharacter::HasCharacterBody() const
{
    return GetMesh()->GetSkeletalMeshAsset() != nullptr;
}

void ASHPlayerCharacter::SetCinematicBody(bool bEnabled)
{
    bCinematicBody = bEnabled;
    UpdateCharacterBody(0.0f);
}

void ASHPlayerCharacter::SetSeatAnimationTime(UAnimSequence* Animation, float Time)
{
    if (!Animation || !HasCharacterBody()) { return; }
    for (USkeletalMeshComponent* AnimatedBody : {GetMesh(), ShadowBody.Get()})
    {
        UAnimSingleNodeInstance* Instance = AnimatedBody->GetSingleNodeInstance();
        if (!Instance || Instance->GetCurrentAsset() != Animation)
        {
            AnimatedBody->PlayAnimation(Animation, false);
            Instance = AnimatedBody->GetSingleNodeInstance();
        }
        if (Instance)
        {
            Instance->SetPlaying(false);
            Instance->SetPosition(Time, false);
        }
    }
}

void ASHPlayerCharacter::SetSeatBodyPosition(ASHSeat* Seat, const FRotator& Facing, float Weight)
{
    USkeletalMeshComponent* BodyMesh = GetMesh();
    if (!Seat)
    {
        BodyMesh->SetRelativeLocationAndRotation(BodyOffset, BodyRotation);
        return;
    }
    const FTransform& Standing = GetActorTransform();
    BodyMesh->SetWorldLocationAndRotation(FMath::Lerp(Standing.TransformPosition(BodyOffset), Seat->GetActorLocation(), Weight),
        FQuat::Slerp(Standing.GetRotation(), Facing.Quaternion(), Weight) * BodyRotation.Quaternion());
}

void ASHPlayerCharacter::UpdateCharacterBody(float DeltaSeconds)
{
    if (!HasCharacterBody()) { return; }

    const bool bSeatPose = IsSeated() || IsChangingSeatPose();
    const bool bVisible = bCinematicBody || (!IsSleeping() && !bSeatPose);

    USkeletalMeshComponent* BodyMesh = GetMesh();
    if (bCinematicBody && BodyMesh->IsBoneHiddenByName(HeadBone)) { BodyMesh->UnHideBoneByName(HeadBone); }
    if (!bCinematicBody && !BodyMesh->IsBoneHiddenByName(HeadBone)) { BodyMesh->HideBoneByName(HeadBone, PBO_None); }
    BodyMesh->SetVisibility(bVisible);
    BodyMesh->SetCastShadow(bCinematicBody);
    ShadowBody->SetCastShadow(!IsSleeping() && !bCinematicBody);

    if (bSeatPose && !bCinematicBody)
    {
        FootstepDistance = 0.45f * FootstepSpacing;
        return;
    }

    const float Speed = GetVelocity().Size2D();
    const bool bWalk = bVisible && !bCinematicBody && CanWalk() && GetCharacterMovement()->IsMovingOnGround() && Speed > 10.0f;
    UAnimSequence* Animation = bWalk ? BodyWalk.Get() : BodyIdle.Get();
    if (UAnimSingleNodeInstance* Instance = BodyMesh->GetSingleNodeInstance();
        Animation && (!Instance || Instance->GetCurrentAsset() != Animation))
    {
        BodyMesh->PlayAnimation(Animation, true);
        ShadowBody->PlayAnimation(Animation, true);
    }
    if (bWalk)
    {
        const float Direction = FVector::DotProduct(GetVelocity(), GetActorForwardVector()) < -10.0f ? -1.0f : 1.0f;
        const float Rate = Direction * FMath::Clamp(Speed / 145.0f, 0.35f, 1.35f);
        for (USkeletalMeshComponent* AnimatedBody : {BodyMesh, ShadowBody.Get()})
        {
            if (UAnimSingleNodeInstance* Instance = AnimatedBody->GetSingleNodeInstance()) { Instance->SetPlayRate(Rate); }
        }
        FootstepDistance += Speed * DeltaSeconds;
        if (FootstepDistance >= FootstepSpacing && !FootstepSounds.IsEmpty())
        {
            FootstepDistance = FMath::Fmod(FootstepDistance, FootstepSpacing);
            const FName Foot = NextFootstep == 0 ? TEXT("foot_l") : TEXT("foot_r");
            UGameplayStatics::PlaySoundAtLocation(this, FootstepSounds[NextFootstep],
                BodyMesh->GetSocketLocation(Foot), 0.34f, FMath::FRandRange(0.92f, 1.06f));
            NextFootstep = (NextFootstep + 1) % FootstepSounds.Num();
        }
    }
    else
    {
        FootstepDistance = 0.45f * FootstepSpacing;
    }
}
