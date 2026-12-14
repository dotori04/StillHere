#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "SHCabinFinishes.h"
#include "SHPlayerCharacter.generated.h"

class UCameraComponent;
class AHUD;
class UAnimSequence;
class UStaticMeshComponent;
class UAudioComponent;
class USoundBase;
class ASHSeat;
class ASHHousingItem;
class USHHousingSave;
class AActor;
class ADirectionalLight;
class ASkyLight;
class ASpotLight;
class AExponentialHeightFog;
class UMaterialInstanceDynamic;
class UVolumetricCloudComponent;
class USkyAtmosphereComponent;
struct FSHCabinSky;

struct FSHFurnitureRow
{
    FName Id;
    FString Label;
    FName Product;
    int32 Price = 0;
    int32 Quantity = 0;
    int32 BonusPercent = 0;
};

UENUM(BlueprintType)
enum class ESHWeather : uint8
{
    Clear,
    Rain,
    Storm,
    Wind = 4,
    Snow = 5
};

UCLASS()
class STILLHERE_API ASHPlayerCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    ASHPlayerCharacter();
    virtual void Tick(float DeltaSeconds) override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    virtual void PawnClientRestart() override;
    virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;

    UFUNCTION(Exec)
    void SHStoryPreview();

    UFUNCTION(Exec)
    void SHPreviewEnding();

    UFUNCTION(Exec)
    void SHEnding();

    UFUNCTION(Exec)
    void SHPreviewEnvironment(float Hour, FName Weather, bool bLegacyHeading);

    UFUNCTION(Exec)
    void SHResetProgress();

    UFUNCTION(BlueprintPure, Category="SH|Time")
    float GetTimeOfDay() const { return TimeOfDay; }

    UFUNCTION(BlueprintPure, Category="SH|Time")
    int32 GetTimeScale() const { return 1 << TimeScaleStep; }

    UFUNCTION(BlueprintPure, Category="SH|Weather")
    bool IsRaining() const { return CurrentWeather == ESHWeather::Rain; }

    UFUNCTION(BlueprintPure, Category="SH|Time")
    int32 GetTripDay() const { return TripDayIndex + 1; }
    UFUNCTION(BlueprintPure, Category="SH|Cabin")
    bool IsCabinStay() const { return bCabinStay; }
    bool IsLookingAtBed() const;
    bool IsSeated() const;
    float GetSeatedSeconds() const;
    FText GetFurnitureInteractionPrompt() const;
    bool CanSleep() const;
    bool HasNextMorning() const;
    UFUNCTION(BlueprintPure, Category="SH|Bed")
    bool IsSleeping() const { return BedPhase != EBedPhase::None; }
    float GetSleepFade() const;
    void SetStoryInputBlocked(bool bBlocked);
    void BeginEndingSunset();
    void SetEndingSunsetProgress(float Progress);
    bool HasCharacterBody() const;
    void SetCinematicBody(bool bEnabled);
    bool IsHousingOpen() const { return bHousingOpen; }
    bool HasHousingSelection() const { return SelectedItem != nullptr; }
    bool IsPlacingFloorCovering() const;
    bool IsPlacementValid() const { return bPlacementValid; }
    bool IsHousingPrecise() const { return bHousingPrecise; }
    void DrawHousingGizmo(AHUD& HUD) const;
    TArray<FSHFurnitureRow> GetFurnitureRows(bool bStorage) const;
    UFUNCTION(BlueprintPure, Category="SH|Housing")
    int32 GetRestPoints() const;
    UFUNCTION(BlueprintPure, Category="SH|Housing")
    float GetPointsPerMinute() const;
    UFUNCTION(BlueprintPure, Category="SH|Weather")
    FName GetCabinSky() const;
    UFUNCTION(BlueprintPure, Category="SH|Weather")
    bool OwnsCabinSky(FName Id) const;
    UFUNCTION(BlueprintCallable, Category="SH|Weather")
    bool BuyAndApplyCabinSky(FName Id);
    UFUNCTION(BlueprintCallable, Category="SH|Weather")
    bool SetCabinSky(FName Id);
    UFUNCTION(BlueprintPure, Category="SH|Housing")
    FName GetCabinFinish(bool bWallpaper) const;
    UFUNCTION(BlueprintPure, Category="SH|Housing")
    FName GetCabinFinishForSurface(ESHCabinSurface Surface) const;
    UFUNCTION(BlueprintCallable, Category="SH|Housing")
    bool SetCabinFinish(FName Id);
    UFUNCTION(BlueprintCallable, Category="SH|Housing")
    FText BuyFurniture(FName Product);
    UFUNCTION(BlueprintPure, Category="SH|Housing")
    bool HasPurchasedFurniture(FName Product) const;
    UFUNCTION(BlueprintCallable, Category="SH|Housing")
    bool TakeStoredFurniture(FName Id);
    bool IsTakingStoredFurniture() const;

protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SH|Camera")
    TObjectPtr<UCameraComponent> ViewCamera;

    UPROPERTY(VisibleAnywhere, Category="SH|Weather")
    TObjectPtr<UAudioComponent> WeatherAmbience;

    UPROPERTY(VisibleAnywhere, Category="SH|Weather")
    TObjectPtr<UAudioComponent> WeatherWind;

    UPROPERTY(EditDefaultsOnly, Category="SH|Interaction", meta=(ClampMin="0"))
    float InteractionRange = 200.0f;

    UPROPERTY(EditDefaultsOnly, Category="SH|Time", meta=(ClampMin="0.0", ClampMax="23.99"))
    float StartHour = 11.0f;

    UPROPERTY(EditDefaultsOnly, Category="SH|Time", meta=(ClampMin="1.0"))
    float DayLengthMinutes = 16.0f;

    UPROPERTY(EditDefaultsOnly, Category="SH|Weather", meta=(ClampMin="0.0", ClampMax="1.0"))
    float DailyRainChance = 0.40f;

    UPROPERTY(EditDefaultsOnly, Category="SH|Time")
    FDateTime StartDate = FDateTime(2026, 9, 29);

private:
    bool bHousingOpen = false;
    bool bPlacementValid = false;
    bool bHousingPrecise = false;
    bool bHousingHasAim = false;
    bool bHousingWallBlocked = false;
    bool bHousingClickHeld = false;
    int32 HousingDragAxis = INDEX_NONE;
    double HousingDragDelta = 0.0;
    double HousingHeightRemainder = 0.0;
    int32 HousingHeightDirection = 0;
    FVector2D HousingDragMouseStart;
    FVector2D HousingDragDirection;
    double HousingHeightOffset = 0.0;
    FQuat HousingDragStartRotation = FQuat::Identity;
    TArray<TWeakObjectPtr<AActor>> HousingHiddenActors;
    FTransform PendingPlacement;
    TArray<FBox> HousingFloorBounds;
    TArray<TWeakObjectPtr<ASHHousingItem>> HousingFloorCoverings;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> HousingBarriers;
    TMap<FName, TWeakObjectPtr<ASHHousingItem>> HousingItems;
    TMap<FName, TWeakObjectPtr<ASHHousingItem>> FurnitureModels;
    TMap<FName, FTransform> FurnitureModelPoses;
    UPROPERTY()
    TMap<FName, TObjectPtr<UStaticMesh>> ShopFurnitureMeshes;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> ShopPreviewMaterial;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> PlacementFillMaterial;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> PlacementOutlineMaterial;
    UPROPERTY()
    TMap<FName, TObjectPtr<UMaterialInterface>> CabinFinishMaterials;
    struct FFinishSurface
    {
        TWeakObjectPtr<UStaticMeshComponent> Mesh;
        int32 Slot = 0;
        TStrongObjectPtr<UMaterialInterface> Original;
        ESHCabinSurface Surface = ESHCabinSurface::Floor;
    };
    TArray<FFinishSurface> CabinFinishSurfaces;
    void LoadShopFurnitureAssets();
    void RegisterCabinFinishSurfaces(AActor& Actor);
    void ApplyCabinFinish(ESHCabinSurface Surface);
    struct FStoredActorState { bool bHidden; bool bCollision; };
    TMap<TWeakObjectPtr<AActor>, FStoredActorState> StoredActorStates;
    UPROPERTY(Transient)
    TObjectPtr<ASHHousingItem> SelectedItem;
    UPROPERTY(Transient)
    TObjectPtr<AActor> PlacementGhost;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> GhostMaterials;
    double PlacementPreviewStartTime = 0.0;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> GhostOutline;
    UPROPERTY(Transient)
    TObjectPtr<USHHousingSave> HousingSave;
    void LoadHousing();
    void RefreshFurnitureBonus();
    void EarnRestPoints(float DeltaSeconds);
    int32 FurnitureBonusPercent = 0;
    double PointSaveElapsed = 0.0;
    ASHHousingItem* SpawnPurchasedFurniture(FName Id, FName Product);
    ASHHousingItem* CloneCabinFurniture(ASHHousingItem* Model, FName Product, const FActorSpawnParameters& Params);
    void SetFurnitureStored(ASHHousingItem* Item, bool bStored);
    void StoreSelectedFurniture();
    void BeginFurniturePreview(ASHHousingItem* Target);
    bool CrossesHousingBarrier(const FVector& Start, const FVector& End) const;
    void ToggleHousing();
    void CloseHousing();
    void BeginHousingPrecision();
    void EndHousingPrecision();
    void HousingPress();
    void HousingRelease();
    void ConfirmPlacement();
    void CancelPlacement();
    bool GetHousingAimPosition(FVector& Position, bool bAimDown = false) const;
    bool SnapCoveringToFloor(FTransform& Pose) const;
    double GetHousingWallTravelFraction(const FTransform& Start, const FVector& Movement) const;
    FBox GetHousingPreviewBoundsAtOrigin() const;
    void SetHousingPreviewRotation(const FQuat& Rotation);
    void RotateHousingWithWheel(FKey Key);
    void TickHousing(float DeltaSeconds);
    void UpdatePlacement();
    bool CheckPlacement() const;
    UPROPERTY(VisibleAnywhere, Category="SH|Body")
    TObjectPtr<USkeletalMeshComponent> ShadowBody;
    UPROPERTY()
    TObjectPtr<UAnimSequence> BodyIdle;
    UPROPERTY()
    TObjectPtr<UAnimSequence> BodyWalk;
    UPROPERTY()
    TObjectPtr<UAnimSequence> BodySit;
    UPROPERTY()
    TObjectPtr<UAnimSequence> BodyStand;
    UPROPERTY()
    TArray<TObjectPtr<USoundBase>> FootstepSounds;
    bool bCinematicBody = false;
    float FootstepDistance = 0.0f;
    int32 NextFootstep = 0;

    void ConfigureCharacterBody();
    void UpdateCharacterBody(float DeltaSeconds);
    void SetSeatAnimationTime(UAnimSequence* Animation, float Time);
    void SetSeatBodyPosition(ASHSeat* Seat, const FRotator& Facing, float Weight);

    UPROPERTY(VisibleAnywhere, Category="SH|Time")
    TObjectPtr<UAudioComponent> BirdAmbience;

    UPROPERTY(VisibleAnywhere, Category="SH|Time")
    TObjectPtr<UAudioComponent> InsectAmbience;

    UPROPERTY()
    TObjectPtr<USoundBase> OceanAmbienceSound;

    UPROPERTY()
    TMap<ESHWeather, TObjectPtr<USoundBase>> WeatherAmbienceSounds;

    UPROPERTY()
    TObjectPtr<USoundBase> EnvironmentalWindSound;

    UPROPERTY()
    TObjectPtr<USoundBase> ThunderSound;

    struct FDoorState
    {
        TWeakObjectPtr<AActor> Actor;
        FVector ClosedLocation;
        FRotator ClosedRotation;
        FVector HingeOffset = FVector::ZeroVector;
        float SlideDistance = 105.0f;
        bool bOpen = false;
        float Alpha = 0.0f;
        bool bSliding = false;
    };
    TArray<FDoorState> Doors;
    TArray<TWeakObjectPtr<AActor>> WallSwitches;
    UPROPERTY()
    TObjectPtr<ASHSeat> CurrentSeat;

    enum class ESeatMotion : uint8 { None, SitDown, StandUp };
    ESeatMotion SeatMotion = ESeatMotion::None;
    bool IsChangingSeatPose() const { return SeatMotion != ESeatMotion::None; }
    void BeginSeatMotion(ESeatMotion Motion);
    void TickSeatMotion(float DeltaSeconds);

    FVector StandingCameraOffset;
    FVector SeatCameraStart = FVector::ZeroVector;
    FRotator SeatLookStart = FRotator::ZeroRotator;
    FRotator SeatFacing = FRotator::ZeroRotator;
    float SeatMotionElapsed = 0.0f;
    double SeatSettledTime = 0.0;
    float SeatCameraPitch = 0.0f;
    float TargetFOV = 80.0f;
    bool bStartingViewChecked = false;
    UPROPERTY(Transient)
    int32 TimeScaleStep = 0;
    bool bInteractHeld = false;
    bool bDecreaseTimeScaleHeld = false;
    bool bIncreaseTimeScaleHeld = false;
    UPROPERTY(Transient)
    bool bStoryInputBlocked = false;
    enum class EBedPhase : uint8 { None, LieDown, Asleep, Wake, GetUp };
    EBedPhase BedPhase = EBedPhase::None;
    float BedPhaseSeconds = 0.0f;
    bool bSleepInPlace = false;
    FVector BedEye = FVector::ZeroVector;
    FVector RestEye = FVector::ZeroVector;
    FVector BedMotionFrom = FVector::ZeroVector;
    FRotator BedRotationFrom = FRotator::ZeroRotator;
    FRotator RestRotation = FRotator::ZeroRotator;
    FRotator RecoveryRotation = FRotator::ZeroRotator;
    TWeakObjectPtr<AActor> WakeBed;
    UPROPERTY(Transient)
    int32 TripDayIndex = 0;
    UPROPERTY(Transient)
    TArray<double> TripWakeHours;
    ESHWeather CurrentWeather = ESHWeather::Clear;
    UPROPERTY(Transient, EditInstanceOnly, AdvancedDisplay, Category="SH|Weather")
    float RainStartHour = -1.0f;
    UPROPERTY(Transient, EditInstanceOnly, AdvancedDisplay, Category="SH|Weather")
    float RainEndHour = -1.0f;

    void RollDailyRain();
    void UpdateRainSchedule();

    struct FWeatherLighting
    {
        float SunIntensity;
        float SkyIntensity;
        float FogDensity;
        float FogStart;
        float CloudCoverage;
        float CloudDensity;
        float CloudBaseKm;
        float CloudDepthKm;
        FLinearColor SunTint;
        FLinearColor FogTint;
        FLinearColor CloudColor;

        void BlendTowards(const FWeatherLighting& Target, float Alpha);
    };
    static FWeatherLighting GetWeatherLighting(ESHWeather Weather);
    FWeatherLighting WeatherLighting = GetWeatherLighting(ESHWeather::Clear);
    FLinearColor ClearSunColor = FLinearColor::White;
    FLinearColor ClearFogColor = FLinearColor::White;
    float TimeOfDay = 0.0f;
    double LocalHoursSinceStartDate = 0.0;
    double StarHoursSinceStartDate = 0.0;
    double EndingSunsetHour = 0.0;
    double CabinSkyYawOffset = 0.0;
    bool bEndingSunset = false;
    bool bEnvironmentPreview = false;
    bool bPreviewLegacyHeading = false;
    bool bCabinStay = false;
    void ToggleCabinHUD();
    double FindSunsetHour(int32 DayIndex) const;
    TWeakObjectPtr<ADirectionalLight> WeatherSun;
    TWeakObjectPtr<ADirectionalLight> WeatherLightning;
    TWeakObjectPtr<ASkyLight> WeatherSky;
    TWeakObjectPtr<USkyAtmosphereComponent> CabinAtmosphere;
    FLinearColor OriginalSkyTint = FLinearColor::White;
    float OriginalMieScale = 0.0f;
    const FSHCabinSky* ActiveSky = nullptr;
    void ApplyCabinSky(bool bUseDefault = false);
    TWeakObjectPtr<AExponentialHeightFog> WeatherFog;
    TWeakObjectPtr<ASpotLight> PorchLampLight;
    float PorchLampIntensity = 0.0f;
    TArray<TWeakObjectPtr<AActor>> RainEffects;
    TArray<TWeakObjectPtr<AActor>> WindEffects;
    TArray<TWeakObjectPtr<AActor>> SnowEffects;
    float ThunderCountdown = 0.0f;
    float LightningFlashTime = 0.0f;
    float WeatherAmbienceVolume = 0.13f;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> CloudMaterial;
    TWeakObjectPtr<UVolumetricCloudComponent> WeatherCloud;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> NightSkyMaterial;
    TWeakObjectPtr<UStaticMeshComponent> SkyDome;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> LakeSkyMaterial;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> StarChartMaterial;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> LakeshoreWaveMaterial;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> StarChartInstance;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> PorchLampLens;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> DockMaterial;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> SurfaceWeatherMaterial;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> LakeWeatherMaterials;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> SnowTreeMaterials;
    float Wetness = 0.0f;
    float SnowCover = 0.0f;
    float LakeSwell = 1.0f;
    float LakeVariationPhase = 0.0f;

    void MoveForward(float Value);
    void MoveRight(float Value);
    void Turn(float Value);
    void LookUp(float Value);
    void Zoom(float Value);
    void Interact();
    void ReleaseInteract();
    void OpenSettings();
    void TogglePhone();
    bool TraceInteraction(FHitResult& Hit) const;
    enum class EFurnitureAction { None, Sit, Sleep, Lamp, Stove, WallSwitch, Door };
    TPair<EFurnitureAction, AActor*> FindFurnitureInteraction() const;
    void StartSleep(bool bInPlace = false);
    void UpdateSleep(float DeltaSeconds);
    AActor* FindWakeBed();
    bool MoveToBedside(const AActor& Bed);
    void BeginWake(bool bNextDay);
    void SetBedPhase(EBedPhase Phase);
    void DecreaseTimeScale();
    void IncreaseTimeScale();
    void ReleaseDecreaseTimeScale();
    void ReleaseIncreaseTimeScale();
    void AdvanceClock(double Hours);
    void SelectWeather(ESHWeather Requested);
    void ApplyWeatherEffects();
    void UpdatePrecipitation(const TArray<TWeakObjectPtr<AActor>>& Effects, bool bSnow, bool bStorm, float Gust, float Amount);
    void UpdateWeather(float DeltaSeconds);
    void UpdateSkyLighting(float DeltaSeconds, float Lightning);
    void UpdateWildlifeAmbience(float DeltaSeconds);
    void ToggleDoor(AActor* Door);
    void Sit(ASHSeat* Seat);
    void Stand();
    bool CanWalk() const;
    bool IsOnFoot() const;
};
