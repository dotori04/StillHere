#pragma once

#include "CoreMinimal.h"
#include "SHGameAudioSettings.h"
#include "Scalability.h"
#include "Widgets/SCompoundWidget.h"

class SWidgetSwitcher;
class UGameUserSettings;

class SSHSettingsPanel : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SSHSettingsPanel) {}
        SLATE_EVENT(FSimpleDelegate, OnClosed)
        SLATE_EVENT(FSimpleDelegate, OnQuit)
        SLATE_EVENT(FSimpleDelegate, OnTitle)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args, UWorld* World);
    static void ApplySupportedFrameLimit();
    static TSharedRef<SWidget> MakeLanguagePicker();
    void CancelVideoPreview();

    virtual bool SupportsKeyboardFocus() const override { return true; }
    virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
    TSharedRef<SWidget> MakeDisplayPage();
    TSharedRef<SWidget> MakeQualityPage();
    TSharedRef<SWidget> MakeAudioPage();
    TSharedRef<SWidget> MakeNoticesPage();
    TSharedRef<SWidget> MakeResolutionPicker(EWindowMode::Type ForMode, FIntPoint& Selected);
    TSharedRef<SWidget> MakeVolumeSlider(const FText& Label, float& Volume);
    FReply SelectPage(int32 Index);
    FReply ToggleNotices();
    FReply Apply();
    FReply ConfirmVideoPreview();
    FReply RequestQuit();
    FReply ReturnToTitle();
    FReply CancelConfirmation();
    FReply AcceptConfirmation();
    FReply Close();
    EActiveTimerReturnType CheckVideoPreview(double CurrentTime, float DeltaTime);

    TWeakObjectPtr<UGameUserSettings> Settings;
    TWeakObjectPtr<USHGameAudioSettings> Audio;
    FSimpleDelegate OnClosed;
    FSimpleDelegate OnQuit;
    FSimpleDelegate OnTitle;
    TSharedPtr<SWidgetSwitcher> Pages;
    FSHVolumes Volumes;
    Scalability::FQualityLevels Quality;
    FIntPoint WindowedResolution;
    FIntPoint FullscreenResolution;
    FIntPoint DesktopResolution;
    FIntPoint PreviousResolution;
    FIntPoint PreviousSettingsResolution;
    EWindowMode::Type WindowMode = EWindowMode::Windowed;
    EWindowMode::Type PreviousMode = EWindowMode::Windowed;
    EWindowMode::Type PreviousSettingsMode = EWindowMode::Windowed;
    int32 FrameChoice = 0;
    int32 PreviousPage = 0;
    bool bVSync = false;
    bool bCanChangeWindow = false;
    bool bConfirmQuit = false;
    double ConfirmDeadline = 0.0;
};
