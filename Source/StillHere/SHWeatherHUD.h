#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SHWeatherHUD.generated.h"

class ASHPlayerCharacter;
class ACameraActor;
class SSHStoryPhone;
class SSHRewardToast;
class SSHStoryNarration;
class SSHSettingsPanel;
class SSHGameplayCards;
class SWidget;
class USoundBase;
class UTexture2D;
class UDataTable;
struct FSHStoryPhoneEntry;

UCLASS()
class STILLHERE_API ASHWeatherHUD : public AHUD
{
    GENERATED_BODY()

public:
    ASHWeatherHUD();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void DrawHUD() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    void NotifyFurnitureMemo(FName Product);
    void TogglePhone();
    void ToggleStoryPreview();
    void OpenSettings();
    void ToggleCabinHUD();
    bool TryFinishStory();
    bool TryInspectStory();
#if !UE_BUILD_SHIPPING
    void PreviewEnding();
#endif

    UFUNCTION(BlueprintCallable, Category="SH|Narration")
    void ShowNarration(const FText& Line, float Seconds = 2.0f);
    UFUNCTION(BlueprintPure, Category="SH|Narration")
    bool IsNarrationVisible() const { return NarrationRemaining > 0.0f; }
    UFUNCTION(BlueprintPure, Category="SH|Phone")
    bool IsPhoneOpen() const { return bPhoneOpen; }
    UFUNCTION(BlueprintPure, Category="SH|Cabin")
    bool IsCabinHUDHidden() const { return bHideCabinHUD; }

private:
    enum class EEndingShot : uint8 { Cabin, Sunset, Title };

    UPROPERTY()
    TArray<TObjectPtr<UTexture2D>> PhoneArt;
    UPROPERTY()
    TObjectPtr<USoundBase> PhoneChime;
    UPROPERTY()
    TObjectPtr<UDataTable> PhoneStory;
    UPROPERTY()
    TObjectPtr<ACameraActor> EndingCamera;

    TSharedPtr<SSHRewardToast> RewardToast;
    TSharedPtr<SSHStoryPhone> Phone;
    TSharedPtr<SSHStoryNarration> NarrationOverlay;
    TSharedPtr<SWidget> PhonePrompt;
    TSharedPtr<SSHGameplayCards> GameplayCards;
    TSharedPtr<SSHSettingsPanel> SettingsPanel;
    void CloseSettings();
    TWeakObjectPtr<AActor> FamilyPhotoPost;
    TWeakObjectPtr<AActor> FamilyDinnerTable;
    TWeakObjectPtr<AActor> CabinWindow;
    TWeakObjectPtr<AActor> ShoreWindow;
    TArray<FName> CabinScenes;
    TSet<FName> SeenScenes;
    TArray<FString> SceneLines;
    int32 NextSceneLine = 0;
    float DayElapsed = 0.0f;
    float EndingElapsed = 0.0f;
    EEndingShot EndingShot = EEndingShot::Cabin;
    int32 EndingCue = 0;
    float NarrationDuration = 0.0f;
    float NarrationRemaining = 0.0f;
    float AlertDelayRemaining = 0.0f;
    int32 ObservedDay = 0;
    int32 LastMemoDay = 0;
    int32 LastTiredDay = 0;
    int32 PendingAlertDay = 0;
    int32 LastPhoneAlertDay = 0;
    int32 LastOpenedPhoneDay = 0;
    uint64 LastPhoneToggleFrame = MAX_uint64;
    bool bDaughterAfterClosingShown = false;
    bool bOpenedPhone = false;
    bool bHideCabinHUD = false;
    bool bPhoneOpen = false;
    bool bStoryPreview = false;
    bool bEnding = false;
    bool bDockMemoryShown = false;
    bool bRoomMemoryShown = false;
    bool bDinnerMemoryShown = false;
    bool bReplyReflectionShown = false;
    TSet<FName> ShownThreadReactions;
    TArray<FName> PendingThreadReactions;

    ASHPlayerCharacter* GetStoryPlayer() const;
    void BeginPhoneAlert(int32 Day);
    const FSHStoryPhoneEntry* GetStoryEntry(FName RowName) const;
    void ShowStoryCaption(FName RowName, float Seconds = 1.65f);
    void UpdatePlaceMemories(ASHPlayerCharacter& Player);
    bool IsLookingAtMemoryLandmark(const ASHPlayerCharacter& Player, const AActor& Landmark) const;
    FName GetInspectableScene(const ASHPlayerCharacter& Player) const;
    void AdvanceSceneLine();
    void CreatePhonePrompt();
    bool CanOpenPhone(int32 Day) const;
    void UpdateNarration(float DeltaSeconds);
    void OpenPhone(ASHPlayerCharacter& Player);
    void ClosePhone();
    bool IsAtEndingWindow(const ASHPlayerCharacter& Player) const;
    void StartEnding(ASHPlayerCharacter& Player);
    void UpdateEnding(ASHPlayerCharacter& Player, float DeltaSeconds);
    void CutEndingCamera(const FVector& Location, const FVector& AimAt, float Fov);
    void DrawEnding();
};
