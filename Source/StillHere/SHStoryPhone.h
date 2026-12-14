#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Input/SButton.h"

class SBox;
class SVerticalBox;
class SSHStoryNarration;
class UTexture2D;
class UDataTable;
class ASHPlayerCharacter;
struct FSHStoryPhoneEntry;

class SSHStoryPhone : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SSHStoryPhone) {}
        SLATE_EVENT(FSimpleDelegate, OnClose)
    SLATE_END_ARGS()

    enum EArt { Messages, Gallery, Notes, ArtCount };

    void Construct(const FArguments& Args, const TArray<UTexture2D*>& Textures, const UDataTable* StoryData);
    void Open(int32 Day, int32 Minutes, bool bInStoryPreview = false);
    void SetFurniturePlayer(ASHPlayerCharacter* Player);
    void OpenFurniture(int32 Day, int32 Minutes, bool bOnlyFurniture, bool bStartInShop, bool bInCabinStay = false);
    bool HasReply() const { return bReplySent; }
    bool HasReadDaughterCall() const { return bReadDaughterCall; }
    FName GetActiveThreadLead() const;
    bool HasSeenFamilyPhoto() const { return SeenPhotos.Contains(FName(TEXT("FamilyPhoto"))); }
    bool HasSeenDinnerPhoto() const { return SeenPhotos.Contains(FName(TEXT("CabinDinnerPhoto"))); }
    bool HasSeenCabinMorningPhoto() const { return SeenPhotos.Contains(FName(TEXT("CabinMorningPhoto"))); }
    virtual bool SupportsKeyboardFocus() const override { return true; }
    virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual FReply OnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual void Tick(const FGeometry& Geometry, double CurrentTime, float DeltaTime) override;

private:
    enum class EScreen { Lock, Home, Inbox, Mother, Daughter, Album, Photo, Notes, Memo, Shop, Storage, Sky, Finishes };

    FSimpleDelegate CloseDelegate;
    TSharedPtr<SBox> Screen;
    TSharedPtr<SBox> EnlargedPhoto;
    TSharedPtr<SSHStoryNarration> Narration;
    FSlateBrush Art[ArtCount];
    FSlateBrush PhotoArt;
    TMap<FName, TUniquePtr<FSlateBrush>> PhotoThumbnails;
    TWeakObjectPtr<ASHPlayerCharacter> FurniturePlayer;
    TMap<FName, TStrongObjectPtr<UTexture2D>> FurniturePictures;
    FText FurnitureMessage;
    float ShopOffset = 0.0f;
    bool bFurnitureOnly = false;
    bool bCabinStay = false;
    bool bNotesFromShop = false;
    TSet<FName> SeenPhotos;
    TSet<int32> DaysWithOpenedLead;
    TWeakObjectPtr<const UDataTable> StoryTable;
    FName ActivePhoto;
    FName ActiveMemo;
    FSlateRoundedBoxBrush Rim{FLinearColor(0.46f, 0.50f, 0.51f), 40.0f};
    FSlateRoundedBoxBrush Body{FLinearColor(0.012f, 0.017f, 0.019f), 38.0f};
    FSlateRoundedBoxBrush ScreenPanel{FLinearColor(0.89f, 0.92f, 0.92f), 32.0f};
    FSlateRoundedBoxBrush GlassDetail{FLinearColor(0.017f, 0.024f, 0.025f), 12.0f};
    FSlateRoundedBoxBrush Card{FLinearColor::White, 13.0f};
    FSlateRoundedBoxBrush Incoming{FLinearColor(0.97f, 0.98f, 0.98f), 14.0f};
    FSlateRoundedBoxBrush Outgoing{FLinearColor(0.64f, 0.84f, 0.80f), 14.0f};
    FSlateRoundedBoxBrush SelectedTab{FLinearColor(0.69f, 0.84f, 0.82f), 12.0f};
    FButtonStyle SelectedSkin;
    FButtonStyle ButtonSkin;
    FButtonStyle NavigationSkin;
    FScrollBoxStyle ListStyle;
    FScrollBarStyle ScrollStyle;
    EScreen Current = EScreen::Lock;
    TOptional<float> AlbumPhotoScrollOffset;
    int32 StoryDay = 1;
    int32 StoryMinutes = 0;
    float PhotoCaptionRemaining = 0.0f;
    bool bMoneyRead = false;
    bool bPhotoEnlarged = false;
    bool bReplySent = false;
    bool bReadDaughterCall = false;
    bool bStoryPreview = false;

    void Show(EScreen Page);
    bool ShowDailyLead();
    FText GetDailyLeadLabel() const;
    FReply Back();
    FReply GoHome();
    FText ClockText() const;
    FReply Close();
    TSharedRef<SWidget> Wallpaper(const TSharedRef<SWidget>& Content);
    TSharedRef<SWidget> BuildLock();
    TSharedRef<SWidget> BuildHome();
    TSharedRef<SWidget> BuildCabinPage(EScreen Tab);
    TSharedRef<SWidget> BuildCabinFinishes();
    const FSlateBrush* CabinPicture(FName Id, const TCHAR* Folder);
    TSharedRef<SWidget> BuildInbox();
    TSharedRef<SWidget> BuildThread(bool bMother);
    TSharedRef<SWidget> BuildAlbum();
    TSharedRef<SWidget> BuildPhoto();
    FReply EnlargePhoto();
    FReply CloseEnlargedPhoto();
    TSharedRef<SWidget> BuildNotes();
    TSharedRef<SWidget> BuildMemo();
    const FSlateBrush* GetPhotoThumbnail(FName Name, UTexture2D& Texture);
    TSharedRef<SVerticalBox> Page(const FText& Title);
    TSharedRef<SWidget> Action(const FText& Label, FOnClicked Clicked);
    TSharedRef<SWidget> AppTile(const TSharedRef<SWidget>& Icon, const FText& Label, EScreen Destination);
    const FSHStoryPhoneEntry* Entry(FName Name) const;
    bool IsEntryUnlocked(FName Name, const FSHStoryPhoneEntry& Row) const;
    using FNamedEntry = TPair<FName, const FSHStoryPhoneEntry*>;
    TArray<FNamedEntry> Entries(FName Section) const;
};
