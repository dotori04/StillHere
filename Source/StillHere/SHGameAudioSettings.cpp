#include "SHGameAudioSettings.h"

#include "AudioDevice.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/ConfigCacheIni.h"
#include "Sound/AudioSettings.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr TCHAR AudioSection[] = TEXT("StillHere.Audio");
}

USHGameAudioSettings::USHGameAudioSettings()
{
    static ConstructorHelpers::FObjectFinder<USoundClass> Music(TEXT("/Engine/EngineSounds/Music.Music"));
    static ConstructorHelpers::FObjectFinder<USoundClass> Effects(TEXT("/Engine/EngineSounds/SFX.SFX"));
    MusicClass = Music.Object;
    EffectsClass = Effects.Object;
}

USHGameAudioSettings* USHGameAudioSettings::Get(const UWorld* World)
{
    const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
    return GameInstance ? GameInstance->GetSubsystem<USHGameAudioSettings>() : nullptr;
}

void USHGameAudioSettings::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    GConfig->GetFloat(AudioSection, TEXT("Master"), SavedVolumes.Master, GGameUserSettingsIni);
    GConfig->GetFloat(AudioSection, TEXT("Music"), SavedVolumes.Music, GGameUserSettingsIni);
    GConfig->GetFloat(AudioSection, TEXT("Effects"), SavedVolumes.Effects, GGameUserSettingsIni);
    SavedVolumes.Master = FMath::Clamp(SavedVolumes.Master, 0.0f, 1.0f);
    SavedVolumes.Music = FMath::Clamp(SavedVolumes.Music, 0.0f, 1.0f);
    SavedVolumes.Effects = FMath::Clamp(SavedVolumes.Effects, 0.0f, 1.0f);
    VolumeMix = NewObject<USoundMix>(this);
}

void USHGameAudioSettings::Apply(const FSHVolumes& Volumes)
{
    UWorld* World = GetWorld();
    if (!World || !VolumeMix) { return; }
    FAudioDeviceHandle Device = World->GetAudioDevice();
    if (!Device) { return; }

    Device->SetTransientPrimaryVolume(Volumes.Master);
    USoundClass* DefaultClass = GetDefault<UAudioSettings>()->GetDefaultSoundClass();
    // Unclassified project sounds (including weather and interface sounds) use the effects control.
    if (DefaultClass && DefaultClass != MusicClass && DefaultClass != EffectsClass)
    {
        Device->SetSoundMixClassOverride(VolumeMix, DefaultClass, Volumes.Effects, 1.0f, 0.05f, false);
    }
    if (EffectsClass)
    {
        Device->SetSoundMixClassOverride(VolumeMix, EffectsClass, Volumes.Effects, 1.0f, 0.05f, false);
    }
    if (MusicClass)
    {
        Device->SetSoundMixClassOverride(VolumeMix, MusicClass, Volumes.Music, 1.0f, 0.05f, false);
    }
    Device->SetBaseSoundMix(VolumeMix);
}

void USHGameAudioSettings::Save(const FSHVolumes& Volumes)
{
    SavedVolumes = Volumes;
    Apply(SavedVolumes);
    GConfig->SetFloat(AudioSection, TEXT("Master"), SavedVolumes.Master, GGameUserSettingsIni);
    GConfig->SetFloat(AudioSection, TEXT("Music"), SavedVolumes.Music, GGameUserSettingsIni);
    GConfig->SetFloat(AudioSection, TEXT("Effects"), SavedVolumes.Effects, GGameUserSettingsIni);
    GConfig->Flush(false, GGameUserSettingsIni);
}
