#include "SHWeatherHUD.h"
#include "SHLanguage.h"
#include "SHInterfaceFont.h"
#include "SHRewardToast.h"

#include "SHPlayerCharacter.h"
#include "SHStoryNarration.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"

namespace
{
    struct FEndingMonologueLine
    {
        float StartTime;
        float Duration;
        const TCHAR* Text;
    };

    const FEndingMonologueLine CabinMonologue[] = {
        {0.8f, 4.7f, TEXT("애들이 엄마랑 떠나던 날, 몇 달이면 나도 간다고 했다. 여기서 하던 일만 마저 끝내고.")},
        {6.1f, 4.9f, TEXT("돌아오는 표를 앞당겼다. 한국에 와서 옛날 사진을 뒤졌고, 넷이 묵었던 이 방을 다시 잡았다.")},
        {11.6f, 4.7f, TEXT("나는 그 애가 나를 보고 싶지 않은 줄 알았다. 여기 와서야 알았다. 내가 온다는 말도 못 들었더라.")},
        {17.1f, 3.8f, TEXT("창가에 서 있으니 마지막 빛이 식탁 끝까지 들어왔다.")},
    };

    constexpr float SunsetCutAt = 17.1f;
    constexpr float FadeStart = 25.0f;
    constexpr float FadeEnd = 27.3f;
    constexpr float SunsetClockSeconds = 43.0f;
    constexpr float TitleFadeSeconds = 0.8f;
}

#if !UE_BUILD_SHIPPING
void ASHWeatherHUD::PreviewEnding()
{
    ASHPlayerCharacter* Player = GetStoryPlayer();
    if (!Player || Player->IsCabinStay() || Player->IsSleeping() || bEnding || !CabinWindow.IsValid()) { return; }
    if (bPhoneOpen) { ClosePhone(); }
    StartEnding(*Player);
}
#endif

void ASHWeatherHUD::StartEnding(ASHPlayerCharacter& Player)
{
    bEnding = true;
    if (RewardToast) { RewardToast->SetVisibility(EVisibility::Collapsed); }
    EndingShot = EEndingShot::Cabin;
    EndingElapsed = 0.0f;
    EndingCue = 0;
    SceneLines.Reset();
    NarrationRemaining = 0.0f;
    if (NarrationOverlay) { NarrationOverlay->SetLine(FText::GetEmpty()); }

    Player.SetStoryInputBlocked(true);
    Player.BeginEndingSunset();

    const FVector Window = CabinWindow->GetActorLocation();
    FVector Mark = Window + FVector(-105.0, 32.0, -65.0);
    FHitResult Floor;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(EndingCabinFloor), false, &Player);
    if (GetWorld()->LineTraceSingleByChannel(Floor, Mark, Mark - FVector(0.0, 0.0, 100.0), ECC_Visibility, Query))
    {
        Mark.Z = Floor.ImpactPoint.Z + Player.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    }
    Player.SetActorLocationAndRotation(Mark, FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
    PlayerOwner->SetControlRotation(FRotator::ZeroRotator);
    Player.SetCinematicBody(true);
    CutEndingCamera(Window + FVector(-250.0, 115.0, 18.0), Window + FVector(400.0, 36.0, 39.0), 62.0f);
}

void ASHWeatherHUD::CutEndingCamera(const FVector& Location, const FVector& AimAt, float Fov)
{
    const FRotator Rotation = (AimAt - Location).Rotation();
    if (!EndingCamera)
    {
        FActorSpawnParameters Spawn;
        Spawn.ObjectFlags = RF_Transient;
        Spawn.Owner = this;
        EndingCamera = GetWorld()->SpawnActor<ACameraActor>(Location, Rotation, Spawn);
        if (!EndingCamera) { return; }
        PlayerOwner->SetViewTarget(EndingCamera);
    }
    EndingCamera->SetActorLocationAndRotation(Location, Rotation);
    EndingCamera->GetCameraComponent()->SetFieldOfView(Fov);
    PlayerOwner->PlayerCameraManager->SetGameCameraCutThisFrame();
}

void ASHWeatherHUD::UpdateEnding(ASHPlayerCharacter& Player, float DeltaSeconds)
{
    EndingElapsed += DeltaSeconds;
    if (EndingShot == EEndingShot::Title) { return; }

    Player.SetEndingSunsetProgress(EndingElapsed / SunsetClockSeconds);
    if (EndingCue < UE_ARRAY_COUNT(CabinMonologue) && EndingElapsed >= CabinMonologue[EndingCue].StartTime)
    {
        const FEndingMonologueLine& Line = CabinMonologue[EndingCue++];
        ShowNarration(SHLanguage::Text(Line.Text), Line.Duration);
    }
    if (EndingShot == EEndingShot::Cabin && EndingElapsed >= SunsetCutAt)
    {
        const FVector Window = CabinWindow->GetActorLocation();
        const FVector Eye = Window + FVector(-95.0, 58.0, 24.0);
        CutEndingCamera(Eye, Eye + FVector(900.0, -125.0, -34.0), 54.0f);
        Player.SetCinematicBody(false);
        Player.SetActorHiddenInGame(true);
        EndingShot = EEndingShot::Sunset;
    }
    if (EndingElapsed >= FadeEnd)
    {
        EndingShot = EEndingShot::Title;
        EndingElapsed = 0.0f;
    }
}

void ASHWeatherHUD::DrawEnding()
{
    const float Black = EndingShot == EEndingShot::Title ? 1.0f : FMath::SmoothStep(FadeStart, FadeEnd, EndingElapsed);
    if (Black > 0.0f) { DrawRect(FLinearColor(0, 0, 0, Black), 0, 0, Canvas->ClipX, Canvas->ClipY); }
    if (EndingShot == EEndingShot::Title)
    {
        const float Opacity = FMath::SmoothStep(0.0f, TitleFadeSeconds, EndingElapsed);
        UFont* Font = GEngine->GetSmallFont();
        float Width, Height;
        GetTextSize(TEXT("Still Here"), Width, Height, Font, 2.3f);
        DrawText(TEXT("Still Here"), FLinearColor::White.CopyWithNewOpacity(Opacity),
            (Canvas->ClipX - Width) * 0.5f, (Canvas->ClipY - Height) * 0.5f, Font, 2.3f);
    }
}
