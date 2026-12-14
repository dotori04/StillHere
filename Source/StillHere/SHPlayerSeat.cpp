#include "SHPlayerCharacter.h"
#include "SHSeat.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"

namespace
{
    const FName ProgressCurve(TEXT("SHSeatProgress"));
    const FName ForwardCurve(TEXT("SHSeatEyeForward"));
    const FName HeightCurve(TEXT("SHSeatEyeHeight"));
    const FName PitchCurve(TEXT("SHSeatEyePitch"));

    FRotator YawOnly(FRotator Rotation)
    {
        return FRotator(0, Rotation.Yaw, 0);
    }
}

void ASHPlayerCharacter::Sit(ASHSeat* Seat)
{
    if (!IsValid(Seat) || IsChangingSeatPose()) { return; }
    CurrentSeat = Seat;
    SeatFacing = Seat->ViewAnchor->GetComponentRotation();
    BeginSeatMotion(ESeatMotion::SitDown);
}

void ASHPlayerCharacter::Stand()
{
    if (IsSeated() && !IsChangingSeatPose()) { BeginSeatMotion(ESeatMotion::StandUp); }
}

float ASHPlayerCharacter::GetSeatedSeconds() const
{
    return IsSeated() && !IsChangingSeatPose()
        ? static_cast<float>(GetWorld()->GetTimeSeconds() - SeatSettledTime) : 0.0f;
}

void ASHPlayerCharacter::BeginSeatMotion(ESeatMotion Motion)
{
    SeatMotion = Motion;
    SeatMotionElapsed = 0.0f;
    SeatCameraStart = ViewCamera->GetComponentLocation();
    SeatLookStart = Controller ? Controller->GetControlRotation() : ViewCamera->GetComponentRotation();
    SeatCameraPitch = 0.0f;

    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->DisableMovement();
    bUseControllerRotationYaw = false;
    SetSeatAnimationTime(Motion == ESeatMotion::SitDown ? BodySit.Get() : BodyStand.Get(), 0.0f);
    UpdateCharacterBody(0.0f);
}

void ASHPlayerCharacter::TickSeatMotion(float DeltaSeconds)
{
    if (!IsChangingSeatPose()) { return; }

    const bool bRising = SeatMotion == ESeatMotion::StandUp || !IsSeated();
    UAnimSequence* Animation = bRising ? BodyStand.Get() : BodySit.Get();
    const float Duration = Animation ? FMath::Max(0.01f, Animation->GetPlayLength()) : 0.5f;
    SeatMotionElapsed = IsSeated() ? FMath::Min(SeatMotionElapsed + DeltaSeconds, Duration) : Duration;
    const float Phase = SeatMotionElapsed / Duration;
    const FAnimExtractContext Context(static_cast<double>(SeatMotionElapsed));
    const bool bHasMotionCurves = Animation && Animation->HasCurveData(ProgressCurve, false);
    const float Progress = bHasMotionCurves ? FMath::Clamp(Animation->EvaluateCurveData(ProgressCurve, Context), 0.0f, 1.0f)
        : FMath::SmoothStep(0.0f, 1.0f, Phase);

    if (bRising && Controller)
    {
        // The player can keep looking around while rising. Align the body before it is revealed.
        SetActorRotation(YawOnly(Controller->GetControlRotation()));
    }
    else if (Controller)
    {
        const float Turn = FMath::SmoothStep(0.0f, 0.8f, Phase);
        Controller->SetControlRotation(FQuat::Slerp(SeatLookStart.Quaternion(), SeatFacing.Quaternion(), Turn).Rotator());
    }

    const FVector Target = bRising ? GetActorTransform().TransformPosition(StandingCameraOffset)
        : CurrentSeat->ViewAnchor->GetComponentLocation();
    FVector CameraPosition = FMath::Lerp(SeatCameraStart, Target, Progress);
    if (bHasMotionCurves)
    {
        CameraPosition += YawOnly(SeatFacing).Vector() * (0.72f * Animation->EvaluateCurveData(ForwardCurve, Context));
        CameraPosition.Z += 0.72f * Animation->EvaluateCurveData(HeightCurve, Context);
        SeatCameraPitch = Animation->EvaluateCurveData(PitchCurve, Context);
    }
    ViewCamera->SetWorldLocation(CameraPosition);
    SetSeatBodyPosition(CurrentSeat.Get(), YawOnly(SeatFacing), bRising ? 1.0f - Progress : Progress);
    SetSeatAnimationTime(Animation, SeatMotionElapsed);

    if (Phase < 1.0f) { return; }

    SeatMotion = ESeatMotion::None;
    SeatCameraPitch = 0.0f;
    ViewCamera->SetWorldLocation(Target);
    if (bRising)
    {
        CurrentSeat = nullptr;
        SetSeatBodyPosition(nullptr, FRotator::ZeroRotator, 0.0f);
        ViewCamera->SetRelativeLocation(StandingCameraOffset);
        bUseControllerRotationYaw = true;
        GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    }
    else
    {
        SeatSettledTime = GetWorld()->GetTimeSeconds();
    }
}

void ASHPlayerCharacter::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
    Super::CalcCamera(DeltaTime, OutResult);
    if (!FMath::IsNearlyZero(SeatCameraPitch))
    {
        OutResult.Rotation.Pitch = FMath::ClampAngle(OutResult.Rotation.Pitch + SeatCameraPitch, -89.0, 89.0);
    }
}
