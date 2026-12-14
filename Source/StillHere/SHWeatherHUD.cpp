#include "SHWeatherHUD.h"
#include "SHLanguage.h"
#include "SHGameplayCards.h"
#include "SHGlass.h"
#include "SHRewardToast.h"
#include "SHPlayerCharacter.h"
#include "SHStoryNarration.h"
#include "SHStoryPhone.h"
#include "SHStoryPhoneData.h"
#include "SHSettingsPanel.h"
#include "Engine/Canvas.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    constexpr float PhoneAlertDelay = 0.6f;
    constexpr float StandPromptHoldSeconds = 2.5f;
    constexpr float StandPromptFadeSeconds = 0.5f;
    const FName DaughterAlertRow(TEXT("DaughterAlert"));
    const FName MotherAlertRow(TEXT("MotherAlert"));
    const FName FirstDayWakeRow(TEXT("FirstDayWake"));
    const FName FourthDayWakeRow(TEXT("FourthDayWake"));
    const FName LastDayWakeRow(TEXT("LastDayWake"));
    const FName FamilyPhotoPostTag(TEXT("SHFamilyPhotoPost"));
    const FName FamilyDinnerTableTag(TEXT("SHFamilyDinnerTable"));
    const FName CabinWindowTag(TEXT("SHStoryCabinWindow"));
    const FName ShoreWindowTag(TEXT("SHStoryShoreWindow"));
    const FName SceneSection(TEXT("Scene"));
    const FName FamilyDockMemoryRow(TEXT("FamilyDockMemory"));
    const FName FamilyDinnerMemoryRow(TEXT("FamilyDinnerMemory"));
    const FName FifthDayWakeRow(TEXT("FifthDayWake"));
    const FName SixthDayWakeRow(TEXT("SixthDayWake"));
    const FName DaughterAfterClosingRow(TEXT("DaughterAfterClosing"));
    const FName ArrivalRoomMemoryRow(TEXT("ArrivalRoomMemory"));
    const FName ReplyReflectionRow(TEXT("ReplyReflection"));
    FName PhoneAlertRow(int32 Day)
    {
        return Day == 2 ? DaughterAlertRow : Day == 3 ? MotherAlertRow : NAME_None;
    }
}

void ASHWeatherHUD::BeginPlay()
{
    Super::BeginPlay();
    if (PlayerOwner && PlayerOwner->IsLocalController())
    {
        SSHSettingsPanel::ApplySupportedFrameLimit();
        if (USHGameAudioSettings* Audio = USHGameAudioSettings::Get(GetWorld())) { Audio->Apply(Audio->GetSavedVolumes()); }
    }
    if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
    {
        GameplayCards = SNew(SSHGameplayCards);
        Viewport->AddViewportWidgetContent(GameplayCards.ToSharedRef(), 80);
        RewardToast = SNew(SSHRewardToast);
        Viewport->AddViewportWidgetContent(RewardToast.ToSharedRef(), 120);
    }
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        if (It->ActorHasTag(FamilyPhotoPostTag)) { FamilyPhotoPost = *It; }
        if (It->ActorHasTag(FamilyDinnerTableTag)) { FamilyDinnerTable = *It; }
        if (It->ActorHasTag(CabinWindowTag)) { CabinWindow = *It; }
        if (It->ActorHasTag(ShoreWindowTag)) { ShoreWindow = *It; }
        if (FamilyPhotoPost.IsValid() && FamilyDinnerTable.IsValid() && CabinWindow.IsValid() &&
            ShoreWindow.IsValid()) { break; }
    }
    if (PhoneStory)
    {
        PhoneStory->ForeachRow<FSHStoryPhoneEntry>(TEXT("Cabin scenes"), [this](FName Name, const FSHStoryPhoneEntry& Row)
        {
            if (Row.Section == SceneSection) { CabinScenes.Add(Name); }
        });
    }
}

void ASHWeatherHUD::OpenSettings()
{
    ASHPlayerCharacter* Player = GetStoryPlayer();
    UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
    if (!Player || !PlayerOwner->IsLocalController() || !Viewport || SettingsPanel || bPhoneOpen || bEnding)
    {
        return;
    }

    SettingsPanel = SNew(SSHSettingsPanel, GetWorld())
        .OnClosed(FSimpleDelegate::CreateUObject(this, &ASHWeatherHUD::CloseSettings))
        .OnTitle(Player->IsCabinStay() ? FSimpleDelegate::CreateWeakLambda(this, [this]
        {
            UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/StillHere/Maps/SH_MainMenu")));
        }) : FSimpleDelegate())
        .OnQuit(FSimpleDelegate::CreateWeakLambda(this, [this]
        {
            UKismetSystemLibrary::QuitGame(this, PlayerOwner, EQuitPreference::Quit, false);
        }));
    Viewport->AddViewportWidgetContent(SettingsPanel.ToSharedRef(), 200);
    Player->SetStoryInputBlocked(true);
    PlayerOwner->SetShowMouseCursor(true);
    FInputModeUIOnly Input;
    Input.SetWidgetToFocus(SettingsPanel);
    PlayerOwner->SetInputMode(Input);
}

void ASHWeatherHUD::ToggleCabinHUD()
{
    if (const ASHPlayerCharacter* Player = GetStoryPlayer(); Player && Player->IsCabinStay())
    {
        bHideCabinHUD = !bHideCabinHUD;
    }
}

void ASHWeatherHUD::CloseSettings()
{
    if (!SettingsPanel) { return; }
    SettingsPanel->CancelVideoPreview();
    if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
    {
        Viewport->RemoveViewportWidgetContent(SettingsPanel.ToSharedRef());
    }
    SettingsPanel.Reset();
    if (ASHPlayerCharacter* Player = GetStoryPlayer()) { Player->SetStoryInputBlocked(false); }
    if (PlayerOwner)
    {
        PlayerOwner->SetShowMouseCursor(false);
        FInputModeGameOnly Input;
        Input.SetConsumeCaptureMouseDown(false);
        PlayerOwner->SetInputMode(Input);
    }
}

ASHWeatherHUD::ASHWeatherHUD()
{
    const TCHAR* Paths[] = {
        TEXT("/Game/StillHere/UI/Phone/Icons/T_SH_Messages.T_SH_Messages"),
        TEXT("/Game/StillHere/UI/Phone/Icons/T_SH_Gallery.T_SH_Gallery"),
        TEXT("/Game/StillHere/UI/Phone/Icons/T_SH_Notes.T_SH_Notes"),
    };
    static_assert(UE_ARRAY_COUNT(Paths) == SSHStoryPhone::ArtCount);
    for (const TCHAR* Path : Paths)
    {
        ConstructorHelpers::FObjectFinder<UTexture2D> Texture(Path);
        PhoneArt.Add(Texture.Object);
    }
    static ConstructorHelpers::FObjectFinder<USoundBase> Chime(
        TEXT("/Game/Fab/Electronics/Audio/chr_lightswitch/WAV_computerBeep.WAV_computerBeep"));
    PhoneChime = Chime.Object;
    PhoneStory = LoadObject<UDataTable>(nullptr, TEXT("/Game/StillHere/Story/Data/DT_SH_StoryPhone.DT_SH_StoryPhone"), nullptr, LOAD_NoWarn);
}

ASHPlayerCharacter* ASHWeatherHUD::GetStoryPlayer() const
{
    return PlayerOwner ? Cast<ASHPlayerCharacter>(PlayerOwner->GetPawn()) : nullptr;
}

const FSHStoryPhoneEntry* ASHWeatherHUD::GetStoryEntry(FName RowName) const
{
    return PhoneStory && !RowName.IsNone()
        ? PhoneStory->FindRow<FSHStoryPhoneEntry>(RowName, TEXT("Story narration"), false) : nullptr;
}

void ASHWeatherHUD::NotifyFurnitureMemo(FName Product)
{
    const FSHStoryPhoneEntry* Row = GetStoryEntry(Product);
    if (RewardToast && !bEnding && Row && Row->Section == TEXT("FurnitureMemo")) { RewardToast->AddMemo(SHLanguage::Text(Row->Title)); }
}

void ASHWeatherHUD::ShowStoryCaption(FName RowName, float Seconds)
{
    if (const FSHStoryPhoneEntry* Entry = GetStoryEntry(RowName))
    {
        ShowNarration(SHLanguage::Text(Entry->Caption), Seconds);
    }
}

void ASHWeatherHUD::BeginPhoneAlert(int32 Day)
{
    if (LastPhoneAlertDay == Day || !GetStoryEntry(PhoneAlertRow(Day)) || !GetWorld()->GetGameViewport()) { return; }
    LastPhoneAlertDay = Day;
    PendingAlertDay = Day;
    AlertDelayRemaining = PhoneChime
        ? FMath::Max(PhoneAlertDelay, PhoneChime->GetDuration() + 0.12f) : PhoneAlertDelay;
    if (PhoneChime) { UGameplayStatics::PlaySound2D(this, PhoneChime, 0.5f); }
}

void ASHWeatherHUD::ShowNarration(const FText& Line, float Seconds)
{
    UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
    if (!Viewport || Line.IsEmpty() || Seconds <= 0.0f) { return; }
    if (!NarrationOverlay)
    {
        NarrationOverlay = SNew(SSHStoryNarration);
        Viewport->AddViewportWidgetContent(NarrationOverlay.ToSharedRef(), 110);
    }
    NarrationOverlay->SetLine(Line);
    NarrationDuration = Seconds;
    NarrationRemaining = Seconds;
    NarrationOverlay->SetRenderOpacity(0.0f);
}

void ASHWeatherHUD::UpdateNarration(float DeltaSeconds)
{
    if (bPhoneOpen || !IsNarrationVisible()) { return; }
    NarrationRemaining = FMath::Max(0.0f, NarrationRemaining - DeltaSeconds);
    if (NarrationRemaining <= 0.0f)
    {
        NarrationOverlay->SetLine(FText::GetEmpty());
        AdvanceSceneLine();
        return;
    }
    const float Elapsed = NarrationDuration - NarrationRemaining;
    const float Fade = FMath::Min(0.18f, NarrationDuration * 0.25f);
    NarrationOverlay->SetRenderOpacity(FMath::Min(
        FMath::SmoothStep(0.0f, Fade, Elapsed), FMath::SmoothStep(0.0f, Fade, NarrationRemaining)));
}

void ASHWeatherHUD::CreatePhonePrompt()
{
    if (PhonePrompt) { return; }
    UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
    if (!Viewport) { return; }

    PhonePrompt = SNew(SConstraintCanvas)
        .Visibility_Lambda([this]
        {
            const ASHPlayerCharacter* Player = GetStoryPlayer();
            return Player && !Player->IsSleeping() && !Player->IsHousingOpen() && !bPhoneOpen && !SettingsPanel
                && LastPhoneAlertDay == Player->GetTripDay() && LastOpenedPhoneDay != LastPhoneAlertDay
                && CanOpenPhone(Player->GetTripDay())
                ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
        })
        + SConstraintCanvas::Slot()
        .Anchors(FAnchors(0.04f, 0.92f)).Alignment(FVector2D(0.0f, 0.5f)).Offset(FMargin(0)).AutoSize(true)
        [
            SHGlass::Panel(
                SNew(STextBlock)
                .Text(SHLanguage::Text(TEXT("[Q]  휴대폰 확인")))
                .Font(SHInterface::KoreanFont(15.0f))
                .ColorAndOpacity(SHGlass::White).ShadowOffset(FVector2D(0, 1)).ShadowColorAndOpacity(SHGlass::Shadow),
                FMargin(12, 7), true)
        ];
    Viewport->AddViewportWidgetContent(PhonePrompt.ToSharedRef(), 90);
}

void ASHWeatherHUD::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    ASHPlayerCharacter* Player = GetStoryPlayer();
    if (Player && Player->IsSleeping() && !SceneLines.IsEmpty())
    {
        SceneLines.Reset();
        NarrationRemaining = 0.0f;
        if (NarrationOverlay) { NarrationOverlay->SetLine(FText::GetEmpty()); }
    }
    UpdateNarration(DeltaSeconds);
    if (!Player || !PlayerOwner->IsLocalController() || Player->IsSleeping() || Player->IsCabinStay() ||
        (bStoryPreview && bPhoneOpen)) { return; }
    if (bEnding)
    {
        UpdateEnding(*Player, DeltaSeconds);
        return;
    }
    if (bPhoneOpen && Phone)
    {
        const FName Lead = Phone->GetActiveThreadLead();
        if (!Lead.IsNone() && !ShownThreadReactions.Contains(Lead))
        {
            ShownThreadReactions.Add(Lead);
            PendingThreadReactions.Add(Lead);
        }
        return;
    }
    const int32 Day = Player->GetTripDay();
    if (Day != ObservedDay)
    {
        if (LastMemoDay == 0) { LastMemoDay = Day; }
        ObservedDay = Day;
        DayElapsed = 0.0f;
        PendingAlertDay = 0;
        if (Day == 1) { ShowStoryCaption(FirstDayWakeRow, 4.3f); }
        if (Day == 4) { ShowStoryCaption(FourthDayWakeRow, 3.8f); }
        if (Day == 5) { ShowStoryCaption(FifthDayWakeRow, 2.5f); }
        if (Day == 6) { ShowStoryCaption(SixthDayWakeRow, 3.5f); }
        if (Day == 7) { ShowStoryCaption(LastDayWakeRow, 3.8f); }
    }
    if (PendingAlertDay != 0)
    {
        if (AlertDelayRemaining > 0.0f)
        {
            AlertDelayRemaining = FMath::Max(0.0f, AlertDelayRemaining - DeltaSeconds);
            if (AlertDelayRemaining <= 0.0f)
            {
                ShowStoryCaption(PhoneAlertRow(PendingAlertDay), 3.2f);
            }
        }
        else if (!IsNarrationVisible())
        {
            PendingAlertDay = 0;
            CreatePhonePrompt();
        }
        return;
    }
    DayElapsed += DeltaSeconds;
    if (DayElapsed >= 8.0f && !bPhoneOpen && !IsNarrationVisible()) { BeginPhoneAlert(Day); }
    if (LastMemoDay < Day && !bStoryPreview && RewardToast && PhoneStory && CanOpenPhone(Day))
    {
        TArray<const FSHStoryPhoneEntry*> NewMemos;
        PhoneStory->ForeachRow<FSHStoryPhoneEntry>(TEXT("New day memos"), [&](FName, const FSHStoryPhoneEntry& Row)
        {
            if (Row.Section == TEXT("Memo") && Row.UnlockDay > LastMemoDay && Row.UnlockDay <= Day) { NewMemos.Add(&Row); }
        });
        NewMemos.Sort([](const FSHStoryPhoneEntry& A, const FSHStoryPhoneEntry& B) { return A.Order < B.Order; });
        for (const FSHStoryPhoneEntry* Row : NewMemos) { RewardToast->AddMemo(SHLanguage::Text(Row->Title)); }
        LastMemoDay = Day;
    }
    UpdatePlaceMemories(*Player);
    if (LastTiredDay != Day && Player->GetTimeOfDay() >= 22.0f && !bPhoneOpen && !Player->IsHousingOpen()
        && !IsNarrationVisible() && PendingAlertDay == 0 && Player->HasNextMorning())
    {
        LastTiredDay = Day;
        ShowNarration(SHLanguage::Text(TEXT("눈꺼풀이 자꾸 감긴다. 오늘은 이만 자야겠다.")), 4.0f);
    }
}

FName ASHWeatherHUD::GetInspectableScene(const ASHPlayerCharacter& Player) const
{
    if (bEnding || bPhoneOpen || Player.IsSleeping() || Player.IsCabinStay() ||
        IsNarrationVisible() || PendingAlertDay != 0) { return NAME_None; }

    for (const FName Name : CabinScenes)
    {
        const FSHStoryPhoneEntry* Row = GetStoryEntry(Name);
        if (!Row || Row->UnlockDay != Player.GetTripDay() || SeenScenes.Contains(Name)) { continue; }
        const FString Place = Row->Title.ToString();
        const AActor* Landmark = nullptr;
        if (Place == TEXT("식탁")) { Landmark = FamilyDinnerTable.Get(); }
        else if (Place == TEXT("선착장")) { Landmark = FamilyPhotoPost.Get(); }
        else if (Place == TEXT("창가")) { Landmark = CabinWindow.Get(); }
        else if (Place == TEXT("침대") && Player.IsLookingAtBed()) { return Name; }
        else if (Place == TEXT("물가")) { Landmark = ShoreWindow.Get(); }
        if (Landmark && IsLookingAtMemoryLandmark(Player, *Landmark)) { return Name; }
    }
    return NAME_None;
}

bool ASHWeatherHUD::TryInspectStory()
{
    const ASHPlayerCharacter* Player = GetStoryPlayer();
    const FName Scene = Player ? GetInspectableScene(*Player) : NAME_None;
    const FSHStoryPhoneEntry* Row = GetStoryEntry(Scene);
    if (!Row) { return false; }
    SHLanguage::Text(Row->Body).ToString().ParseIntoArrayLines(SceneLines, true);
    if (SceneLines.IsEmpty()) { return false; }
    SeenScenes.Add(Scene);
    NextSceneLine = 0;
    AdvanceSceneLine();
    return true;
}

void ASHWeatherHUD::AdvanceSceneLine()
{
    if (!SceneLines.IsValidIndex(NextSceneLine))
    {
        SceneLines.Reset();
        return;
    }
    const FString& Line = SceneLines[NextSceneLine++];
    const float Seconds = FMath::Clamp(1.9f + Line.Len() * 0.072f, 3.8f, 7.0f);
    ShowNarration(FText::FromString(Line), Seconds);
}

void ASHWeatherHUD::UpdatePlaceMemories(ASHPlayerCharacter& Player)
{
    if (bPhoneOpen || IsNarrationVisible() || PendingAlertDay != 0) { return; }

    while (!PendingThreadReactions.IsEmpty())
    {
        const FName Lead = PendingThreadReactions[0];
        PendingThreadReactions.RemoveAt(0);
        ShowStoryCaption(Lead, 4.3f);
        if (IsNarrationVisible()) { return; }
    }

    const int32 Day = Player.GetTripDay();
    if (Day == 2 && Phone && Phone->HasReadDaughterCall() && !bDaughterAfterClosingShown)
    {
        bDaughterAfterClosingShown = true;
        ShowStoryCaption(DaughterAfterClosingRow, 3.5f);
        return;
    }
    if (!Phone) { return; }

    if (!bReplyReflectionShown && Phone->HasReply())
    {
        bReplyReflectionShown = true;
        ShowStoryCaption(ReplyReflectionRow, 4.6f);
        return;
    }
    if (!bDockMemoryShown && Phone->HasSeenFamilyPhoto() && Player.GetTripDay() < 7
        && FamilyPhotoPost.IsValid() && IsLookingAtMemoryLandmark(Player, *FamilyPhotoPost.Get()))
    {
        bDockMemoryShown = true;
        ShowStoryCaption(FamilyDockMemoryRow, 3.5f);
        return;
    }
    if (!bDinnerMemoryShown && Player.GetTripDay() < 7 && Phone->HasSeenDinnerPhoto()
        && FamilyDinnerTable.IsValid() && IsLookingAtMemoryLandmark(Player, *FamilyDinnerTable.Get()))
    {
        bDinnerMemoryShown = true;
        ShowStoryCaption(FamilyDinnerMemoryRow, 3.0f);
        return;
    }
    if (!bRoomMemoryShown && Phone->HasSeenCabinMorningPhoto() && Player.IsLookingAtBed())
    {
        bRoomMemoryShown = true;
        ShowStoryCaption(ArrivalRoomMemoryRow, 3.0f);
    }
}

bool ASHWeatherHUD::IsLookingAtMemoryLandmark(const ASHPlayerCharacter& Player, const AActor& Landmark) const
{
    if (Landmark.IsHidden()) { return false; }
    FVector Eye;
    FRotator View;
    PlayerOwner->GetPlayerViewPoint(Eye, View);
    FVector Origin, Extent;
    Landmark.GetActorBounds(false, Origin, Extent);
    const FVector Target = Origin + FVector(0.0, 0.0, Extent.Z * 0.75);
    const FVector ToPost = Target - Eye;
    if (ToPost.SizeSquared() > FMath::Square(350.0)
        || FVector::DotProduct(View.Vector(), ToPost.GetSafeNormal()) < 0.90)
    {
        return false;
    }

    FHitResult Hit;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SHMemoryLandmark), false, &Player);
    return !GetWorld()->LineTraceSingleByChannel(Hit, Eye, Target, ECC_Visibility, Query) || Hit.GetActor() == &Landmark;
}

bool ASHWeatherHUD::CanOpenPhone(int32 Day) const
{
    return PhoneStory && !bEnding && (bStoryPreview || (Day >= 2 && PendingAlertDay == 0
        && (PhoneAlertRow(Day).IsNone() || LastPhoneAlertDay == Day)));
}

void ASHWeatherHUD::OpenPhone(ASHPlayerCharacter& Player)
{
    UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
    if (!Viewport) { return; }
    const bool bFirstOpen = !Phone.IsValid();
    if (bFirstOpen)
    {
        TArray<UTexture2D*> Textures;
        for (UTexture2D* Texture : PhoneArt) { Textures.Add(Texture); }
        Phone = SNew(SSHStoryPhone, Textures, PhoneStory.Get())
            .OnClose(FSimpleDelegate::CreateUObject(this, &ASHWeatherHUD::ClosePhone));
    }
    Phone->SetFurniturePlayer(&Player);
    const int32 Minutes = FMath::FloorToInt(Player.GetTimeOfDay() * 60.0f);
    const bool bCabinStay = Player.IsCabinStay();
    const bool bStoryAvailable = !bCabinStay && CanOpenPhone(Player.GetTripDay());
    const bool bShopShortcut = !bStoryPreview && (!bStoryAvailable || Player.IsHousingOpen());
    if (bShopShortcut) { Phone->OpenFurniture(Player.GetTripDay(), Minutes, !bStoryAvailable, Player.IsHousingOpen(), bCabinStay); }
    else { Phone->Open(Player.GetTripDay(), Minutes, bStoryPreview); }
    Phone->SetVisibility(EVisibility::Visible);
    if (bFirstOpen) { Viewport->AddViewportWidgetContent(Phone.ToSharedRef(), 100); }
    bPhoneOpen = true;
    bOpenedPhone = true;
    if (NarrationOverlay) { NarrationOverlay->SetRenderOpacity(0.0f); }
    if (!bStoryPreview && !bShopShortcut) { LastOpenedPhoneDay = Player.GetTripDay(); }
    Player.SetStoryInputBlocked(true);
    PlayerOwner->SetShowMouseCursor(true);
    FInputModeGameAndUI Mode;
    Mode.SetWidgetToFocus(Phone);
    Mode.SetHideCursorDuringCapture(false);
    PlayerOwner->SetInputMode(Mode);
}

void ASHWeatherHUD::ClosePhone()
{
    if (Phone) { Phone->SetVisibility(EVisibility::Collapsed); }
    bPhoneOpen = false;
    UpdateNarration(0.0f);
    if (ASHPlayerCharacter* Player = GetStoryPlayer())
    {
        Player->SetStoryInputBlocked(false);
    }
    if (PlayerOwner)
    {
        PlayerOwner->SetShowMouseCursor(false);
        PlayerOwner->SetInputMode(FInputModeGameOnly());
    }
}

void ASHWeatherHUD::TogglePhone()
{
    // Input-mode changes can flush a second key release in the same frame.
    if (LastPhoneToggleFrame == GFrameCounter) { return; }
    LastPhoneToggleFrame = GFrameCounter;
    if (bPhoneOpen) { ClosePhone(); }
    else if (ASHPlayerCharacter* Player = GetStoryPlayer();
        Player && !Player->IsSleeping() && !bEnding)
    {
        OpenPhone(*Player);
    }
}

void ASHWeatherHUD::ToggleStoryPreview()
{
    ASHPlayerCharacter* Player = GetStoryPlayer();
    if (!Player || Player->IsCabinStay() || !PhoneStory || bEnding) { return; }
    if (bPhoneOpen) { ClosePhone(); }
    bStoryPreview = !bStoryPreview;
    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(INDEX_NONE, 3.0f, FColor::White,
            bStoryPreview ? TEXT("Story preview ON") : TEXT("Story preview OFF"));
    }
    if (bStoryPreview && !Player->IsSleeping()) { OpenPhone(*Player); }
}

bool ASHWeatherHUD::IsAtEndingWindow(const ASHPlayerCharacter& Player) const
{
    if (!CabinWindow.IsValid()) { return false; }

    const FVector Window = CabinWindow->GetActorLocation();
    const FVector Position = Player.GetActorLocation();
    return Position.X < Window.X && FVector::DistSquared2D(Position, Window) <= FMath::Square(165.0);
}

bool ASHWeatherHUD::TryFinishStory()
{
    ASHPlayerCharacter* Player = GetStoryPlayer();
    if (!Player || Player->IsSleeping() || Player->IsCabinStay() || bPhoneOpen || !Phone || !Phone->HasReply() || bEnding ||
        !IsAtEndingWindow(*Player))
    {
        return false;
    }
    if (!bReplyReflectionShown || IsNarrationVisible()) { return true; }
    StartEnding(*Player);
    return true;
}

void ASHWeatherHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    CloseSettings();
    if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
    {
        if (RewardToast) { Viewport->RemoveViewportWidgetContent(RewardToast.ToSharedRef()); }
        if (Phone) { Viewport->RemoveViewportWidgetContent(Phone.ToSharedRef()); }
        if (NarrationOverlay) { Viewport->RemoveViewportWidgetContent(NarrationOverlay.ToSharedRef()); }
        if (PhonePrompt) { Viewport->RemoveViewportWidgetContent(PhonePrompt.ToSharedRef()); }
        if (GameplayCards) { Viewport->RemoveViewportWidgetContent(GameplayCards.ToSharedRef()); }
    }
    Phone.Reset();
    NarrationOverlay.Reset();
    PhonePrompt.Reset();
    GameplayCards.Reset();
    Super::EndPlay(EndPlayReason);
}

void ASHWeatherHUD::DrawHUD()
{
    Super::DrawHUD();
    const ASHPlayerCharacter* Player = GetStoryPlayer();
    const bool bHideWorldHUD = Player && Player->IsCabinStay() && bHideCabinHUD && !Player->IsHousingOpen();
    if (RewardToast)
    {
        RewardToast->SetVisibility(Player && !bHideWorldHUD && !bPhoneOpen && !bEnding && !SettingsPanel &&
            !Player->IsSleeping() && !IsNarrationVisible() && PendingAlertDay == 0
            ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
    }
    if (GameplayCards)
    {
        GameplayCards->SetVisibility(Player && Canvas && GEngine && !bHideWorldHUD && !bPhoneOpen && !bEnding && !SettingsPanel && !Player->IsSleeping()
            ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
    }
    if (!Player || !Canvas || !GEngine) { return; }
    if (bPhoneOpen) { return; }

    if (Player->IsSleeping())
    {
        DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, Player->GetSleepFade()), 0, 0, Canvas->ClipX, Canvas->ClipY);
        return;
    }

    if (bEnding)
    {
        DrawEnding();
        return;
    }

    if (!GameplayCards || SettingsPanel || bHideWorldHUD) { return; }
    if (Player->IsHousingOpen())
    {
        const bool bSelected = Player->HasHousingSelection();
        const bool bPrecise = Player->IsHousingPrecise();
        const bool bBlocked = bSelected && !Player->IsPlacementValid();
        if (bPrecise)
        {
            Player->DrawHousingGizmo(*this);
        }
        else
        {
            const FLinearColor Color = bBlocked ? FLinearColor(1, 0.42f, 0.37f) : FLinearColor::White;
            DrawRect(SHInterface::Ink.CopyWithNewOpacity(0.85f), Canvas->ClipX * 0.5f - 3.0f, Canvas->ClipY * 0.5f - 3.0f, 6.0f, 6.0f);
            DrawRect(Color, Canvas->ClipX * 0.5f - 2.0f, Canvas->ClipY * 0.5f - 2.0f, 4.0f, 4.0f);
        }

        GameplayCards->SetInteraction(FString());
        if (!bSelected)
        {
            GameplayCards->SetStatus(SHLanguage::Text(TEXT("가구 배치")).ToString(), SHLanguage::Text(TEXT("옮길 가구를 보고 왼쪽 클릭")).ToString(), SHLanguage::Text(TEXT("Q  꾸미기     E  마치기")).ToString());
        }
        else
        {
            const FString Controls = (bPrecise ? SHLanguage::Text(TEXT("Backspace  취소")).ToString() : SHLanguage::Text(TEXT("왼쪽 클릭  놓기     Backspace  취소")).ToString()) +
                (Player->IsTakingStoredFurniture() ? FString() : SHLanguage::Text(TEXT("     B  보관")).ToString()) + SHLanguage::Text(TEXT("     E  마치기")).ToString();
            const FString RotationHelp = Player->IsPlacingFloorCovering() ? SHLanguage::Text(TEXT("휠  회전     Ctrl  회전 고리")).ToString() :
                SHLanguage::Text(TEXT("휠  회전     Ctrl  회전축     Space / Shift  높이")).ToString();
            GameplayCards->SetStatus(bBlocked ? SHLanguage::Text(TEXT("이곳에는 놓을 수 없어요")).ToString() : SHLanguage::Text(TEXT("가구 배치")).ToString(),
                bPrecise ? SHLanguage::Text(TEXT("고리를 끌어 회전   ·   Ctrl을 놓고 클릭하면 배치")).ToString() :
                RotationHelp, Controls, bBlocked);
        }
        return;
    }
    const int32 Minutes = FMath::FloorToInt(Player->GetTimeOfDay() * 60.0f);
    FString Clock = FText::Format(SHLanguage::Text(Player->IsCabinStay()
        ? TEXT("오두막 {0}일차") : TEXT("여행 {0}일차")), Player->GetTripDay()).ToString()
        + FString::Printf(TEXT("    %02d:%02d"), Minutes / 60, Minutes % 60);
    if (Player->GetTimeScale() > 1) { Clock += FString::Printf(TEXT("    ×%d"), Player->GetTimeScale()); }
    const FString Controls = IsNarrationVisible() ? FString() : SHLanguage::Text(
        bOpenedPhone || Player->GetTripDay() > 1
            ? TEXT("Q  휴대폰     E  가구 배치")
            : TEXT("[Q]  휴대폰 확인")).ToString();
    GameplayCards->SetStatus(Clock, Controls, Player->IsCabinStay()
        ? SHLanguage::Text(TEXT("H  화면 안내 전환")).ToString() : FString());
    const bool bEndingReady = Phone && Phone->HasReply() && bReplyReflectionShown && !IsNarrationVisible();
    const bool bSeated = Player->IsSeated();
    if (bSeated)
    {
        const float Opacity = 1.0f - FMath::SmoothStep(
            StandPromptHoldSeconds, StandPromptHoldSeconds + StandPromptFadeSeconds, Player->GetSeatedSeconds());
        GameplayCards->SetInteraction(Opacity > 0.0f ? Player->GetFurnitureInteractionPrompt().ToString() : FString(), Opacity);
    }
    else if (bEndingReady && IsAtEndingWindow(*Player)) { GameplayCards->SetInteraction(SHLanguage::Text(TEXT("F  호수 바라보기")).ToString()); }
    else if (!GetInspectableScene(*Player).IsNone()) { GameplayCards->SetInteraction(SHLanguage::Text(TEXT("F  자세히 보기")).ToString()); }
    else
    {
        const FText Prompt = Player->GetFurnitureInteractionPrompt();
        GameplayCards->SetInteraction(Prompt.IsEmpty() && bEndingReady
            ? SHLanguage::Text(TEXT("호수가 보이는 창으로")).ToString() : Prompt.ToString());
    }
}
