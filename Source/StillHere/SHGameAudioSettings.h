#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SHGameAudioSettings.generated.h"

class USoundClass;
class USoundMix;

struct FSHVolumes
{
    float Master = 1.0f;
    float Music = 1.0f;
    float Effects = 1.0f;
};

UCLASS()
class USHGameAudioSettings : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    USHGameAudioSettings();
    static USHGameAudioSettings* Get(const UWorld* World);
    const FSHVolumes& GetSavedVolumes() const { return SavedVolumes; }
    void Apply(const FSHVolumes& Volumes);
    void Save(const FSHVolumes& Volumes);

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

private:
    UPROPERTY()
    TObjectPtr<USoundMix> VolumeMix;
    UPROPERTY()
    TObjectPtr<USoundClass> MusicClass;
    UPROPERTY()
    TObjectPtr<USoundClass> EffectsClass;

    FSHVolumes SavedVolumes;
};
