#include "SHPlayerCharacter.h"
#include "SHLanguage.h"
#include "SHCabinStove.h"
#include "SHCabinSky.h"
#include "SHGameMode.h"
#include "SHHousingItem.h"
#include "Components/SkyAtmosphereComponent.h"
#include "SHSeat.h"
#include "SHWeatherHUD.h"
#include "Components/AudioComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "EngineUtils.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/DecalActor.h"
#include "Engine/StaticMeshActor.h"
#include "Components/DecalComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/SpotLight.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr float CabinWeatherOffset = 1740.0f;
    constexpr double FrontShelterEdge = 865.0;
    constexpr double SideShelterEdge = 770.0;
    constexpr double CabinStayMorningHour = 7.5;
    constexpr float CabinStayDayMinutes = 40.0f;

    struct FPrecipitationVolume
    {
        FVector Size;
        double CenterHeight;
        float SpawnRate;
        float StormSpawnRate;
    };

    const FPrecipitationVolume RainNear { FVector(1620.0, 2640.0, 735.0), 480.0, 1080.0f, 2100.0f };
    const FPrecipitationVolume RainWide { FVector(4200.0, 9200.0, 2580.0), 1420.0, 1780.0f, 3400.0f };
    const FPrecipitationVolume SnowNear { FVector(1620.0, 2600.0, 795.0), 500.0, 900.0f, 900.0f };
    const FPrecipitationVolume SnowWide { FVector(4200.0, 9200.0, 2400.0), 1370.0, 1350.0f, 1350.0f };

    const FName SurfaceAmount(TEXT("Amount"));
    const FName SurfaceWetness(TEXT("Wetness"));
    const FName BranchSnow(TEXT("SHBranchSnow"));
    const FName CloudCoverageParameter(TEXT("Cloud_GlobalCoverage"));
    const FName CloudDensityParameter(TEXT("Cloud_GlobalDensity"));
    const FName CloudColorParameter(TEXT("Cloud_AlbedoColor"));
    const FName RainCountParameter(TEXT("User.RainCount"));
    const FName RainAreaParameter(TEXT("User.RainArea"));
    const FName RainVelocityParameter(TEXT("User.RainVelocity"));
    const FName SnowCountParameter(TEXT("User.SnowAmount"));
    const FName SnowAreaParameter(TEXT("User.SnowArea"));
    const FName SnowVelocityMinParameter(TEXT("User.SnowVelocityMin"));
    const FName SnowVelocityMaxParameter(TEXT("User.SnowVelocityMax"));
    const FName WidePrecipitationTag(TEXT("SHWidePrecipitation"));
    const FName WeatherLakeTag(TEXT("SHWeatherLake"));
    const FName LakeRainImpact(TEXT("RainImpact"));
    const FName LakeSwellParameter(TEXT("LakeSwell"));
    const FName LakeWindShiftParameter(TEXT("LakeWindShift"));
    const FName LakeSunDirectionParameter(TEXT("SunDirection"));
    const FName LakeSunReflectionGainParameter(TEXT("SunReflectionGain"));
    const FName MoonLightTag(TEXT("SHMoonlight"));
    const FName LightningLightTag(TEXT("SHLightningFlash"));
    const FName NightSkyTag(TEXT("SHNightSky"));
    const FName PorchLampMeshTag(TEXT("SHPorchLampMesh"));
    const FName PorchLampLightTag(TEXT("SHPorchLampLight"));
    const FName PorchLampLensSlot(TEXT("Material_004"));
    const FName PorchLampEmissiveParameter(TEXT("EmissiveFactor"));
    const FName CelestialRotationParameter(TEXT("CelestialRotation"));
    const FName StarVisibilityParameter(TEXT("StarVisibility"));
    const FName NightSkyWeightParameter(TEXT("NightSkyWeight"));
    const FName TwilightWeightParameter(TEXT("TwilightWeight"));
    const FName TwilightSunDirectionParameter(TEXT("TwilightSunDirection"));
    const FName MoonDirectionParameter(TEXT("MoonDirection"));
    const FName MoonVisibilityParameter(TEXT("MoonVisibility"));
    const FName SunDiskVisibilityParameter(TEXT("SunDiskVisibility"));

    constexpr float HoursPerDay = 24.0f;
    constexpr int32 MaxTimeScaleStep = 3; // 1x, 2x, 4x, 8x
    constexpr double LaterWakeHours[] = { 10.0, 9.0, 8.0, 7.0, 6.0, 4.5 };
    constexpr int32 TripLength = 1 + UE_ARRAY_COUNT(LaterWakeHours);
    constexpr float LieDownSeconds = 1.05f;
    constexpr float CollapseSeconds = 0.54f;
    constexpr float EyesClosedSeconds = 0.50f;
    constexpr float WakeSeconds = 1.35f;
    constexpr float GetUpSeconds = 1.05f;
    const FRotator LyingRotation(72.0, -38.0, 0.0);
    const FRotator StandingRotation(0.0, -38.0, 0.0);
    const FName SleepBedTag(TEXT("SHSleepBed"));
    const FName WakeBedTag(TEXT("SHWakeBed"));
    struct FBedPose
    {
        FVector Center;
        FVector Extent;
        FRotator Orientation = FRotator::ZeroRotator;
    };

    FBedPose GetBedPose(const AActor& Bed)
    {
        if (const ASHHousingItem* Item = Cast<ASHHousingItem>(&Bed))
        {
            const UStaticMeshComponent* Mesh = Item->GetStaticMeshComponent();
            if (const UStaticMesh* Asset = Mesh->GetStaticMesh())
            {
                const FBox Bounds = Asset->GetBoundingBox();
                const FVector LocalExtent = Bounds.GetExtent() * Mesh->GetComponentScale().GetAbs();
                // The mattress is authored along its local Y axis, with its foot at -Y.
                return {Mesh->GetComponentTransform().TransformPosition(Bounds.GetCenter()),
                    FVector(LocalExtent.Y, LocalExtent.X, LocalExtent.Z), FRotator(0, Mesh->GetComponentRotation().Yaw - 90.0, 0)};
            }
        }
        FBedPose Pose;
        Bed.GetActorBounds(false, Pose.Center, Pose.Extent);
        return Pose;
    }
    constexpr double SiderealRate = 1.002737909344958;
    constexpr double CabinLatitudeDegrees = 37.0;
    constexpr double CabinLongitudeDegrees = 127.5;
    constexpr double CabinUtcOffsetHours = 9.0;
    constexpr double SkyNorthYawDegrees = -92.0;

    double SinDegrees(double Angle)
    {
        return FMath::Sin(FMath::DegreesToRadians(FMath::Fmod(Angle, 360.0)));
    }

    FVector EclipticToWorld(double LongitudeDegrees, double LatitudeDegrees, double Obliquity, double SiderealAngle)
    {
        const double Latitude = FMath::DegreesToRadians(CabinLatitudeDegrees);
        const double Longitude = FMath::DegreesToRadians(FMath::Fmod(LongitudeDegrees, 360.0));
        const double EclipticLatitude = FMath::DegreesToRadians(LatitudeDegrees);
        const FVector Ecliptic(FMath::Cos(EclipticLatitude) * FMath::Cos(Longitude),
            FMath::Cos(EclipticLatitude) * FMath::Sin(Longitude), FMath::Sin(EclipticLatitude));
        const FVector Equatorial = Ecliptic.RotateAngleAxis(Obliquity, FVector::ForwardVector);
        const double Meridian = Equatorial.X * FMath::Cos(SiderealAngle) + Equatorial.Y * FMath::Sin(SiderealAngle);
        const double East = Equatorial.Y * FMath::Cos(SiderealAngle) - Equatorial.X * FMath::Sin(SiderealAngle);
        const FVector NorthEastUp(
            FMath::Cos(Latitude) * Equatorial.Z - FMath::Sin(Latitude) * Meridian,
            East,
            FMath::Sin(Latitude) * Equatorial.Z + FMath::Cos(Latitude) * Meridian);
        return NorthEastUp.RotateAngleAxis(SkyNorthYawDegrees, FVector::UpVector);
    }

    struct FCelestialDirections
    {
        FVector Sun;
        FVector Moon;
        double SiderealTurns;
    };

    FCelestialDirections GetCelestialDirections(const FDateTime& LocalDate, double LocalHours)
    {
        const double Days = LocalDate.GetDate().GetJulianDay() - 2451545.0 + (LocalHours - CabinUtcOffsetHours) / HoursPerDay;
        const double SiderealHours = FMath::Fmod(18.697375 + HoursPerDay * SiderealRate * Days + CabinLongitudeDegrees / 15.0, HoursPerDay);
        const double SiderealAngle = FMath::DegreesToRadians(SiderealHours * 15.0);
        const double Obliquity = 23.4393 - 0.0000004 * Days;

        // USNO approximate solar coordinates and dominant lunar orbital terms, referred to J2000.
        const double SolarAnomaly = 357.529 + 0.98560028 * Days;
        const double SolarLongitude = 280.459 + 0.98564736 * Days + 1.915 * SinDegrees(SolarAnomaly) + 0.020 * SinDegrees(2.0 * SolarAnomaly);
        const double MeanLunarLongitude = 218.3164477 + 13.17639648 * Days;
        const double LunarAnomaly = 134.9633964 + 13.06499295 * Days;
        const double Elongation = 297.8501921 + 12.19074912 * Days;
        const double ArgumentOfLatitude = 93.2720950 + 13.22935024 * Days;
        const double LunarLongitude = MeanLunarLongitude + 6.289 * SinDegrees(LunarAnomaly)
            + 1.274 * SinDegrees(2.0 * Elongation - LunarAnomaly) + 0.658 * SinDegrees(2.0 * Elongation)
            + 0.214 * SinDegrees(2.0 * LunarAnomaly) - 0.186 * SinDegrees(SolarAnomaly)
            - 0.114 * SinDegrees(2.0 * ArgumentOfLatitude);
        const double LunarLatitude = 5.128 * SinDegrees(ArgumentOfLatitude)
            + 0.280 * SinDegrees(LunarAnomaly + ArgumentOfLatitude)
            + 0.277 * SinDegrees(LunarAnomaly - ArgumentOfLatitude)
            + 0.173 * SinDegrees(2.0 * Elongation - ArgumentOfLatitude);

        const FVector Sun = EclipticToWorld(SolarLongitude, 0.0, Obliquity, SiderealAngle);
        // Nearby Moon rises lower at the ground observer than it does from the Earth's center.
        const FVector Moon = (EclipticToWorld(LunarLongitude, LunarLatitude, Obliquity, SiderealAngle) -
            FVector::UpVector * (1.0 / 60.3)).GetSafeNormal();
        return { Sun, Moon, SiderealHours / HoursPerDay };
    }

    const FPrecipitationVolume& GetPrecipitationVolume(bool bSnow, bool bWide)
    {
        if (bSnow)
        {
            return bWide ? SnowWide : SnowNear;
        }
        return bWide ? RainWide : RainNear;
    }

    FVector GetPrecipitationCenter(const FVector& Feet, const FVector& VolumeSize, double Height, double DriftY)
    {
        FVector Center = Feet + FVector(0.0, DriftY, Height);
        const double FrontDistance = FMath::Abs(Feet.X) - FrontShelterEdge;
        const double SideDistance = FMath::Abs(Feet.Y) - SideShelterEdge;
        if (FrontDistance < 0.0 && SideDistance < 0.0)
        {
            // The main cabin view faces the lake. Keep both layers beyond the glazing and porch roof.
            Center.X = FrontShelterEdge + VolumeSize.X * 0.5;
            Center.Z = Height;
        }
        else if (FrontDistance >= SideDistance)
        {
            const double Sign = FMath::Sign(Feet.X);
            Center.X = Sign * FMath::Max(FMath::Abs(Feet.X), FrontShelterEdge + VolumeSize.X * 0.5);
        }
        else
        {
            const double Sign = FMath::Sign(Feet.Y);
            Center.Y = Sign * FMath::Max(FMath::Abs(Center.Y), SideShelterEdge + VolumeSize.Y * 0.5 + 235.0);
        }
        return Center;
    }

    void AddWidePrecipitationLayer(AActor& Actor)
    {
        UNiagaraComponent* Near = Actor.FindComponentByClass<UNiagaraComponent>();
        if (!Near || !Near->GetAsset())
        {
            return;
        }

        UNiagaraComponent* Wide = NewObject<UNiagaraComponent>(&Actor);
        Wide->ComponentTags.Add(WidePrecipitationTag);
        Wide->SetAutoActivate(false);
        Wide->SetupAttachment(Near);
        Wide->SetAsset(Near->GetAsset());
        Actor.AddInstanceComponent(Wide);
        Wide->RegisterComponent();
    }
}

ASHPlayerCharacter::FWeatherLighting ASHPlayerCharacter::GetWeatherLighting(ESHWeather Weather)
{
    switch (Weather)
    {
    case ESHWeather::Rain:
        return { 16.0f, 0.72f, 0.090f, 780.0f, 0.76f, 0.039f, 0.9f, 2.6f,
            { 0.94f, 0.96f, 1.10f }, { 0.105f, 0.105f, 0.108f }, { 0.53f, 0.55f, 0.57f, 0.5f } };
    case ESHWeather::Storm:
        return { 8.0f, 0.58f, 0.122f, 710.0f, 0.91f, 0.048f, 0.65f, 8.0f,
            { 0.90f, 0.94f, 1.14f }, { 0.068f, 0.070f, 0.077f }, { 0.35f, 0.37f, 0.40f, 0.5f } };
    case ESHWeather::Wind:
        return { 135.0f, 0.69f, 0.008f, 400.0f, -0.24f, 0.008f, 2.3f, 3.8f,
            FLinearColor::White, FLinearColor::Black, { 0.94f, 0.95f, 0.97f, 0.5f } };
    case ESHWeather::Snow:
        return { 27.0f, 0.96f, 0.180f, 720.0f, 0.81f, 0.036f, 0.75f, 2.2f,
            { 0.92f, 0.98f, 1.18f }, { 0.205f, 0.224f, 0.249f }, { 0.86f, 0.90f, 0.96f, 0.5f } };
    default:
        return { 150.0f, 0.72f, 0.004f, 540.0f, -0.37f, 0.004f, 2.6f, 3.4f,
            FLinearColor::White, FLinearColor::Black, { 0.98f, 0.98f, 0.98f, 0.5f } };
    }
}

void ASHPlayerCharacter::FWeatherLighting::BlendTowards(const FWeatherLighting& Target, float Alpha)
{
    SunIntensity = FMath::Lerp(SunIntensity, Target.SunIntensity, Alpha);
    SkyIntensity = FMath::Lerp(SkyIntensity, Target.SkyIntensity, Alpha);
    FogDensity = FMath::Lerp(FogDensity, Target.FogDensity, Alpha);
    FogStart = FMath::Lerp(FogStart, Target.FogStart, Alpha);
    CloudCoverage = FMath::Lerp(CloudCoverage, Target.CloudCoverage, Alpha);
    CloudDensity = FMath::Lerp(CloudDensity, Target.CloudDensity, Alpha);
    CloudBaseKm = FMath::Lerp(CloudBaseKm, Target.CloudBaseKm, Alpha);
    CloudDepthKm = FMath::Lerp(CloudDepthKm, Target.CloudDepthKm, Alpha);
    SunTint = FMath::Lerp(SunTint, Target.SunTint, Alpha);
    FogTint = FMath::Lerp(FogTint, Target.FogTint, Alpha);
    CloudColor = FMath::Lerp(CloudColor, Target.CloudColor, Alpha);
}

ASHPlayerCharacter::ASHPlayerCharacter()
{
    LoadShopFurnitureAssets();
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> StarChart(TEXT("/Game/StillHere/VFX/Weather/Materials/M_SH_CelestialSky.M_SH_CelestialSky"));
    StarChartMaterial = StarChart.Object;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> LakeshoreWaves(
        TEXT("/Game/StillHere/VFX/Weather/Materials/M_SH_LakeshoreRipples.M_SH_LakeshoreRipples"));
    LakeshoreWaveMaterial = LakeshoreWaves.Object;
    PrimaryActorTick.bCanEverTick = true;
    GetCapsuleComponent()->InitCapsuleSize(32.0f, 88.0f);
    GetCharacterMovement()->MaxWalkSpeed = 140.0f;
    GetCharacterMovement()->MaxAcceleration = 850.0f;
    GetCharacterMovement()->BrakingDecelerationWalking = 850.0f;
    GetCharacterMovement()->MaxStepHeight = 20.0f;
    GetCharacterMovement()->JumpZVelocity = 0.0f;
    GetCharacterMovement()->GetNavAgentPropertiesRef().bCanJump = false;
    bUseControllerRotationYaw = true;

    StandingCameraOffset = FVector(11, 0, 72);
    ViewCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("SHViewCamera"));
    ViewCamera->SetupAttachment(GetCapsuleComponent());
    ViewCamera->SetRelativeLocation(StandingCameraOffset);
    ViewCamera->bUsePawnControlRotation = true;
    ViewCamera->FieldOfView = 80.0f;
    ConfigureCharacterBody();

    WeatherAmbience = CreateDefaultSubobject<UAudioComponent>(TEXT("WeatherAmbience"));
    WeatherAmbience->SetupAttachment(GetCapsuleComponent());
    WeatherAmbience->bAutoActivate = false;
    WeatherWind = CreateDefaultSubobject<UAudioComponent>(TEXT("WeatherWind"));
    WeatherWind->SetupAttachment(GetCapsuleComponent());
    WeatherWind->bAutoActivate = false;

    static ConstructorHelpers::FObjectFinder<USoundBase> OceanSound(
        TEXT("/Game/Fab/Water/Audio/Fishermans_Cabin/SW_OceanAudio.SW_OceanAudio"));
    static ConstructorHelpers::FObjectFinder<USoundBase> BirdSound(
        TEXT("/Game/Fab/Ambience/Audio/Essential_Ambience_SK/Ambience_Suburban_Park_Morning_Bird_Cue.Ambience_Suburban_Park_Morning_Bird_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> InsectSound(
        TEXT("/Game/Fab/Ambience/Audio/Essential_Ambience_SK/Ambience_Suburban_Park_Night_Insects_Cue.Ambience_Suburban_Park_Night_Insects_Cue"));
    OceanAmbienceSound = OceanSound.Object;
    static ConstructorHelpers::FObjectFinder<USoundBase> RainSound(
        TEXT("/Game/Fab/Weather/Audio/Essential_Ambience_SK/Ambience_Forest_Rain_1_Cue.Ambience_Forest_Rain_1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> StormSound(
        TEXT("/Game/Fab/Weather/Audio/Essential_Ambience_SK/Ambience_Forest_Rain_2_Cue.Ambience_Forest_Rain_2_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> WindSound(
        TEXT("/Game/Fab/Weather/Audio/Essential_Ambience_SK/Ambience_Countryside_2_Wind_Cue.Ambience_Countryside_2_Wind_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> SnowSound(
        TEXT("/Game/Fab/Weather/Audio/Essential_Ambience_SK/Ambience_Snow_Wind_Cue.Ambience_Snow_Wind_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> EnvironmentalWind(
        TEXT("/Game/Fab/Weather/Audio/Vefects/SFX_Vefects_Wind_VFX_Wind_Environmental_Loop_01_Cue.SFX_Vefects_Wind_VFX_Wind_Environmental_Loop_01_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> Thunder(
        TEXT("/Game/Fab/Weather/Audio/Thunder_Sounds/CUE_Thunder_Lightning_Ambience_Field_recording_Cue.CUE_Thunder_Lightning_Ambience_Field_recording_Cue"));
    WeatherAmbienceSounds.Add(ESHWeather::Rain, RainSound.Object);
    WeatherAmbienceSounds.Add(ESHWeather::Storm, StormSound.Object);
    WeatherAmbienceSounds.Add(ESHWeather::Wind, WindSound.Object);
    WeatherAmbienceSounds.Add(ESHWeather::Snow, SnowSound.Object);
    EnvironmentalWindSound = EnvironmentalWind.Object;
    ThunderSound = Thunder.Object;

    BirdAmbience = CreateDefaultSubobject<UAudioComponent>(TEXT("BirdAmbience"));
    BirdAmbience->SetupAttachment(GetCapsuleComponent());
    BirdAmbience->bAutoActivate = false;
    BirdAmbience->SetSound(BirdSound.Object);
    BirdAmbience->VolumeMultiplier = 0.0f;

    InsectAmbience = CreateDefaultSubobject<UAudioComponent>(TEXT("InsectAmbience"));
    InsectAmbience->SetupAttachment(GetCapsuleComponent());
    InsectAmbience->bAutoActivate = false;
    InsectAmbience->SetSound(InsectSound.Object);
    InsectAmbience->VolumeMultiplier = 0.0f;
}

void ASHPlayerCharacter::BeginPlay()
{
    Super::BeginPlay();
    if (const ASHGameMode* Mode = GetWorld()->GetAuthGameMode<ASHGameMode>())
    {
        bCabinStay = Mode->IsCabinStay();
    }
    // Map the geographic sunset to the lake-facing glazing, with the same compass throughout the trip.
    constexpr double LakeSunsetBearing = 6.0;
    CabinSkyYawOffset = LakeSunsetBearing - GetCelestialDirections(StartDate, FindSunsetHour(0)).Sun.Rotation().Yaw;
    LoadHousing();
    for (TActorIterator<ASkyAtmosphere> It(GetWorld()); It; ++It)
    {
        auto* Atmosphere = It->GetComponent();
        if (!Atmosphere || !Atmosphere->IsVisible()) { continue; }
        CabinAtmosphere = Atmosphere;
        OriginalSkyTint = Atmosphere->SkyLuminanceFactor;
        OriginalMieScale = Atmosphere->MieScatteringScale;
        break;
    }
    TripWakeHours.Reset(TripLength);
    for (int32 DayIndex = 0; DayIndex < TripLength; ++DayIndex)
    {
        const double BaseHour = DayIndex == 0 ? StartHour : LaterWakeHours[DayIndex - 1];
        const int32 OffsetMinutes = FMath::RandRange(1, 5) * (FMath::RandBool() ? 1 : -1);
        const double WakeHour = FMath::Clamp(BaseHour + OffsetMinutes / 60.0, 0.0, 23.0 + 59.0 / 60.0);
        TripWakeHours.Add(DayIndex * HoursPerDay + WakeHour);
    }
    LocalHoursSinceStartDate = bCabinStay ? StartHour : TripWakeHours[0];
    StarHoursSinceStartDate = LocalHoursSinceStartDate;
    AdvanceClock(0.0);
    RollDailyRain();
    for (TActorIterator<AVolumetricCloud> It(GetWorld()); It; ++It)
    {
        auto* Cloud = It->FindComponentByClass<UVolumetricCloudComponent>();
        if (Cloud && Cloud->GetMaterial())
        {
            WeatherCloud = Cloud;
            CloudMaterial = UMaterialInstanceDynamic::Create(Cloud->GetMaterial(), this);
            Cloud->SetMaterial(CloudMaterial);
            break;
        }
    }
    for (TActorIterator<ADecalActor> It(GetWorld()); It; ++It)
    {
        if (It->ActorHasTag(TEXT("SH_DockWetness"))) DockMaterial = It->GetDecal()->CreateDynamicMaterialInstance();
        if (It->ActorHasTag(TEXT("SH_SurfaceSnow"))) SurfaceWeatherMaterial = It->GetDecal()->CreateDynamicMaterialInstance();
    }
    for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
    {
        if (It->ActorHasTag(LightningLightTag) || It->ActorHasTag(MoonLightTag))
        {
            WeatherLightning = *It;
            UDirectionalLightComponent* Light = CastChecked<UDirectionalLightComponent>(It->GetLightComponent());
            Light->SetIntensity(0.0f);
            Light->SetAtmosphereSunLight(false);
            Light->SetSpecularScale(0.0f);
        }
        else if (!WeatherSun.IsValid())
        {
            WeatherSun = *It;
            ClearSunColor = It->GetLightComponent()->GetLightColor();
        }
    }
    for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
    {
        if (It->ActorHasTag(NightSkyTag))
        {
            SkyDome = It->GetStaticMeshComponent();
            LakeSkyMaterial = SkyDome->CreateDynamicMaterialInstance(0);
        }
        if (It->ActorHasTag(WeatherLakeTag))
        {
            UStaticMeshComponent* WaterMesh = It->GetStaticMeshComponent();
            const UMaterialInterface* Current = WaterMesh->GetMaterial(0);
            if (LakeshoreWaveMaterial && Current && Current->GetFName() == TEXT("M_SH_LakeshoreWater"))
            {
                WaterMesh->SetMaterial(0, LakeshoreWaveMaterial);
            }
            if (UMaterialInstanceDynamic* Material = WaterMesh->CreateDynamicMaterialInstance(0))
            {
                LakeWeatherMaterials.Add(Material);
            }
        }
        if (It->ActorHasTag(PorchLampMeshTag))
        {
            UStaticMeshComponent* LampMesh = It->GetStaticMeshComponent();
            const int32 LensIndex = LampMesh->GetMaterialIndex(PorchLampLensSlot);
            if (LensIndex != INDEX_NONE)
            {
                PorchLampLens = LampMesh->CreateDynamicMaterialInstance(LensIndex);
            }
        }
    }
    ApplyCabinSky();
    for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It) { WeatherSky = *It; break; }
    for (TActorIterator<AExponentialHeightFog> It(GetWorld()); It; ++It)
    {
        WeatherFog = *It;
        ClearFogColor = It->GetComponent()->FogInscatteringLuminance;
        break;
    }
    TMap<UMaterialInterface*, UMaterialInstanceDynamic*> SharedTreeMaterials;
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        AActor* Actor = *It;
        if (Actor->ActorHasTag(PorchLampLightTag))
        {
            if (ASpotLight* Lamp = Cast<ASpotLight>(Actor))
            {
                PorchLampLight = Lamp;
                PorchLampIntensity = Lamp->GetLightComponent()->Intensity;
            }
        }
        if (!Actor->IsHidden() && Actor->ActorHasTag(TEXT("SHSnowTree")))
        {
            UStaticMeshComponent* Tree = Actor->FindComponentByClass<UStaticMeshComponent>();
            if (!Tree) continue;
            for (int32 Slot = 0; Slot < Tree->GetNumMaterials(); ++Slot)
            {
                UMaterialInterface* Source = Tree->GetMaterial(Slot);
                if (!Source || !Source->GetName().StartsWith(TEXT("MI_TreeSnow_"))) continue;
                UMaterialInstanceDynamic*& Shared = SharedTreeMaterials.FindOrAdd(Source);
                if (!Shared)
                {
                    Shared = UMaterialInstanceDynamic::Create(Source, this);
                    SnowTreeMaterials.Add(Shared);
                }
                Tree->SetMaterial(Slot, Shared);
            }
        }
        const bool bRain = Actor->ActorHasTag(TEXT("SHWeatherRain"));
        const bool bWind = Actor->ActorHasTag(TEXT("SHWeatherWind"));
        const bool bSnow = Actor->ActorHasTag(TEXT("SHWeatherSnow"));
        if (bRain || bWind || bSnow)
        {
            if (bRain) { RainEffects.Add(Actor); }
            if (bWind) { WindEffects.Add(Actor); }
            if (bSnow) { SnowEffects.Add(Actor); }
        }
        if (bRain || bSnow)
        {
            AddWidePrecipitationLayer(*Actor);
        }
        if (Actor->ActorHasTag(TEXT("SHLegacyWeatherSound")))
        {
            if (UAudioComponent* Audio = Actor->FindComponentByClass<UAudioComponent>()) { Audio->Stop(); }
        }
        if (Actor->ActorHasTag(TEXT("SHWallSwitch"))) { WallSwitches.Add(Actor); }
    }
    LakeVariationPhase = FMath::FRandRange(0.0f, 256.0f);
    SelectWeather(ESHWeather::Clear);
}

void ASHPlayerCharacter::PawnClientRestart()
{
    Super::PawnClientRestart();
    if (bStartingViewChecked || !IsLocallyControlled())
    {
        return;
    }
    bStartingViewChecked = true;
    const AActor* Bed = FindWakeBed();
    if (const ASHGameMode* Mode = GetWorld()->GetAuthGameMode<ASHGameMode>(); Mode && Mode->IsCabinStay())
    {
        const FRotator LakeView(0.0, 3.0, 0.0);
        for (TActorIterator<AActor> It(GetWorld()); It; ++It)
        {
            if (It->ActorHasTag(TEXT("SHStoryCabinWindow")))
            {
                const FVector Window = It->GetActorLocation();
                const FVector Viewpoint = Window + FVector(-445.0, -94.0, -45.0);
                if (TeleportTo(Viewpoint, LakeView) && Controller) { Controller->SetControlRotation(LakeView); }
                break;
            }
        }
        return;
    }
    if (Bed && MoveToBedside(*Bed))
    {
        RestEye = BedEye;
        BeginWake(false);
        return;
    }
    for (TActorIterator<ASHSeat> It(GetWorld()); It; ++It)
    {
        if (!It->IsHidden() && It->ActorHasTag(TEXT("SHInitialSeat")) &&
            FVector::DistSquared(It->GetActorLocation(), GetActorLocation()) < FMath::Square(250.0f))
        {
            Sit(*It);
            TickSeatMotion(TNumericLimits<float>::Max());
            break;
        }
    }
}

void ASHPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    PlayerInputComponent->BindKey(EKeys::H, IE_Pressed, this, &ASHPlayerCharacter::ToggleCabinHUD);
    PlayerInputComponent->BindKey(EKeys::E, IE_Released, this, &ASHPlayerCharacter::ToggleHousing);
    PlayerInputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ASHPlayerCharacter::HousingPress);
    PlayerInputComponent->BindKey(EKeys::LeftMouseButton, IE_Released, this, &ASHPlayerCharacter::HousingRelease);
    PlayerInputComponent->BindKey(EKeys::LeftControl, IE_Pressed, this, &ASHPlayerCharacter::BeginHousingPrecision);
    PlayerInputComponent->BindKey(EKeys::LeftControl, IE_Released, this, &ASHPlayerCharacter::EndHousingPrecision);
    PlayerInputComponent->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &ASHPlayerCharacter::RotateHousingWithWheel).bConsumeInput = false;
    PlayerInputComponent->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &ASHPlayerCharacter::RotateHousingWithWheel).bConsumeInput = false;
    PlayerInputComponent->BindKey(EKeys::B, IE_Pressed, this, &ASHPlayerCharacter::StoreSelectedFurniture);
    PlayerInputComponent->BindKey(EKeys::BackSpace, IE_Pressed, this, &ASHPlayerCharacter::CancelPlacement).bConsumeInput = false;
    PlayerInputComponent->BindAxis(TEXT("SHMoveForward"), this, &ASHPlayerCharacter::MoveForward);
    PlayerInputComponent->BindAxis(TEXT("SHMoveRight"), this, &ASHPlayerCharacter::MoveRight);
    PlayerInputComponent->BindAxis(TEXT("SHTurn"), this, &ASHPlayerCharacter::Turn);
    PlayerInputComponent->BindAxis(TEXT("SHLookUp"), this, &ASHPlayerCharacter::LookUp);
    PlayerInputComponent->BindAxis(TEXT("SHZoom"), this, &ASHPlayerCharacter::Zoom);
    PlayerInputComponent->BindKey(EKeys::F, IE_Pressed, this, &ASHPlayerCharacter::Interact);
    PlayerInputComponent->BindKey(EKeys::F, IE_Released, this, &ASHPlayerCharacter::ReleaseInteract);
    PlayerInputComponent->BindKey(EKeys::Q, IE_Released, this, &ASHPlayerCharacter::TogglePhone);
    PlayerInputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ASHPlayerCharacter::OpenSettings);
    PlayerInputComponent->BindKey(EKeys::F10, IE_Pressed, this, &ASHPlayerCharacter::OpenSettings);
    PlayerInputComponent->BindKey(EKeys::LeftBracket, IE_Pressed, this, &ASHPlayerCharacter::DecreaseTimeScale);
    PlayerInputComponent->BindKey(EKeys::LeftBracket, IE_Released, this, &ASHPlayerCharacter::ReleaseDecreaseTimeScale);
    PlayerInputComponent->BindKey(EKeys::RightBracket, IE_Pressed, this, &ASHPlayerCharacter::IncreaseTimeScale);
    PlayerInputComponent->BindKey(EKeys::RightBracket, IE_Released, this, &ASHPlayerCharacter::ReleaseIncreaseTimeScale);
}

void ASHPlayerCharacter::ToggleCabinHUD()
{
    if (!bCabinStay || bStoryInputBlocked) { return; }
    if (APlayerController* PC = Cast<APlayerController>(Controller))
    {
        if (ASHWeatherHUD* HUD = PC->GetHUD<ASHWeatherHUD>()) { HUD->ToggleCabinHUD(); }
    }
}

void ASHPlayerCharacter::OpenSettings()
{
    const APlayerController* PC = Cast<APlayerController>(GetController());
    if (ASHWeatherHUD* HUD = PC ? PC->GetHUD<ASHWeatherHUD>() : nullptr) { HUD->OpenSettings(); }
}

void ASHPlayerCharacter::SetStoryInputBlocked(bool bBlocked)
{
    if (bBlocked && bHousingOpen) { CloseHousing(); }
    bStoryInputBlocked = bBlocked;
    if (bBlocked)
    {
        bInteractHeld = false;
        bDecreaseTimeScaleHeld = false;
        bIncreaseTimeScaleHeld = false;
        GetCharacterMovement()->StopMovementImmediately();
    }
}

void ASHPlayerCharacter::TogglePhone()
{
    if (HasHousingSelection()) { return; }
    if (!IsSleeping())
    {
        const APlayerController* PC = Cast<APlayerController>(GetController());
        if (ASHWeatherHUD* HUD = PC ? PC->GetHUD<ASHWeatherHUD>() : nullptr)
        {
            HUD->TogglePhone();
        }
    }
}

void ASHPlayerCharacter::SHStoryPreview()
{
#if !UE_BUILD_SHIPPING
    const APlayerController* PC = Cast<APlayerController>(GetController());
    if (ASHWeatherHUD* HUD = PC && PC->IsLocalController() ? PC->GetHUD<ASHWeatherHUD>() : nullptr)
    {
        HUD->ToggleStoryPreview();
    }
#endif
}

void ASHPlayerCharacter::SHPreviewEnding()
{
#if !UE_BUILD_SHIPPING
    const APlayerController* PC = Cast<APlayerController>(GetController());
    if (ASHWeatherHUD* HUD = PC && PC->IsLocalController() ? PC->GetHUD<ASHWeatherHUD>() : nullptr)
    {
        HUD->PreviewEnding();
    }
#endif
}

void ASHPlayerCharacter::SHEnding()
{
    SHPreviewEnding();
}

double ASHPlayerCharacter::FindSunsetHour(int32 DayIndex) const
{
    const double Day = DayIndex * HoursPerDay;
    double Before = Day + 15.0;
    double After = Day + 21.0;
    for (int32 Step = 0; Step < 16; ++Step)
    {
        const double Mid = (Before + After) * 0.5;
        if (GetCelestialDirections(StartDate, Mid).Sun.Z > 0.0) { Before = Mid; }
        else { After = Mid; }
    }
    return (Before + After) * 0.5;
}

void ASHPlayerCharacter::SHPreviewEnvironment(float Hour, FName Weather, bool bLegacyHeading)
{
#if WITH_EDITOR
    if (!GetWorld()->IsPlayInEditor() || bEndingSunset || IsSleeping()) { return; }
    if (Weather == TEXT("Resume"))
    {
        bEnvironmentPreview = false;
        bPreviewLegacyHeading = false;
        UpdateRainSchedule();
        return;
    }
    if (Weather != TEXT("Clear") && Weather != TEXT("Rain")) { return; }
    bEnvironmentPreview = true;
    bPreviewLegacyHeading = bLegacyHeading;
    if (bCabinStay && Hour >= HoursPerDay)
    {
        LocalHoursSinceStartDate = FMath::Min(Hour, 3650.0f * HoursPerDay);
        AdvanceClock(0.0);
    }
    else
    {
        TimeOfDay = Hour < 0.0f
            ? static_cast<float>(FindSunsetHour(TripDayIndex) - TripDayIndex * HoursPerDay - 0.22)
            : FMath::Clamp(Hour, 0.0f, 23.99f);
        LocalHoursSinceStartDate = TripDayIndex * HoursPerDay + TimeOfDay;
    }
    StarHoursSinceStartDate = LocalHoursSinceStartDate;
    const ESHWeather Selected = Weather == TEXT("Rain") ? ESHWeather::Rain : ESHWeather::Clear;
    SelectWeather(Selected);
    WeatherLighting = GetWeatherLighting(Selected);
    UpdateSkyLighting(0.0f, 0.0f);
#endif
}

void ASHPlayerCharacter::BeginEndingSunset()
{
    EndingSunsetHour = FindSunsetHour(TripDayIndex);
    bEnvironmentPreview = false;
    bPreviewLegacyHeading = false;
    bEndingSunset = true;
    ApplyCabinSky(true);
    WeatherLighting = GetWeatherLighting(ESHWeather::Clear);
    if (CurrentWeather != ESHWeather::Clear) { SelectWeather(ESHWeather::Clear); }
    SetEndingSunsetProgress(0.0f);
    UpdateSkyLighting(0.0f, 0.0f);
}

void ASHPlayerCharacter::SetEndingSunsetProgress(float Progress)
{
    LocalHoursSinceStartDate = EndingSunsetHour + FMath::Lerp(-0.48, 0.23, static_cast<double>(Progress));
    StarHoursSinceStartDate = LocalHoursSinceStartDate;
    TimeOfDay = static_cast<float>(LocalHoursSinceStartDate - TripDayIndex * HoursPerDay);
}

void ASHPlayerCharacter::DecreaseTimeScale()
{
    if (bDecreaseTimeScaleHeld) { return; }
    bDecreaseTimeScaleHeld = true;
    if (!IsSleeping() && !bStoryInputBlocked)
    {
        TimeScaleStep = FMath::Max(0, TimeScaleStep - 1);
    }
}

void ASHPlayerCharacter::IncreaseTimeScale()
{
    if (bIncreaseTimeScaleHeld) { return; }
    bIncreaseTimeScaleHeld = true;
    if (!IsSleeping() && !bStoryInputBlocked)
    {
        TimeScaleStep = FMath::Min(MaxTimeScaleStep, TimeScaleStep + 1);
    }
}

void ASHPlayerCharacter::ReleaseDecreaseTimeScale() { bDecreaseTimeScaleHeld = false; }
void ASHPlayerCharacter::ReleaseIncreaseTimeScale() { bIncreaseTimeScaleHeld = false; }

void ASHPlayerCharacter::AdvanceClock(double Hours)
{
    if (bCabinStay)
    {
        LocalHoursSinceStartDate += Hours;
        const int32 NewDay = FMath::FloorToInt(LocalHoursSinceStartDate / HoursPerDay);
        TimeOfDay = static_cast<float>(LocalHoursSinceStartDate - NewDay * HoursPerDay);
        if (NewDay != TripDayIndex)
        {
            TripDayIndex = NewDay;
            RollDailyRain();
        }
        return;
    }
    const double DayStart = TripDayIndex * HoursPerDay;
    const double Midnight = DayStart + HoursPerDay;
    const double NewHours = LocalHoursSinceStartDate + Hours;
    LocalHoursSinceStartDate = FMath::Clamp(NewHours, DayStart, Midnight - 1e-6);
    TimeOfDay = static_cast<float>(LocalHoursSinceStartDate - DayStart);
    if (NewHours >= Midnight && !IsSleeping() && HasNextMorning())
    {
        StartSleep(true);
    }
}

bool ASHPlayerCharacter::HasNextMorning() const
{
    return bCabinStay || TripWakeHours.IsValidIndex(TripDayIndex + 1);
}

bool ASHPlayerCharacter::CanSleep() const
{
    return CanWalk() && WakeBed.IsValid() && !WakeBed->IsHidden() && HasNextMorning();
}

AActor* ASHPlayerCharacter::FindWakeBed()
{
    WakeBed.Reset();
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        if (!It->IsHidden() && It->ActorHasTag(WakeBedTag))
        {
            WakeBed = *It;
            const FBedPose Bed = GetBedPose(**It);
            BedEye = Bed.Center + Bed.Orientation.RotateVector(FVector(-Bed.Extent.X * 0.65, 0, Bed.Extent.Z + 25.0));
            RestRotation = (Bed.Orientation.Quaternion() * LyingRotation.Quaternion()).Rotator();
            RecoveryRotation = (Bed.Orientation + StandingRotation).GetNormalized();
            return *It;
        }
    }
    return nullptr;
}

bool ASHPlayerCharacter::MoveToBedside(const AActor& Bed)
{
    const FBedPose Pose = GetBedPose(Bed);
    const FVector Offsets[] = {{Pose.Extent.X + 86.0, 0, 0}, {0, Pose.Extent.Y + 86.0, 0},
        {0, -Pose.Extent.Y - 86.0, 0}, {-Pose.Extent.X - 86.0, 0, 0}};
    FCollisionQueryParams Params(SCENE_QUERY_STAT(SHWakeFloor), false, this);
    for (const FVector& Offset : Offsets)
    {
        FVector Destination = Pose.Center + Pose.Orientation.RotateVector(Offset);
        FHitResult Floor;
        if (!GetWorld()->LineTraceSingleByProfile(Floor, Destination + FVector(0, 0, 50),
            Destination - FVector(0, 0, 100), GetCapsuleComponent()->GetCollisionProfileName(), Params))
        {
            continue;
        }
        Destination.Z = Floor.ImpactPoint.Z + GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0;
        if (TeleportTo(Destination, RecoveryRotation, false, false)) { return true; }
    }
    return false;
}

void ASHPlayerCharacter::SetBedPhase(EBedPhase Phase)
{
    BedPhase = Phase;
    BedPhaseSeconds = 0.0f;
}

void ASHPlayerCharacter::StartSleep(bool bInPlace)
{
    if (IsSleeping() || (bInPlace ? !HasNextMorning() : !CanSleep())) { return; }
    bSleepInPlace = bInPlace;
    BedMotionFrom = ViewCamera->GetRelativeLocation();
    BedRotationFrom = Controller ? Controller->GetControlRotation() : GetActorRotation();
    if (bSleepInPlace)
    {
        const double Yaw = BedRotationFrom.Yaw;
        RestRotation = FRotator(15.0, Yaw, 48.0);
        RecoveryRotation = FRotator(0.0, Yaw, 0.0);
        RestEye = GetActorLocation() + FVector(0, 0, 31.0 - GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
        CurrentSeat = nullptr;
        SeatMotion = ESeatMotion::None;
        SeatCameraPitch = 0.0f;
        SetSeatBodyPosition(nullptr, FRotator::ZeroRotator, 0.0f);
    }
    else
    {
        FindWakeBed();
        RestEye = BedEye;
    }
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->DisableMovement();
    bUseControllerRotationYaw = false;
    SetBedPhase(EBedPhase::LieDown);
}

void ASHPlayerCharacter::BeginWake(bool bNextDay)
{
    if (bNextDay)
    {
        const int32 PreviousDay = TripDayIndex;
        if (!bCabinStay || TimeOfDay >= CabinStayMorningHour) { ++TripDayIndex; }
        LocalHoursSinceStartDate = bCabinStay
            ? TripDayIndex * HoursPerDay + CabinStayMorningHour
            : TripWakeHours[TripDayIndex];
        AdvanceClock(0.0);
        if (TripDayIndex != PreviousDay) { RollDailyRain(); }
        StarHoursSinceStartDate = LocalHoursSinceStartDate;
        if (!bSleepInPlace)
        {
            if (const AActor* Bed = WakeBed.Get()) { MoveToBedside(*Bed); }
        }
    }
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->DisableMovement();
    bUseControllerRotationYaw = false;
    ViewCamera->SetRelativeLocation(GetActorTransform().InverseTransformPosition(RestEye));
    if (Controller) { Controller->SetControlRotation(RestRotation); }
    SetBedPhase(EBedPhase::Wake);
}

float ASHPlayerCharacter::GetSleepFade() const
{
    switch (BedPhase)
    {
    case EBedPhase::LieDown:
        return bSleepInPlace ? FMath::SmoothStep(0.14f, CollapseSeconds, BedPhaseSeconds)
            : FMath::SmoothStep(0.58f, LieDownSeconds, BedPhaseSeconds);
    case EBedPhase::Asleep: return 1.0f;
    case EBedPhase::Wake: return 1.0f - FMath::SmoothStep(0.15f, 1.0f, BedPhaseSeconds);
    default: return 0.0f;
    }
}

void ASHPlayerCharacter::UpdateSleep(float DeltaSeconds)
{
    if (!IsSleeping()) { return; }
    BedPhaseSeconds += DeltaSeconds;
    const FVector LyingOffset = GetActorTransform().InverseTransformPosition(RestEye);
    switch (BedPhase)
    {
    case EBedPhase::LieDown:
    {
        const float Duration = bSleepInPlace ? CollapseSeconds : LieDownSeconds;
        const float Alpha = FMath::SmoothStep(0.0f, Duration, BedPhaseSeconds);
        ViewCamera->SetRelativeLocation(FMath::Lerp(BedMotionFrom, LyingOffset, Alpha));
        if (Controller)
        {
            Controller->SetControlRotation(FQuat::Slerp(BedRotationFrom.Quaternion(), RestRotation.Quaternion(), Alpha).Rotator());
        }
        if (BedPhaseSeconds >= Duration) { SetBedPhase(EBedPhase::Asleep); }
        break;
    }
    case EBedPhase::Asleep:
        if (BedPhaseSeconds >= EyesClosedSeconds) { BeginWake(true); }
        break;
    case EBedPhase::Wake:
        if (Controller) { Controller->SetControlRotation(RestRotation); }
        if (BedPhaseSeconds >= WakeSeconds) { SetBedPhase(EBedPhase::GetUp); }
        break;
    case EBedPhase::GetUp:
    {
        const float Alpha = FMath::SmoothStep(0.0f, GetUpSeconds, BedPhaseSeconds);
        ViewCamera->SetRelativeLocation(FMath::Lerp(LyingOffset, StandingCameraOffset, Alpha));
        if (Controller)
        {
            Controller->SetControlRotation(FQuat::Slerp(RestRotation.Quaternion(), RecoveryRotation.Quaternion(), Alpha).Rotator());
        }
        if (BedPhaseSeconds >= GetUpSeconds)
        {
            SetBedPhase(EBedPhase::None);
            bUseControllerRotationYaw = true;
            GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        }
        break;
    }
    default: break;
    }
}

void ASHPlayerCharacter::RollDailyRain()
{
    RainStartHour = -1.0f;
    RainEndHour = -1.0f;
    const float Earliest = TimeOfDay + 0.75f;
    constexpr float Latest = 18.0f;
    if (Earliest > Latest || FMath::FRand() >= DailyRainChance) { return; }

    RainStartHour = FMath::FRandRange(Earliest, Latest);
    RainEndHour = RainStartHour + FMath::FRandRange(2.0f, 4.0f);
}

void ASHPlayerCharacter::UpdateRainSchedule()
{
    if ((bStoryInputBlocked && !bCabinStay) || bEnvironmentPreview) { return; }

    const bool bShouldRain = RainStartHour >= 0.0f && TimeOfDay >= RainStartHour && TimeOfDay < RainEndHour;
    const ESHWeather Target = bShouldRain ? ESHWeather::Rain : ESHWeather::Clear;
    if (CurrentWeather != Target) { SelectWeather(Target); }
}

void ASHPlayerCharacter::SelectWeather(ESHWeather Requested)
{
    CurrentWeather = Requested;
    ApplyWeatherEffects();

    float AmbienceVolume = 0.13f;
    switch (CurrentWeather)
    {
    case ESHWeather::Clear:
        break;
    case ESHWeather::Rain:
        AmbienceVolume = 0.29f;
        break;
    case ESHWeather::Storm:
        AmbienceVolume = 0.34f;
        ThunderCountdown = 4.0f;
        break;
    case ESHWeather::Wind:
        AmbienceVolume = 0.10f;
        break;
    case ESHWeather::Snow:
        AmbienceVolume = 0.18f;
        break;
    }
    WeatherAmbience->Stop();
    WeatherAmbience->SetSound(CurrentWeather == ESHWeather::Clear
        ? OceanAmbienceSound.Get() : WeatherAmbienceSounds.FindRef(CurrentWeather).Get());
    WeatherAmbienceVolume = AmbienceVolume;
    const bool bRaining = CurrentWeather == ESHWeather::Rain || CurrentWeather == ESHWeather::Storm;
    WeatherAmbience->SetVolumeMultiplier(bRaining ? 0.0f : WeatherAmbienceVolume);
    if (WeatherAmbience->Sound) { WeatherAmbience->FadeIn(0.8f); }
    WeatherWind->Stop();
    const bool bHasWind = CurrentWeather == ESHWeather::Storm || CurrentWeather == ESHWeather::Wind;
    WeatherWind->SetSound(bHasWind ? EnvironmentalWindSound.Get() : nullptr);
    WeatherWind->SetVolumeMultiplier(CurrentWeather == ESHWeather::Storm ? 0.06f : 0.04f);
    if (WeatherWind->Sound) { WeatherWind->FadeIn(0.8f); }
}

void ASHPlayerCharacter::ApplyWeatherEffects()
{
    const auto SetEffects = [this](const TArray<TWeakObjectPtr<AActor>>& Effects, bool bEnabled)
    {
        for (const TWeakObjectPtr<AActor>& WeakActor : Effects)
        {
            AActor* Actor = WeakActor.Get();
            if (!IsValid(Actor)) { continue; }
            Actor->SetActorHiddenInGame(!bEnabled);
            const bool bRain = Actor->ActorHasTag(TEXT("SHWeatherRain"));
            const bool bSnow = Actor->ActorHasTag(TEXT("SHWeatherSnow"));
            TInlineComponentArray<UNiagaraComponent*> Components(Actor);
            for (UNiagaraComponent* Niagara : Components)
            {
                if (!bEnabled)
                {
                    Niagara->DeactivateImmediate();
                    continue;
                }
                if (bRain || bSnow)
                {
                    const FPrecipitationVolume& Volume = GetPrecipitationVolume(bSnow, Niagara->ComponentHasTag(WidePrecipitationTag));
                    Niagara->SetVariableFloat(bSnow ? SnowCountParameter : RainCountParameter, 0.0f);
                    Niagara->SetVariableVec3(bSnow ? SnowAreaParameter : RainAreaParameter, Volume.Size);
                }
                if (!Niagara->IsActive())
                {
                    Niagara->Activate(true);
                }
            }
        }
    };
    SetEffects(RainEffects, CurrentWeather == ESHWeather::Rain || CurrentWeather == ESHWeather::Storm);
    SetEffects(WindEffects, CurrentWeather == ESHWeather::Wind || CurrentWeather == ESHWeather::Storm);
    SetEffects(SnowEffects, CurrentWeather == ESHWeather::Snow);
}

void ASHPlayerCharacter::UpdatePrecipitation(const TArray<TWeakObjectPtr<AActor>>& Effects, bool bSnow, bool bStorm, float Gust, float Amount)
{
    const FVector Feet = GetActorLocation() - FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    const double DriftY = bSnow ? -270.0 : -110.0;
    for (const TWeakObjectPtr<AActor>& Effect : Effects)
    {
        AActor* Actor = Effect.Get();
        if (!Actor)
        {
            continue;
        }

        const FPrecipitationVolume& Near = GetPrecipitationVolume(bSnow, false);
        Actor->SetActorLocation(GetPrecipitationCenter(Feet, Near.Size, Near.CenterHeight, DriftY));
        TInlineComponentArray<UNiagaraComponent*> Components(Actor);
        for (UNiagaraComponent* Niagara : Components)
        {
            const bool bWide = Niagara->ComponentHasTag(WidePrecipitationTag);
            const FPrecipitationVolume& Volume = GetPrecipitationVolume(bSnow, bWide);
            Niagara->SetVariableFloat(bSnow ? SnowCountParameter : RainCountParameter, Amount * (bStorm ? Volume.StormSpawnRate : Volume.SpawnRate));
            if (bWide)
            {
                Niagara->SetWorldLocation(GetPrecipitationCenter(Feet, Volume.Size, Volume.CenterHeight, DriftY));
            }
            if (bSnow)
            {
                Niagara->SetVariableVec3(SnowVelocityMinParameter, FVector(-18.0, 55.0 + 100.0 * Gust, -175.0));
                Niagara->SetVariableVec3(SnowVelocityMaxParameter, FVector(18.0, 145.0 + 135.0 * Gust, -83.0));
            }
            else
            {
                Niagara->SetVariableVec3(RainVelocityParameter, FVector(28.0, bStorm ? 190.0 + 210.0 * Gust : 72.0 + 105.0 * Gust,
                    bStorm ? -750.0 : -640.0));
            }
        }
    }
}

void ASHPlayerCharacter::UpdateWeather(float DeltaSeconds)
{
    const bool bStorm = CurrentWeather == ESHWeather::Storm;
    const bool bRain = CurrentWeather == ESHWeather::Rain || bStorm;
    const bool bSnow = CurrentWeather == ESHWeather::Snow;
    const float LightingAlpha = 1.0f - FMath::Exp(-DeltaSeconds * 0.62f);
    WeatherLighting.BlendTowards(GetWeatherLighting(CurrentWeather), LightingAlpha);
    const float Precipitation = FMath::SmoothStep(0.30f, 0.69f, WeatherLighting.CloudCoverage);
    if (bRain)
    {
        WeatherAmbience->SetVolumeMultiplier(WeatherAmbienceVolume * Precipitation);
    }

    // Spawn above eye level, with the inner edge of the spawn box past the porch.
    const FVector PlayerPos = GetActorLocation();
    FVector EmitterPos = PlayerPos - FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    if (FMath::Abs(PlayerPos.Y) < 850.0 && FMath::Abs(PlayerPos.X) < CabinWeatherOffset)
    {
        EmitterPos.X = PlayerPos.X < -650.0 ? -CabinWeatherOffset : CabinWeatherOffset;
    }

    const float WorldSeconds = GetWorld()->GetTimeSeconds();
    const float Gust = 0.5f + 0.5f * FMath::PerlinNoise1D(WorldSeconds * 0.8f);
    if (bRain)
    {
        UpdatePrecipitation(RainEffects, false, bStorm, Gust, Precipitation);
    }
    if (bSnow)
    {
        UpdatePrecipitation(SnowEffects, true, false, Gust, Precipitation);
    }
    for (const TWeakObjectPtr<AActor>& Effect : WindEffects)
    {
        if (AActor* Actor = Effect.Get(); Actor && !Actor->IsHidden())
        {
            Actor->SetActorLocation(EmitterPos);
        }
    }

    if (CloudMaterial)
    {
        const float Coverage = WeatherLighting.CloudCoverage;
        CloudMaterial->SetScalarParameterValue(CloudCoverageParameter,
            FMath::Clamp(Coverage + ActiveSky->CloudOffset * (1.0f - Coverage), 0.0f, 1.0f));
        CloudMaterial->SetVectorParameterValue(CloudColorParameter, WeatherLighting.CloudColor * ActiveSky->LightTint);
    }
    if (UVolumetricCloudComponent* Cloud = WeatherCloud.Get())
    {
        Cloud->SetLayerBottomAltitude(WeatherLighting.CloudBaseKm);
        Cloud->SetLayerHeight(WeatherLighting.CloudDepthKm);
    }
    const bool bWind = CurrentWeather == ESHWeather::Wind;
    const float WeatherSwell = (bStorm ? 2.25f : bWind ? 1.75f : bRain ? 1.43f : 1.0f)
        + (bStorm || bWind ? 0.30f * Gust : 0.0f);
    // Slow, independent changes give the wave groups uneven lulls and gusts.
    const float StrengthVariation = FMath::PerlinNoise1D(LakeVariationPhase + WorldSeconds * 0.092f);
    const float WindShift = FMath::PerlinNoise1D(LakeVariationPhase + 81.7f + WorldSeconds * 0.067f);
    const float TargetSwell = WeatherSwell * (1.0f + 0.13f * StrengthVariation);
    LakeSwell = FMath::FInterpTo(LakeSwell, TargetSwell, DeltaSeconds, 0.7f);
    for (UMaterialInstanceDynamic* Lake : LakeWeatherMaterials)
    {
        Lake->SetScalarParameterValue(LakeRainImpact, bRain ? Precipitation * (bStorm ? 1.0f : 0.72f) : 0.0f);
        Lake->SetScalarParameterValue(LakeSwellParameter, LakeSwell);
        Lake->SetScalarParameterValue(LakeWindShiftParameter, WindShift);
    }

    const float PreviousSnow = SnowCover;
    const float MeltRate = bRain ? 0.024f : 0.012f;
    SnowCover = FMath::FInterpConstantTo(SnowCover, bSnow ? 1.0f : 0.0f, DeltaSeconds, bSnow ? 0.061f * Precipitation : MeltRate);
    const float Meltwater = bSnow ? 0.0f : PreviousSnow * 0.65f;
    const float WetnessTarget = bRain ? 1.0f : Meltwater;
    const float WettingRate = bStorm ? 0.28f : 0.19f;
    Wetness = FMath::FInterpConstantTo(Wetness, WetnessTarget, DeltaSeconds, bRain ? WettingRate * Precipitation : 0.018f);
    if (PreviousSnow != SnowCover)
    {
        for (auto& Mat : SnowTreeMaterials)
        {
            Mat->SetScalarParameterValue(BranchSnow, SnowCover * 0.86f);
        }
    }
    if (DockMaterial)
    {
        DockMaterial->SetScalarParameterValue(SurfaceAmount, Wetness);
    }
    if (SurfaceWeatherMaterial)
    {
        SurfaceWeatherMaterial->SetScalarParameterValue(SurfaceAmount, SnowCover);
        SurfaceWeatherMaterial->SetScalarParameterValue(SurfaceWetness, Wetness);
    }

    if (bStorm)
    {
        ThunderCountdown -= DeltaSeconds;
        if (ThunderCountdown <= 0.0f)
        {
            ThunderCountdown = FMath::FRandRange(13.0f, 24.0f);
            LightningFlashTime = 0.12f;
            if (ThunderSound)
            {
                UGameplayStatics::PlaySound2D(this, ThunderSound, 0.12f);
            }
        }
    }
    const float Lightning = bStorm ? FMath::Clamp(LightningFlashTime / 0.12f, 0.0f, 1.0f) : 0.0f;
    LightningFlashTime = bStorm ? FMath::Max(0.0f, LightningFlashTime - DeltaSeconds) : 0.0f;
    UpdateSkyLighting(DeltaSeconds, Lightning);
    UpdateWildlifeAmbience(DeltaSeconds);
    if (WeatherAmbience->Sound && !WeatherAmbience->IsPlaying()) { WeatherAmbience->Play(); }
    if (WeatherWind->Sound && !WeatherWind->IsPlaying()) { WeatherWind->Play(); }
}

void ASHPlayerCharacter::UpdateWildlifeAmbience(float DeltaSeconds)
{
    const bool bQuietWeather = CurrentWeather == ESHWeather::Clear;
    const bool bWind = CurrentWeather == ESHWeather::Wind;
    const float WildlifeWeatherGain = bQuietWeather ? 1.0f : (bWind ? 0.25f : 0.0f);

    const float SunriseBirds = FMath::SmoothStep(4.75f, 6.5f, TimeOfDay);
    const float MorningPeak = 1.0f - FMath::SmoothStep(7.0f, 11.0f, TimeOfDay) * 0.62f;
    const float SunsetBirds = 1.0f - FMath::SmoothStep(16.75f, 19.25f, TimeOfDay);
    const float NightInsects = FMath::SmoothStep(18.25f, 22.0f, TimeOfDay)
        + (1.0f - FMath::SmoothStep(4.25f, 6.0f, TimeOfDay));
    const float Blend = 1.0f - FMath::Exp(-1.8f * DeltaSeconds);
    const auto MixLoop = [Blend](UAudioComponent& Audio, float TargetVolume)
    {
        constexpr float AudibleVolume = 0.001f;
        const float Volume = FMath::Lerp(Audio.VolumeMultiplier, TargetVolume, Blend);
        if (Volume < AudibleVolume && TargetVolume < AudibleVolume)
        {
            if (Audio.IsPlaying()) { Audio.Stop(); }
            if (Audio.VolumeMultiplier != 0.0f) { Audio.SetVolumeMultiplier(0.0f); }
            return;
        }
        Audio.SetVolumeMultiplier(Volume);
        if (Volume >= AudibleVolume && Audio.Sound && !Audio.IsPlaying()) { Audio.Play(); }
    };
    MixLoop(*BirdAmbience, 0.23f * WildlifeWeatherGain * SunriseBirds * MorningPeak * SunsetBirds);
    MixLoop(*InsectAmbience, 0.16f * WildlifeWeatherGain * NightInsects);
}

void ASHPlayerCharacter::ApplyCabinSky(bool bUseDefault)
{
    ActiveSky = HousingSave && !bUseDefault ? SHCabinSky::Find(HousingSave->SkyTheme) : nullptr;
    if (!ActiveSky) { ActiveSky = &SHCabinSky::Themes[0]; }
    if (SkyDome.IsValid() && LakeSkyMaterial)
    {
        const bool bStarChart = ActiveSky->Id == TEXT("Indigo") && StarChartMaterial;
        if (bStarChart && !StarChartInstance) { StarChartInstance = UMaterialInstanceDynamic::Create(StarChartMaterial, this); }
        NightSkyMaterial = bStarChart ? StarChartInstance : LakeSkyMaterial;
        SkyDome->SetMaterial(0, NightSkyMaterial);
    }
    if (USkyAtmosphereComponent* Atmosphere = CabinAtmosphere.Get())
    {
        if (Atmosphere->Mobility != EComponentMobility::Movable) { Atmosphere->SetMobility(EComponentMobility::Movable); }
        Atmosphere->SetSkyLuminanceFactor(OriginalSkyTint * ActiveSky->SkyTint);
        Atmosphere->SetMieScatteringScale(OriginalMieScale * ActiveSky->Haze);
    }
}

void ASHPlayerCharacter::UpdateSkyLighting(float DeltaSeconds, float Lightning)
{
    if (!IsSleeping() && (!bStoryInputBlocked || bCabinStay) && !bEnvironmentPreview)
    {
        const float CycleMinutes = bCabinStay ? CabinStayDayMinutes : DayLengthMinutes;
        AdvanceClock(static_cast<double>(DeltaSeconds) * GetTimeScale() * HoursPerDay
            / (60.0 * FMath::Max(1.0f, CycleMinutes)));
        if (bCabinStay)
        {
            StarHoursSinceStartDate = LocalHoursSinceStartDate;
        }
        else if (TimeOfDay < HoursPerDay - 0.5 / 60.0)
        {
            // Real-time stellar drift keeps subpixel stars sharp during the story's accelerated days.
            StarHoursSinceStartDate += DeltaSeconds / 3600.0;
        }
    }
    const FCelestialDirections Sky = GetCelestialDirections(StartDate, LocalHoursSinceStartDate);
    const double SkyYawOffset = bPreviewLegacyHeading ? 0.0 : CabinSkyYawOffset;
    const FVector SunDirection = Sky.Sun.RotateAngleAxis(SkyYawOffset, FVector::UpVector);
    const FVector MoonDirection = Sky.Moon.RotateAngleAxis(SkyYawOffset, FVector::UpVector);
    const float SunAltitude = static_cast<float>(FMath::RadiansToDegrees(FMath::Asin(SunDirection.Z)));
    const float LowSunTransmission = FMath::Lerp(0.52f, 1.0f, FMath::SmoothStep(4.0f, 24.0f, SunAltitude));
    const float SunVisibility = FMath::SmoothStep(0.27f, 29.0f, SunAltitude) * LowSunTransmission;
    const float SolarHighlight = FMath::SmoothStep(0.27f, 11.0f, SunAltitude);
    const float SolarColorBlend = FMath::SmoothStep(-0.27f, 24.0f, SunAltitude);
    const float Daylight = FMath::SmoothStep(-12.0f, 14.0f, SunAltitude);
    const float Night = 1.0f - FMath::SmoothStep(-18.0f, -6.0f, SunAltitude);
    const float LampGain = 1.0f - FMath::SmoothStep(-1.18f, -0.48f, SunAltitude);
    const float Overcast = FMath::SmoothStep(-0.05f, 0.75f, WeatherLighting.CloudCoverage);
    if (CloudMaterial)
    {
        const float ClearLowSun = FMath::SmoothStep(-3.0f, 1.0f, SunAltitude)
            * (1.0f - FMath::SmoothStep(4.0f, 10.0f, SunAltitude)) * (1.0f - Overcast);
        const float CloudDensityGain = (1.0f - 0.77f * ClearLowSun) * (bEndingSunset ? 0.68f : 1.0f);
        CloudMaterial->SetScalarParameterValue(CloudDensityParameter, WeatherLighting.CloudDensity * CloudDensityGain);
    }
    const float MoonVisibility = FMath::Lerp(1.0f, 0.18f, FMath::SmoothStep(-11.0f, 4.0f, SunAltitude));
    const float MoonCloudTransmission = 1.0f - FMath::SmoothStep(0.12f, 0.70f, WeatherLighting.CloudCoverage);

    if (WeatherSun.IsValid())
    {
        UDirectionalLightComponent* Light = CastChecked<UDirectionalLightComponent>(WeatherSun->GetLightComponent());
        WeatherSun->SetActorRotation((-SunDirection).Rotation());
        Light->SetIntensity(WeatherLighting.SunIntensity * SunVisibility);
        const FLinearColor SunColor = FMath::Lerp(FLinearColor(1.0f, 0.66f, 0.42f), FLinearColor::White, SolarColorBlend);
        Light->SetLightColor(ClearSunColor * WeatherLighting.SunTint * SunColor * ActiveSky->LightTint);
        Light->SetLightSourceSoftAngle(10.0f * Overcast);
        Light->SetSpecularScale(SolarHighlight * FMath::Square(1.0f - Overcast));
    }
    if (WeatherLightning.IsValid())
    {
        WeatherLightning->GetLightComponent()->SetIntensity(FMath::Lerp(19.0f, 95.0f, Daylight) * Lightning);
    }
    if (WeatherSky.IsValid())
    {
        USkyLightComponent* Light = WeatherSky->GetLightComponent();
        const float NightFill = FMath::Lerp(0.72f, 0.52f, Overcast);
        Light->SetIntensity(WeatherLighting.SkyIntensity * FMath::Lerp(NightFill, 1.0f, Daylight));
    }
    if (ASpotLight* Lamp = PorchLampLight.Get())
    {
        ULightComponent* Light = Lamp->GetLightComponent();
        Light->SetIntensity(PorchLampIntensity * LampGain);
        Light->SetVisibility(LampGain > 0.0f);
    }
    if (PorchLampLens)
    {
        PorchLampLens->SetVectorParameterValue(PorchLampEmissiveParameter, FLinearColor(1.0f, 0.82f, 0.58f) * LampGain);
    }
    if (WeatherFog.IsValid())
    {
        UExponentialHeightFogComponent* Fog = WeatherFog->GetComponent();
        Fog->SetFogDensity(WeatherLighting.FogDensity * ActiveSky->FogMultiplier);
        Fog->SetStartDistance(WeatherLighting.FogStart / ActiveSky->FogMultiplier);
        const FLinearColor NightHaze(0.012f, 0.018f, 0.028f, 0.0f);
        Fog->SetFogInscatteringColor(ClearFogColor + WeatherLighting.FogTint * FMath::Lerp(0.11f, 1.0f, Daylight) + NightHaze * (1.0f - Daylight));
    }
    const FVector3f SolarDirection(SunDirection);
    const FLinearColor SolarDirectionParameter(SolarDirection.X, SolarDirection.Y, SolarDirection.Z);
    const float ReflectionGain = FMath::SmoothStep(-0.15f, 2.5f, SunAltitude)
        * FMath::Square(1.0f - Overcast);
    for (UMaterialInstanceDynamic* Lake : LakeWeatherMaterials)
    {
        Lake->SetVectorParameterValue(LakeSunDirectionParameter, SolarDirectionParameter);
        Lake->SetScalarParameterValue(LakeSunReflectionGainParameter, ReflectionGain);
    }
    if (NightSkyMaterial)
    {
        const float Twilight = FMath::SmoothStep(-18.0f, -4.0f, SunAltitude) * (1.0f - FMath::SmoothStep(1.0f, 11.0f, SunAltitude));
        const double StarRotationOffset = (StarHoursSinceStartDate - LocalHoursSinceStartDate) * SiderealRate / HoursPerDay;
        NightSkyMaterial->SetScalarParameterValue(CelestialRotationParameter,
            static_cast<float>(FMath::Fmod(Sky.SiderealTurns + StarRotationOffset, 1.0)));
        NightSkyMaterial->SetScalarParameterValue(StarVisibilityParameter, Night * FMath::Lerp(1.0f, 0.015f, Overcast) * ActiveSky->StarGain);
        NightSkyMaterial->SetScalarParameterValue(NightSkyWeightParameter, 1.0f - Daylight);
        NightSkyMaterial->SetScalarParameterValue(TwilightWeightParameter, Twilight * (1.0f - 0.85f * Overcast));
        NightSkyMaterial->SetScalarParameterValue(SunDiskVisibilityParameter, 1.0f - Overcast);
        NightSkyMaterial->SetVectorParameterValue(TwilightSunDirectionParameter, SolarDirectionParameter);
        NightSkyMaterial->SetScalarParameterValue(MoonVisibilityParameter, MoonVisibility * MoonCloudTransmission);
        const FVector3f LunarDirection(MoonDirection);
        NightSkyMaterial->SetVectorParameterValue(MoonDirectionParameter, FLinearColor(LunarDirection.X, LunarDirection.Y, LunarDirection.Z));
    }
}

bool ASHPlayerCharacter::CanWalk() const
{
    return !bStoryInputBlocked && IsOnFoot();
}

bool ASHPlayerCharacter::IsOnFoot() const
{
    return !IsSleeping() && !IsSeated() && !IsChangingSeatPose();
}

bool ASHPlayerCharacter::IsSeated() const
{
    return IsValid(CurrentSeat);
}

void ASHPlayerCharacter::MoveForward(float Value)
{
    if (CanWalk() && HousingDragAxis == INDEX_NONE)
    {
        AddMovementInput(GetActorForwardVector(), Value);
    }
}

void ASHPlayerCharacter::MoveRight(float Value)
{
    if (CanWalk() && HousingDragAxis == INDEX_NONE)
    {
        AddMovementInput(GetActorRightVector(), Value);
    }
}

void ASHPlayerCharacter::Turn(float Value)
{
    if (!IsSleeping() && SeatMotion != ESeatMotion::SitDown && !bStoryInputBlocked && !bHousingPrecise) { AddControllerYawInput(Value); }
}

void ASHPlayerCharacter::LookUp(float Value)
{
    if (!IsSleeping() && SeatMotion != ESeatMotion::SitDown && !bStoryInputBlocked && !bHousingPrecise) { AddControllerPitchInput(Value); }
}

void ASHPlayerCharacter::Zoom(float Value)
{
    if (!IsSleeping() && !bStoryInputBlocked && !bHousingOpen)
    {
        TargetFOV = FMath::Clamp(TargetFOV - Value * 3.0f, 60.0f, 90.0f);
    }
}

bool ASHPlayerCharacter::TraceInteraction(FHitResult& Hit) const
{
    const FVector Start = ViewCamera->GetComponentLocation();
    const FVector End = Start + ViewCamera->GetForwardVector() * InteractionRange;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SHInteraction), false, this);
    return GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Query);
}

bool ASHPlayerCharacter::IsLookingAtBed() const
{
    FHitResult Hit;
    return CanWalk() && TraceInteraction(Hit) &&
        IsValid(Hit.GetActor()) && !Hit.GetActor()->IsHidden() && Hit.GetActor()->ActorHasTag(SleepBedTag);
}

TPair<ASHPlayerCharacter::EFurnitureAction, AActor*> ASHPlayerCharacter::FindFurnitureInteraction() const
{
    FHitResult Hit;
    AActor* Target = TraceInteraction(Hit) ? Hit.GetActor() : nullptr;
    if (!IsValid(Target) || Target->IsHidden()) { return {EFurnitureAction::None, nullptr}; }

    if (ASHHousingItem* Item = Cast<ASHHousingItem>(Target))
    {
        if (ASHCabinStove* Stove = Item->GetStove()) { return {EFurnitureAction::Stove, Stove}; }
        if (Item->HasLamp()) { return {EFurnitureAction::Lamp, Item}; }
        if (ASHSeat* Seat = Item->GetSeat(); Seat && !Seat->IsHidden()) { return {EFurnitureAction::Sit, Seat}; }
    }
    if (Target->ActorHasTag(SleepBedTag)) { return {EFurnitureAction::Sleep, Target}; }
    if (Target->IsA<ASHSeat>()) { return {EFurnitureAction::Sit, Target}; }
    if (Target->ActorHasTag(TEXT("SHInteractDoor"))) { return {EFurnitureAction::Door, Target}; }
    if (Target->ActorHasTag(TEXT("SHDoorHandle")))
    {
        AActor* Door = Target->GetAttachParentActor();
        if (IsValid(Door) && !Door->IsHidden() && Door->ActorHasTag(TEXT("SHInteractDoor")))
        {
            return {EFurnitureAction::Door, Door};
        }
    }
    if (Target->ActorHasTag(TEXT("SHWallSwitch"))) { return {EFurnitureAction::WallSwitch, Target}; }
    for (const TWeakObjectPtr<AActor>& Candidate : WallSwitches)
    {
        if (AActor* Switch = Candidate.Get(); Switch && !Switch->IsHidden() &&
            FVector::DistSquared(Hit.ImpactPoint, Switch->GetActorLocation()) < FMath::Square(12.0f))
        {
            return {EFurnitureAction::WallSwitch, Switch};
        }
    }
    return {EFurnitureAction::None, nullptr};
}

FText ASHPlayerCharacter::GetFurnitureInteractionPrompt() const
{
    if (bHousingOpen || bStoryInputBlocked || IsSleeping() || IsChangingSeatPose()) { return FText::GetEmpty(); }
    if (IsSeated()) { return SHLanguage::Text(TEXT("F  일어서기")); }

    const auto [Action, Target] = FindFurnitureInteraction();
    switch (Action)
    {
    case EFurnitureAction::Sit:
        return SHLanguage::Text(TEXT("F  앉기"));
    case EFurnitureAction::Sleep:
        return CanSleep() ? SHLanguage::Text(TEXT("F  잠들기")) : FText::GetEmpty();
    case EFurnitureAction::Lamp:
        return CastChecked<ASHHousingItem>(Target)->IsLampOn()
            ? SHLanguage::Text(TEXT("F  조명 끄기")) : SHLanguage::Text(TEXT("F  조명 켜기"));
    case EFurnitureAction::Stove:
        return CastChecked<ASHCabinStove>(Target)->IsLit()
            ? SHLanguage::Text(TEXT("F  난로 끄기")) : SHLanguage::Text(TEXT("F  난로에 불 지피기"));
    case EFurnitureAction::WallSwitch:
        return SHLanguage::Text(TEXT("F  실내 조명 전환"));
    case EFurnitureAction::Door:
        return SHLanguage::Text(TEXT("F  문 열기 / 닫기"));
    default:
        return FText::GetEmpty();
    }
}

void ASHPlayerCharacter::Interact()
{
    if (bHousingOpen) { return; }
    if (bInteractHeld) { return; }
    bInteractHeld = true;
    if (IsSleeping() || bStoryInputBlocked || IsChangingSeatPose())
    {
        return;
    }
    if (IsSeated())
    {
        Stand();
        return;
    }

    const APlayerController* PC = Cast<APlayerController>(GetController());
    ASHWeatherHUD* HUD = PC ? PC->GetHUD<ASHWeatherHUD>() : nullptr;
    if (HUD && (HUD->TryFinishStory() || HUD->TryInspectStory())) { return; }

    const auto [Action, Target] = FindFurnitureInteraction();
    switch (Action)
    {
    case EFurnitureAction::Sit:
        Sit(CastChecked<ASHSeat>(Target));
        break;
    case EFurnitureAction::Sleep:
        StartSleep();
        break;
    case EFurnitureAction::Lamp:
        CastChecked<ASHHousingItem>(Target)->ToggleLamp();
        break;
    case EFurnitureAction::Stove:
        CastChecked<ASHCabinStove>(Target)->ToggleFire();
        break;
    case EFurnitureAction::WallSwitch:
        for (TActorIterator<APointLight> Lamp(GetWorld()); Lamp; ++Lamp)
        {
            if (Lamp->ActorHasTag(TEXT("SHSwitchedLamp")))
            {
                ULightComponent* Light = Lamp->GetLightComponent();
                Light->SetVisibility(!Light->IsVisible());
            }
        }
        break;
    case EFurnitureAction::Door:
        ToggleDoor(Target);
        break;
    default:
        break;
    }
}

void ASHPlayerCharacter::ReleaseInteract()
{
    bInteractHeld = false;
}

void ASHPlayerCharacter::ToggleDoor(AActor* Door)
{
    for (FDoorState& State : Doors)
    {
        if (State.Actor.Get() == Door)
        {
            State.bOpen = !State.bOpen;
            return;
        }
    }
    FDoorState& State = Doors.AddDefaulted_GetRef();
    State.Actor = Door;
    State.ClosedLocation = Door->GetActorLocation();
    State.ClosedRotation = Door->GetActorRotation();
    State.bSliding = Door->ActorHasTag(TEXT("SHSlidingDoor"));
    if (State.bSliding)
    {
        FVector BoundsOrigin;
        FVector BoundsExtent;
        Door->GetActorBounds(false, BoundsOrigin, BoundsExtent);
        State.SlideDistance = FMath::Max(105.0f, BoundsExtent.Y * 2.0f + 2.0f);
    }
    else
    {
        FVector BoundsOrigin;
        FVector BoundsExtent;
        Door->GetActorBounds(false, BoundsOrigin, BoundsExtent);
        const FVector Right = Door->GetActorRightVector();
        const float HalfWidth = FVector::DotProduct(BoundsExtent, Right.GetAbs());
        State.HingeOffset = Right * HalfWidth;
    }
    State.bOpen = true;
}

void ASHPlayerCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    EarnRestPoints(DeltaSeconds);
    if (bHousingOpen) { TickHousing(DeltaSeconds); }
    UpdateSleep(DeltaSeconds);
    UpdateRainSchedule();
    UpdateWeather(DeltaSeconds);
    for (FDoorState& State : Doors)
    {
        AActor* Door = State.Actor.Get();
        if (!IsValid(Door))
        {
            continue;
        }
        State.Alpha = FMath::FInterpConstantTo(State.Alpha, State.bOpen ? 1.0f : 0.0f, DeltaSeconds, 1.8f);
        const float SmoothAlpha = FMath::SmoothStep(0.0f, 1.0f, State.Alpha);
        if (State.bSliding)
        {
            const float Direction = Door->ActorHasTag(TEXT("SHSlideNegative")) ? -1.0f : 1.0f;
            Door->SetActorLocation(State.ClosedLocation + FVector(0, Direction * State.SlideDistance * SmoothAlpha, 0), false);
        }
        else
        {
            const float SwingDirection = Door->ActorHasTag(TEXT("SHOpenReverse")) ? -1.0f : 1.0f;
            const FRotator OpenRotation = State.ClosedRotation + FRotator(0, SwingDirection * 85.0f * SmoothAlpha, 0);
            const FQuat DeltaRotation = OpenRotation.Quaternion() * State.ClosedRotation.Quaternion().Inverse();
            const FVector OpenLocation = State.ClosedLocation + State.HingeOffset - DeltaRotation.RotateVector(State.HingeOffset);
            Door->SetActorLocationAndRotation(OpenLocation, OpenRotation, true);
        }
    }
    TickSeatMotion(DeltaSeconds);
    ViewCamera->SetFieldOfView(FMath::FInterpTo(ViewCamera->FieldOfView, TargetFOV, DeltaSeconds, 8.0f));
    UpdateCharacterBody(DeltaSeconds);
}
