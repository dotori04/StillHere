#include "SHStoryPhone.h"
#include "SHLanguage.h"
#include "SHGlass.h"
#include "SHStoryNarration.h"
#include "SHStoryPhoneData.h"
#include "SHPlayerCharacter.h"
#include "SHCabinSky.h"
#include "SHCabinFinishes.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"

#include "Engine/Texture2D.h"
#include "InputCoreTypes.h"
#include "Framework/Application/SlateApplication.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Rendering/DrawElementTypes.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    const FLinearColor& Ink = SHInterface::Ink;
    const FLinearColor& Muted = SHInterface::SecondaryInk;
    const FLinearColor& Accent = SHInterface::Accent;
    constexpr float TextWidth = 264.0f;

    // Fit the whole handset using this frame's allotted size, including the first paint after a resize.
    class SPhoneFrame : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SPhoneFrame) {}
            SLATE_DEFAULT_SLOT(FArguments, Content)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args) { ChildSlot[Args._Content.Widget]; }

        virtual void OnArrangeChildren(const FGeometry& Area, FArrangedChildren& Arranged) const override
        {
            const TSharedRef<SWidget>& Handset = ChildSlot.GetWidget();
            const FVector2f Size = Handset->GetDesiredSize();
            const FVector2f Available = Area.GetLocalSize();
            if (Size.X <= 0 || Size.Y <= 0 || Available.X <= 0 || Available.Y <= 0) { return; }
            const float Scale = FMath::Min3(1.18f, Available.X / Size.X, Available.Y / Size.Y);
            const FVector2f Offset = (Available - Size * Scale) * 0.5f;
            Arranged.AddWidget(Area.MakeChild(Handset, Size, FSlateLayoutTransform(Scale, Offset)));
        }
    };

    enum class EHandsetGlyph { Status, Cabin, Back };

    class SHandsetGlyph : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SHandsetGlyph) {}
        SLATE_END_ARGS()

        void Construct(const FArguments&, EHandsetGlyph InGlyph) { Glyph = InGlyph; }
        virtual FVector2D ComputeDesiredSize(float) const override
        {
            if (Glyph == EHandsetGlyph::Status) { return FVector2D(50, 16); }
            return Glyph == EHandsetGlyph::Back ? FVector2D(12, 20) : FVector2D(32, 32);
        }

        virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Area, const FSlateRect&,
            FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
        {
            const auto Stroke = [&](TArray<FVector2f> Points, float Width, FLinearColor Color)
            {
                FSlateDrawElement::MakeLines(Out, Layer, Area.ToPaintGeometry(), MoveTemp(Points),
                    ESlateDrawEffect::None, Color * Style.GetColorAndOpacityTint(), true, Width);
            };
            if (Glyph == EHandsetGlyph::Back)
            {
                Stroke({{9,3},{2,10},{9,17}}, 2.0f, Accent);
            }
            else if (Glyph == EHandsetGlyph::Status)
            {
                for (int32 I = 0; I < 4; ++I)
                {
                    const float X = 2.0f + 4.0f * I;
                    Stroke({{X,13},{X,10.0f - 2.5f * I}}, 2.5f, Ink);
                }
                Stroke({{24,3},{44,3},{44,13},{24,13},{24,3}}, 1.4f, Ink);
                Stroke({{27,8},{40,8}}, 5.0f, Ink);
                Stroke({{47,6},{47,10}}, 2.0f, Ink);
            }
            else
            {
                Stroke({{2,15},{16,3},{30,15}}, 2.6f, FLinearColor::White);
                Stroke({{6,13},{6,28},{13,28},{13,19},{19,19},{19,28},{26,28},{26,13}}, 2.4f, FLinearColor::White);
            }
            return Layer;
        }
    private:
        EHandsetGlyph Glyph = EHandsetGlyph::Status;
    };

    FText T(const TCHAR* Value) { return SHLanguage::Text(Value); }

    TSharedRef<STextBlock> Text(const FText& Value, float Size, const FLinearColor& Color = Ink, float Wrap = 0.0f)
    {
        return SNew(STextBlock).Text(SHLanguage::Text(Value)).Font(SHInterface::KoreanFont(Size)).ColorAndOpacity(Color).WrapTextAt(Wrap);
    }

}

bool SSHStoryPhone::IsEntryUnlocked(FName Name, const FSHStoryPhoneEntry& Row) const
{
    if (Row.Section == TEXT("FurnitureMemo"))
    {
        // These row names are shop product IDs. Saved orders also cover purchases from older saves.
        return FurniturePlayer.IsValid() && FurniturePlayer->HasPurchasedFurniture(Name);
    }
    return Row.UnlockDay <= StoryDay;
}

const FSHStoryPhoneEntry* SSHStoryPhone::Entry(FName Name) const
{
    const FSHStoryPhoneEntry* Row = StoryTable.IsValid()
        ? StoryTable->FindRow<FSHStoryPhoneEntry>(Name, TEXT("StoryPhone"), false) : nullptr;
    return Row && IsEntryUnlocked(Name, *Row) ? Row : nullptr;
}

TArray<SSHStoryPhone::FNamedEntry> SSHStoryPhone::Entries(FName Section) const
{
    TArray<FNamedEntry> Result;
    if (const UDataTable* Table = StoryTable.Get())
    {
        Table->ForeachRow<FSHStoryPhoneEntry>(TEXT("StoryPhone"), [&](FName Name, const FSHStoryPhoneEntry& Row)
        {
            if (Row.Section == Section && IsEntryUnlocked(Name, Row)) { Result.Emplace(Name, &Row); }
        });
        Result.Sort([](const FNamedEntry& A, const FNamedEntry& B) { return A.Value->Order < B.Value->Order; });
    }
    return Result;
}

void SSHStoryPhone::Construct(const FArguments& Args, const TArray<UTexture2D*>& Textures, const UDataTable* StoryData)
{
    CloseDelegate = Args._OnClose;
    StoryTable = StoryData;
    for (int32 Index = 0; Index < ArtCount; ++Index)
    {
        if (Textures.IsValidIndex(Index) && Textures[Index])
        {
            Art[Index].SetResourceObject(Textures[Index]);
            Art[Index].DrawAs = ESlateBrushDrawType::Image;
            Art[Index].SetImageSize(FVector2D(128, 128));
        }
    }
    ButtonSkin.SetNormal(Card).SetHovered(Incoming).SetPressed(Outgoing);
    SelectedSkin.SetNormal(SelectedTab).SetHovered(SelectedTab).SetPressed(Incoming);
    const FSlateNoResource NoFill;
    ListStyle.SetTopShadowBrush(NoFill).SetBottomShadowBrush(NoFill);
    NavigationSkin.SetNormal(NoFill).SetHovered(SelectedTab).SetPressed(Outgoing);
    const FSlateRoundedBoxBrush Thumb(Muted.CopyWithNewOpacity(0.54f), 2.0f);
    ScrollStyle.SetNormalThumbImage(Thumb).SetHoveredThumbImage(Thumb).SetDraggedThumbImage(Thumb);

    ChildSlot
    [
        SNew(SOverlay)
        + SOverlay::Slot()
        [
            SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.23f))
        ]
        + SOverlay::Slot().Padding(12, 10, 12, 16)
        [
            SNew(SPhoneFrame)
            [
                SNew(SBox).WidthOverride(488.0f)
                [
                    SNew(SBorder).BorderImage(&Rim).Padding(2)
                    [
                        SNew(SBorder).BorderImage(&Body).Padding(6)
                        [
                            SNew(SBorder).BorderImage(&ScreenPanel).Padding(FMargin(13, 8, 13, 3))
                            [
                                SNew(SVerticalBox)
                                + SVerticalBox::Slot().AutoHeight().Padding(13, 2, 13, 8)
                                [
                                    SNew(SOverlay)
                                    + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center)
                                    [SNew(STextBlock).Font(SHInterface::KoreanFont(14)).ColorAndOpacity(Ink)
                                        .Text(this, &SSHStoryPhone::ClockText)]
                                    + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
                                    [SNew(SBox).WidthOverride(59).HeightOverride(17)[SNew(SImage).Image(&GlassDetail)]]
                                    + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center)
                                    [SNew(SHandsetGlyph, EHandsetGlyph::Status)]
                                ]
                                + SVerticalBox::Slot().AutoHeight()
                                [SAssignNew(Screen, SBox).HeightOverride(647).Clipping(EWidgetClipping::ClipToBounds)]
                                + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                                [
                                    SNew(SButton).Tag(TEXT("PhoneHome")).ButtonStyle(&NavigationSkin)
                                    .ContentPadding(FMargin(20, 9)).ToolTipText(T(TEXT("홈 화면")))
                                    .OnClicked(this, &SSHStoryPhone::GoHome)
                                    [SNew(SBox).WidthOverride(96).HeightOverride(5)[SNew(SImage).Image(&GlassDetail)]]
                                ]
                            ]
                        ]
                    ]
                ]
            ]
        ]
        + SOverlay::Slot()[SAssignNew(Narration, SSHStoryNarration)]
        + SOverlay::Slot()
        [
            SAssignNew(EnlargedPhoto, SBox)
            .Visibility_Lambda([this] { return bPhotoEnlarged ? EVisibility::Visible : EVisibility::Collapsed; })
        ]
    ];
    Show(EScreen::Lock);
}

void SSHStoryPhone::Open(int32 Day, int32 Minutes, bool bInStoryPreview)
{
    bFurnitureOnly = false;
    bCabinStay = false;
    bNotesFromShop = false;
    FurnitureMessage = FText::GetEmpty();
    bStoryPreview = bInStoryPreview;
    StoryDay = bStoryPreview ? 7 : Day;
    StoryMinutes = Minutes;
    AlbumPhotoScrollOffset.Reset();
    if (!bStoryPreview && !DaysWithOpenedLead.Contains(Day) && ShowDailyLead())
    {
        DaysWithOpenedLead.Add(Day);
        return;
    }
    Show(bStoryPreview ? EScreen::Home : EScreen::Lock);
}

void SSHStoryPhone::SetFurniturePlayer(ASHPlayerCharacter* Player)
{
    FurniturePlayer = Player;
}

void SSHStoryPhone::OpenFurniture(int32 Day, int32 Minutes, bool bOnlyFurniture, bool bStartInShop, bool bInCabinStay)
{
    bFurnitureOnly = bOnlyFurniture;
    bCabinStay = bInCabinStay;
    bNotesFromShop = false;
    bStoryPreview = false;
    StoryDay = Day;
    StoryMinutes = Minutes;
    FurnitureMessage = FText::GetEmpty();
    Show(bStartInShop ? EScreen::Shop : EScreen::Home);
}

FText SSHStoryPhone::GetDailyLeadLabel() const
{
    if ((StoryDay == 5 && Entry(TEXT("FatherFlight"))) || (StoryDay == 6 && Entry(TEXT("FatherBeforeVisit"))))
    {
        return T(TEXT("서윤이 엄마 · 메시지"));
    }
    if (StoryDay == 7 && Entry(TEXT("FinalMessage"))) { return T(TEXT("서윤 · 읽지 않은 메시지")); }
    return FText::GetEmpty();
}

bool SSHStoryPhone::ShowDailyLead()
{
    if (GetDailyLeadLabel().IsEmpty()) { return false; }
    Show(StoryDay == 7 ? EScreen::Daughter : EScreen::Mother);
    return true;
}

FName SSHStoryPhone::GetActiveThreadLead() const
{
    if (bStoryPreview) { return NAME_None; }
    if (Current == EScreen::Daughter)
    {
        if (StoryDay == 2) { return FName(TEXT("DaughterCall")); }
        if (StoryDay == 7) { return FName(TEXT("FinalMessage")); }
    }
    else if (Current == EScreen::Mother)
    {
        if (StoryDay == 3) { return FName(TEXT("MotherMoney")); }
        if (StoryDay == 5) { return FName(TEXT("FatherFlight")); }
        if (StoryDay == 6) { return FName(TEXT("FatherBeforeVisit")); }
    }
    return NAME_None;
}

FReply SSHStoryPhone::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    const FKey Key = Event.GetKey();
    if (Key == EKeys::Q) { return FReply::Handled(); }
    if (Key == EKeys::Escape)
    {
        if (bPhotoEnlarged) { return Event.IsRepeat() ? FReply::Handled() : CloseEnlargedPhoto(); }
        return Event.IsRepeat() ? FReply::Handled() : Close();
    }
    if (Key == EKeys::BackSpace) { return Back(); }
    return SCompoundWidget::OnKeyDown(Geometry, Event);
}

FReply SSHStoryPhone::OnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::Q) { return Close(); }
    return SCompoundWidget::OnKeyUp(Geometry, Event);
}

void SSHStoryPhone::Tick(const FGeometry& Geometry, double CurrentTime, float DeltaTime)
{
    SCompoundWidget::Tick(Geometry, CurrentTime, DeltaTime);
    if (PhotoCaptionRemaining <= 0.0f) { return; }
    PhotoCaptionRemaining -= DeltaTime;
    if (PhotoCaptionRemaining <= 0.0f) { Narration->SetLine(FText::GetEmpty()); }
}

FReply SSHStoryPhone::Close()
{
    CloseDelegate.ExecuteIfBound();
    return FReply::Handled();
}

FReply SSHStoryPhone::Back()
{
    if (bPhotoEnlarged) { return CloseEnlargedPhoto(); }
    switch (Current)
    {
    case EScreen::Shop:
    case EScreen::Storage:
    case EScreen::Finishes:
    case EScreen::Sky:
        Show(EScreen::Home); break;
    case EScreen::Lock:
    case EScreen::Home: return Close();
    case EScreen::Mother:
    case EScreen::Daughter: Show(StoryDay >= 4 ? EScreen::Inbox : EScreen::Home); break;
    case EScreen::Photo: Show(EScreen::Album); break;
    case EScreen::Memo: Show(EScreen::Notes); break;
    case EScreen::Notes:
        Show(bNotesFromShop ? EScreen::Shop : EScreen::Home);
        bNotesFromShop = false;
        break;
    default: Show(EScreen::Home); break;
    }
    return FReply::Handled();
}

void SSHStoryPhone::Show(EScreen View)
{
    if (HasFocusedDescendants())
    {
        FSlateApplication::Get().SetKeyboardFocus(AsShared(), EFocusCause::SetDirectly);
    }
    Current = View;
    CloseEnlargedPhoto();
    PhotoCaptionRemaining = 0.0f;
    Narration->SetLine(FText::GetEmpty());

    switch (View)
    {
    case EScreen::Shop:
    case EScreen::Storage:
    case EScreen::Finishes:
    case EScreen::Sky: Screen->SetContent(BuildCabinPage(View)); break;
    case EScreen::Home: Screen->SetContent(BuildHome()); break;
    case EScreen::Inbox: Screen->SetContent(BuildInbox()); break;
    case EScreen::Mother: if (!bStoryPreview) { bMoneyRead = true; } Screen->SetContent(BuildThread(true)); break;
    case EScreen::Daughter:
        if (GetActiveThreadLead() == FName(TEXT("DaughterCall")) && Entry(TEXT("DaughterCall"))) { bReadDaughterCall = true; }
        Screen->SetContent(BuildThread(false));
        break;
    case EScreen::Album: Screen->SetContent(BuildAlbum()); break;
    case EScreen::Photo: Screen->SetContent(BuildPhoto()); break;
    case EScreen::Notes: Screen->SetContent(BuildNotes()); break;
    case EScreen::Memo: Screen->SetContent(BuildMemo()); break;
    default: Screen->SetContent(BuildLock()); break;
    }
}

FText SSHStoryPhone::ClockText() const
{
    const int32 Minutes = FurniturePlayer.IsValid()
        ? FMath::FloorToInt(FurniturePlayer->GetTimeOfDay() * 60.0f) : StoryMinutes;
    return FText::FromString(FString::Printf(TEXT("%02d:%02d"), Minutes / 60 % 24, Minutes % 60));
}

FReply SSHStoryPhone::GoHome()
{
    if (Current == EScreen::Lock)
    {
        if (StoryDay == 2) { Show(EScreen::Daughter); return FReply::Handled(); }
        if (StoryDay == 3 && !bMoneyRead) { Show(EScreen::Mother); return FReply::Handled(); }
    }
    bNotesFromShop = false;
    Show(EScreen::Home);
    return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::SetDirectly);
}

TSharedRef<SVerticalBox> SSHStoryPhone::Page(const FText& Title)
{
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(4, 7, 4, 15)
        [
            SNew(SOverlay)
            + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center)
            [
                SNew(SButton).ButtonStyle(&NavigationSkin).ContentPadding(FMargin(6, 7)).OnClicked(this, &SSHStoryPhone::Back)
                [SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SHandsetGlyph, EHandsetGlyph::Back)]
                    + SHorizontalBox::Slot().AutoWidth().Padding(3, 0)[Text(T(TEXT("뒤로")), 13, Accent)]]
            ]
            + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
            [Text(Title, 21, Ink, 270)]
        ];
}

TSharedRef<SWidget> SSHStoryPhone::Action(const FText& Label, FOnClicked Clicked)
{
    return SNew(SButton).ButtonStyle(&ButtonSkin).ContentPadding(FMargin(14, 10))
        .VAlign(VAlign_Center).OnClicked(Clicked)[Text(Label, 15, Ink, TextWidth)];
}

TSharedRef<SWidget> SSHStoryPhone::BuildLock()
{
    const FSHStoryPhoneEntry* Notification = Entry(StoryDay == 2 ? TEXT("DaughterAlert") : TEXT("MotherAlert"));
    const TSharedRef<SVerticalBox> Layout = SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 83, 0, 4)[SNew(STextBlock).Text(this, &SSHStoryPhone::ClockText).Font(SHInterface::KoreanFont(61)).ColorAndOpacity(Ink)]
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
        [Text(FText::Format(T(TEXT("여행 {0}일차")), StoryDay), 15, Muted)];

    if (Notification && (StoryDay == 2 || (StoryDay == 3 && !bMoneyRead)))
    {
        Layout->AddSlot().AutoHeight().Padding(14, 40, 14, 0)
        [
            SNew(SButton).ButtonStyle(&ButtonSkin).ContentPadding(12)
            .OnClicked_Lambda([this]
            {
                Show(StoryDay == 2 ? EScreen::Daughter : EScreen::Mother);
                return FReply::Handled();
            })
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)
                [SNew(SBox).WidthOverride(36).HeightOverride(36)[SNew(SImage).Image(&Art[Messages])]]
                + SHorizontalBox::Slot().FillWidth(1)
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()[Text(Notification->Title, 16)]
                    + SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)[Text(Notification->Body, 12, Muted)]
                ]
            ]
        ];
    }
    if (const FText Lead = GetDailyLeadLabel(); !Lead.IsEmpty())
    {
        Layout->AddSlot().AutoHeight().Padding(14, 40, 14, 0)
        [Action(Lead, FOnClicked::CreateLambda([this] { ShowDailyLead(); return FReply::Handled(); }))];
    }
    Layout->AddSlot().FillHeight(1);
    Layout->AddSlot().AutoHeight().Padding(14, 0, 14, 15)
    [
        Action(T(TEXT("열기")),
            FOnClicked::CreateSP(this, &SSHStoryPhone::GoHome))
    ];
    return Wallpaper(Layout);
}

TSharedRef<SWidget> SSHStoryPhone::Wallpaper(const TSharedRef<SWidget>& Content)
{
    const FName Sky = FurniturePlayer.IsValid() ? FurniturePlayer->GetCabinSky() : FName(TEXT("Lakeside"));
    const FSlateBrush* Picture = CabinPicture(Sky, TEXT("Skies"));
    const auto Layers = SNew(SOverlay);
    if (Picture)
    {
        Layers->AddSlot()
        [
            SNew(SScaleBox).Stretch(EStretch::ScaleToFill).Clipping(EWidgetClipping::ClipToBounds)
            [SNew(SImage).Image(Picture)]
        ];
        Layers->AddSlot()[SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .ColorAndOpacity(FLinearColor(1, 1, 1, 0.46f))];
    }
    Layers->AddSlot()[Content];
    return Layers;
}

TSharedRef<SWidget> SSHStoryPhone::AppTile(const TSharedRef<SWidget>& Icon, const FText& Label, EScreen Destination)
{
    return SNew(SButton).ButtonStyle(&NavigationSkin).ContentPadding(FMargin(3, 8)).HAlign(HAlign_Center)
        .OnClicked_Lambda([this, Destination]
        {
            Show(Destination);
            return FReply::Handled();
        })
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
            [SNew(SBox).WidthOverride(52).HeightOverride(52)[Icon]]
            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 7, 0, 0)[Text(Label, 12, SHGlass::White)]
        ];
}

TSharedRef<SWidget> SSHStoryPhone::BuildHome()
{
    const auto Apps = SNew(SHorizontalBox);
    if (!bFurnitureOnly)
    {
        Apps->AddSlot().AutoWidth().Padding(4, 0)[AppTile(SNew(SImage).Image(&Art[Messages]), T(TEXT("메시지")), EScreen::Inbox)];
    }
    if (!bFurnitureOnly || (!bCabinStay && StoryDay == 1 && !Entries(TEXT("Photo")).IsEmpty()))
    {
        Apps->AddSlot().AutoWidth().Padding(4, 0)[AppTile(SNew(SImage).Image(&Art[Gallery]), T(TEXT("사진")), EScreen::Album)];
    }
    if (!bFurnitureOnly || !Entries(TEXT("FurnitureMemo")).IsEmpty())
    {
        Apps->AddSlot().AutoWidth().Padding(4, 0)[AppTile(SNew(SImage).Image(&Art[Notes]), T(TEXT("메모")), EScreen::Notes)];
    }
    if (FurniturePlayer.IsValid() && !bStoryPreview)
    {
        static const FSlateRoundedBoxBrush AppBackground(SHInterface::Accent, 12.0f);
        const auto Icon = SNew(SBorder).BorderImage(&AppBackground).HAlign(HAlign_Center).VAlign(VAlign_Center)
            [SNew(SHandsetGlyph, EHandsetGlyph::Cabin)];
        Apps->AddSlot().AutoWidth().Padding(4, 0)[AppTile(Icon, T(TEXT("오두막 꾸미기")), EScreen::Shop)];
    }
    return Wallpaper(SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 58, 0, 3)
        [Text(FText::Format(T(bCabinStay ? TEXT("오두막 {0}일차") : TEXT("여행 {0}일차")), StoryDay), 17, Ink)]
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(STextBlock).Text(this, &SSHStoryPhone::ClockText).Font(SHInterface::KoreanFont(55)).ColorAndOpacity(Ink)]
        + SVerticalBox::Slot().FillHeight(1)
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(10, 0, 10, 16)
        [SHGlass::Panel(Apps, FMargin(12, 4))]);
}

const FSlateBrush* SSHStoryPhone::CabinPicture(FName Id, const TCHAR* Folder)
{
    auto& Picture = FurniturePictures.FindOrAdd(Id);
    if (!Picture.IsValid())
    {
        const FString Path = FPaths::ProjectContentDir() / TEXT("StillHere/UI/Phone") / Folder / (Id.ToString() + TEXT(".png"));
        if (FPaths::FileExists(Path)) { Picture.Reset(FImageUtils::ImportFileAsTexture2D(Path)); }
    }
    return Picture.IsValid() ? GetPhotoThumbnail(Id, *Picture.Get()) : nullptr;
}

TSharedRef<SWidget> SSHStoryPhone::BuildCabinPage(EScreen Tab)
{
    const auto Layout = Page(T(TEXT("오두막 꾸미기")));
    ASHPlayerCharacter* Player = FurniturePlayer.Get();
    if (!Player) { return Layout; }
    const bool bStorage = Tab == EScreen::Storage;
    const auto Tabs = SNew(SHorizontalBox);
    const TPair<EScreen, const TCHAR*> CabinTabs[] = {
        {EScreen::Shop, TEXT("가구")}, {EScreen::Storage, TEXT("보관함")},
        {EScreen::Finishes, TEXT("마감재")}, {EScreen::Sky, TEXT("하늘")}
    };
    for (const auto& [PageTab, Label] : CabinTabs)
    {
        Tabs->AddSlot().FillWidth(1).Padding(3, 0)
        [
            SNew(SButton).ButtonStyle(PageTab == Tab ? &SelectedSkin : &ButtonSkin).HAlign(HAlign_Center)
            .ContentPadding(FMargin(8, 8)).OnClicked_Lambda([this, Destination = PageTab] {
                FurnitureMessage = FText::GetEmpty();
                Show(Destination);
                return FReply::Handled();
            })[Text(T(Label), 15)]
        ];
    }
    Layout->AddSlot().AutoHeight().Padding(4, 0, 4, 8)[Tabs];
    if (Tab == EScreen::Finishes)
    {
        Layout->AddSlot().FillHeight(1)[BuildCabinFinishes()];
        return Layout;
    }
    const auto Balance = SNew(STextBlock).Font(SHInterface::KoreanFont(22)).ColorAndOpacity(Accent)
        .Text_Lambda([Weak = FurniturePlayer] { return FText::AsNumber(Weak.IsValid() ? Weak->GetRestPoints() : 0); });
    Layout->AddSlot().AutoHeight().Padding(8, 3, 8, 10)
    [SNew(SHorizontalBox)
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 9, 0)[Text(T(TEXT("쉼 포인트")), 14)]
        + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Balance]];
    if (Tab == EScreen::Sky)
    {
        const auto Skies = SNew(SScrollBox).Style(&ListStyle).ScrollBarStyle(&ScrollStyle).ScrollBarThickness(FVector2D(4, 4));
        Layout->AddSlot().FillHeight(1).Padding(6, 2)[Skies];
        for (const FSHCabinSky& Theme : SHCabinSky::Themes)
        {
            const bool bCurrent = Player->GetCabinSky() == Theme.Id;
            const bool bOwned = Player->OwnsCabinSky(Theme.Id);
            const auto Row = SNew(SHorizontalBox);
            if (const FSlateBrush* Image = CabinPicture(Theme.Id, TEXT("Skies")))
            {
                Row->AddSlot().AutoWidth().Padding(0, 0, 12, 0)
                [SNew(SBox).WidthOverride(114).HeightOverride(68)[SNew(SImage).Image(Image)]];
            }
            Row->AddSlot().FillWidth(1).VAlign(VAlign_Center)
            [SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight()[Text(T(Theme.Label), 17)]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 4)[Text(T(Theme.Description), 12, Muted, 190)]];
            const FText ActionLabel = bOwned ? T(bCurrent ? TEXT("사용 중") : TEXT("적용"))
                : FText::Format(SHLanguage::Text(TEXT("{0} P 구매")), FText::AsNumber(Theme.Price));
            Row->AddSlot().AutoWidth().VAlign(VAlign_Center)[Text(ActionLabel, 12, Accent)];
            Skies->AddSlot().Padding(0, 3)[SNew(SButton).ButtonStyle(bCurrent ? &SelectedSkin : &ButtonSkin)
                .IsEnabled_Lambda([Weak = FurniturePlayer, bOwned, Price = Theme.Price] {
                    return Weak.IsValid() && (bOwned || Weak->GetRestPoints() >= Price);
                })
                .ContentPadding(9).OnClicked_Lambda([this, Id = Theme.Id, bOwned] {
                    if (auto* Owner = FurniturePlayer.Get())
                    {
                        const bool bApplied = bOwned ? Owner->SetCabinSky(Id) : Owner->BuyAndApplyCabinSky(Id);
                        FurnitureMessage = bApplied ? FText::GetEmpty() : T(TEXT("하늘 설정을 저장할 수 없어요."));
                        Show(EScreen::Sky);
                    }
                    return FReply::Handled();
                })[Row]];
        }
        if (!FurnitureMessage.IsEmpty()) { Layout->AddSlot().AutoHeight()[Text(FurnitureMessage, 13, Accent)]; }
        return Layout;
    }
    const auto List = SNew(SScrollBox).Style(&ListStyle).ScrollBarStyle(&ScrollStyle).ScrollBarThickness(FVector2D(4, 4)).OnUserScrolled_Lambda([this, bStorage](float Offset) {
        if (!bStorage) { ShopOffset = Offset; }
    });
    Layout->AddSlot().FillHeight(1).Padding(4, 0)[List];
    const auto Rows = Player->GetFurnitureRows(bStorage);
    if (Rows.IsEmpty())
    {
        List->AddSlot().Padding(4, 16)[Text(T(bStorage ? TEXT("보관 중인 가구가 없어요. 배치 중 B를 누르면 여기에 보관돼요.") : TEXT("구매할 가구가 없어요.")), 15, Muted, 335)];
    }
    for (const FSHFurnitureRow& Row : Rows)
    {
        const auto Content = SNew(SHorizontalBox);
        if (const FSlateBrush* Picture = CabinPicture(Row.Product, TEXT("Furniture")))
        {
            Content->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)
            [SNew(SBox).WidthOverride(62).HeightOverride(62)[SNew(SImage).Image(Picture)]];
        }
        const FText Detail = bStorage
            ? FText::Format(SHLanguage::Text(TEXT("보관 중 {0}개")), FText::AsNumber(Row.Quantity))
            : FText::Format(NSLOCTEXT("SHHousing", "PointPrice", "{0} P"), FText::AsNumber(Row.Price));
        Content->AddSlot().FillWidth(1).VAlign(VAlign_Center)
        [SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()[Text(FText::FromString(Row.Label), 16)]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)[Text(
                FText::Format(T(TEXT("{0}   ·   배치 시 +{1}%")), Detail, Row.BonusPercent), 13, Muted)]];
        const auto Affordable = [Weak = FurniturePlayer, Price = Row.Price, bStorage] {
            return Weak.IsValid() && (bStorage || Weak->GetRestPoints() >= Price);
        };
        Content->AddSlot().AutoWidth().VAlign(VAlign_Center)
        [
            SNew(SButton).ButtonStyle(&SelectedSkin).ContentPadding(FMargin(10, 9)).IsEnabled_Lambda(Affordable)
            .OnClicked_Lambda([this, Id = Row.Id, bStorage] {
                ASHPlayerCharacter* Owner = FurniturePlayer.Get();
                if (!Owner) { return FReply::Handled(); }
                if (bStorage)
                {
                    if (Owner->TakeStoredFurniture(Id)) { return Close(); }
                    FurnitureMessage = T(TEXT("자리에서 일어나 실내의 빈 바닥을 바라보고 가구를 꺼내세요."));
                }
                else { FurnitureMessage = Owner->BuyFurniture(Id); }
                Show(bStorage ? EScreen::Storage : EScreen::Shop);
                return FReply::Handled();
            })[SNew(STextBlock).Font(SHInterface::KoreanFont(14)).ColorAndOpacity(Ink).Text_Lambda([bStorage, Affordable] {
                return T(bStorage ? TEXT("배치") : Affordable() ? TEXT("구매") : TEXT("포인트 부족"));
            })]
        ];
        List->AddSlot().Padding(4, 3)[SNew(SBorder).BorderImage(&Card).Padding(8)[Content]];
    }
    if (!bStorage)
    {
        List->SetScrollOffset(ShopOffset);
    }
    const FText Hint = bStorage ? T(TEXT("배치 중 Backspace를 누르면 보관함으로 돌아가요.")) : T(TEXT("구매한 가구는 보관함에서 꺼낼 수 있어요."));
    Layout->AddSlot().AutoHeight().Padding(8, 8, 8, 4)[Text(FurnitureMessage.IsEmpty() ? Hint : FurnitureMessage, 13, Muted, 370)];
    if (!bStorage && !Entries(TEXT("FurnitureMemo")).IsEmpty())
    {
        Layout->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(4, 0)
        [Action(T(TEXT("메모 보기")), FOnClicked::CreateLambda([this] {
            bNotesFromShop = true;
            Show(EScreen::Notes);
            return FReply::Handled();
        }))];
    }
    return Layout;
}

TSharedRef<SWidget> SSHStoryPhone::BuildCabinFinishes()
{
    const auto List = SNew(SScrollBox).Style(&ListStyle).ScrollBarStyle(&ScrollStyle).ScrollBarThickness(FVector2D(4, 4));
    for (const SHCabinFinishes::FGroup& Group : SHCabinFinishes::Groups)
    {
        List->AddSlot().Padding(8, 15, 8, 8)[Text(T(Group.Label), 19)];
        const auto Row = SNew(SHorizontalBox);
        const FName CurrentFinish = FurniturePlayer->GetCabinFinishForSurface(Group.Surface);
        for (const FSHCabinFinish& Finish : SHCabinFinishes::Options)
        {
            if (Finish.Surface != Group.Surface) { continue; }
            const bool bCurrent = Finish.Id == CurrentFinish;
            Row->AddSlot().FillWidth(1).Padding(3, 0)
            [
                SNew(SButton).ButtonStyle(bCurrent ? &SelectedSkin : &ButtonSkin)
                .HAlign(HAlign_Fill).ContentPadding(FMargin(8, 9)).OnClicked_Lambda([this, Id = Finish.Id]
                {
                    if (auto* Owner = FurniturePlayer.Get())
                    {
                        FurnitureMessage = Owner->SetCabinFinish(Id) ? FText::GetEmpty() : T(TEXT("마감재를 저장할 수 없어요."));
                        Show(EScreen::Finishes);
                    }
                    return FReply::Handled();
                })
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()
                    [
                        SNew(SBox).HeightOverride(57)
                        [
                            SNew(SBorder).BorderImage(&Card).BorderBackgroundColor(Finish.Swatch)
                        ]
                    ]
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 8, 0, 3)
                    [Text(T(Finish.Label), 14)]
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                    [Text(T(bCurrent ? TEXT("적용 중") : TEXT("적용")), 12, Accent)]
                ]
            ];
        }
        List->AddSlot().Padding(4, 0)[Row];
    }
    if (!FurnitureMessage.IsEmpty())
    {
        List->AddSlot().Padding(8, 12)[Text(FurnitureMessage, 13, Accent)];
    }
    return List;
}

TSharedRef<SWidget> SSHStoryPhone::BuildInbox()
{
    const TSharedRef<SVerticalBox> Layout = Page(T(TEXT("메시지")));
    if (const FSHStoryPhoneEntry* Mother = Entry(TEXT("MotherAlert")))
    {
        Layout->AddSlot().AutoHeight().Padding(4, 0, 4, 8)
        [Action(Mother->Title, FOnClicked::CreateLambda([this] { Show(EScreen::Mother); return FReply::Handled(); }))];
    }
    if (const FSHStoryPhoneEntry* Daughter = Entry(TEXT("DaughterAlert")))
    {
        Layout->AddSlot().AutoHeight().Padding(4, 0, 4, 8)
        [Action(Daughter->Title,
        FOnClicked::CreateLambda([this] { Show(EScreen::Daughter); return FReply::Handled(); }))];
    }
    return Layout;
}

TSharedRef<SWidget> SSHStoryPhone::BuildThread(bool bMother)
{
    const FSHStoryPhoneEntry* Contact = Entry(bMother ? TEXT("MotherAlert") : TEXT("DaughterAlert"));
    const TSharedRef<SVerticalBox> Layout = Page(Contact ? Contact->Title : T(TEXT("메시지")));
    const TSharedRef<SScrollBox> List = SNew(SScrollBox).Style(&ListStyle).ScrollBarStyle(&ScrollStyle).ScrollBarThickness(FVector2D(4, 4)).AnimateWheelScrolling(true);
    TSharedPtr<SWidget> LeadStart;
    bool bPreviousIncoming = false;
    auto Add = [this, &List, &LeadStart, &bPreviousIncoming, Contact](
        const FSHStoryPhoneEntry& Message, bool bLeadStart = false)
    {
        if (!Message.Date.IsEmpty())
        {
            const TSharedRef<SWidget> DateLabel = SNew(SBorder).BorderImage(&Card).Padding(FMargin(10, 4))
                [Text(Message.Date, 11, Muted)];
            List->AddSlot().HAlign(HAlign_Center).Padding(5, 12, 5, 8)
            [
                DateLabel
            ];
            if (bLeadStart) { LeadStart = DateLabel; }
            bPreviousIncoming = false;
        }
        if (!Message.bFromFather && !bPreviousIncoming && Contact)
        {
            List->AddSlot().HAlign(HAlign_Left).Padding(9, 5, 6, 1)[Text(Contact->Title, 11, Muted)];
        }
        bPreviousIncoming = !Message.bFromFather;
        const TSharedRef<SHorizontalBox> BubbleRow = SNew(SHorizontalBox);
        if (Message.bFromFather && !Message.Title.IsEmpty())
        {
            BubbleRow->AddSlot().AutoWidth().VAlign(VAlign_Bottom).Padding(0, 0, 6, 0)[Text(Message.Title, 12, Muted)];
        }
        BubbleRow->AddSlot().AutoWidth()
        [
            SNew(SBorder).BorderImage(Message.bFromFather ? &Outgoing : &Incoming).Padding(10)
            [SNew(STextBlock).Text(SHLanguage::Text(Message.Body)).Font(SHInterface::KoreanFont(16))
                .ColorAndOpacity(Ink).WrapTextAt(322.0f).LineHeightPercentage(1.23f)]
        ];
        if (!Message.bFromFather && !Message.Title.IsEmpty())
        {
            BubbleRow->AddSlot().AutoWidth().VAlign(VAlign_Bottom).Padding(6, 0, 0, 0)[Text(Message.Title, 12, Muted)];
        }
        List->AddSlot().HAlign(Message.bFromFather ? HAlign_Right : HAlign_Left).Padding(5, 3, 7, 3)
        [BubbleRow];
    };
    for (const FNamedEntry& Message : Entries(bMother ? TEXT("Mother") : TEXT("Daughter")))
    {
        const bool bLeadStart = bMother && ((StoryDay == 5 && Message.Key == FName(TEXT("FatherFlight")))
            || (StoryDay == 6 && Message.Key == FName(TEXT("FatherBeforeVisit"))));
        Add(*Message.Value, bLeadStart);
    }
    const bool bShowFinal = !bMother && Entry(TEXT("FinalMessage"));
    const FSHStoryPhoneEntry* Reply = bShowFinal ? Entry(TEXT("FinalReply")) : nullptr;
    if (const FSHStoryPhoneEntry* Final = bShowFinal ? Entry(TEXT("FinalMessage")) : nullptr)
    {
        Add(*Final);
        if ((bReplySent || bStoryPreview) && Reply) { Add(*Reply); }
    }
    Layout->AddSlot().FillHeight(1)[List];
    if (LeadStart)
    {
        List->ScrollDescendantIntoView(LeadStart, false, EDescendantScrollDestination::TopOrLeft);
    }
    else
    {
        List->ScrollToEnd();
    }
    if (Reply && !bReplySent && !bStoryPreview)
    {
        Layout->AddSlot().AutoHeight().Padding(4, 12, 4, 0)
        [Action(FText::Format(T(TEXT("보내기   ·   {0}")), SHLanguage::Text(Reply->Body)), FOnClicked::CreateLambda([this]
        {
            bReplySent = true;
            Show(EScreen::Daughter);
            return FReply::Handled();
        }))];
    }
    return Layout;
}

const FSlateBrush* SSHStoryPhone::GetPhotoThumbnail(FName Name, UTexture2D& Texture)
{
    TUniquePtr<FSlateBrush>& Thumbnail = PhotoThumbnails.FindOrAdd(Name);
    if (!Thumbnail)
    {
        Thumbnail = MakeUnique<FSlateBrush>();
        Thumbnail->SetResourceObject(&Texture);
        Thumbnail->DrawAs = ESlateBrushDrawType::Image;
        Thumbnail->SetImageSize(FVector2D(Texture.GetSizeX(), Texture.GetSizeY()));
    }
    return Thumbnail.Get();
}

TSharedRef<SWidget> SSHStoryPhone::BuildAlbum()
{
    const TSharedRef<SVerticalBox> Layout = Page(T(TEXT("사진")));
    const TSharedRef<SScrollBox> List = SNew(SScrollBox).Style(&ListStyle).ScrollBarStyle(&ScrollStyle).ScrollBarThickness(FVector2D(4, 4)).AnimateWheelScrolling(true);
    const TWeakPtr<SScrollBox> Album = List;
    TArray<FNamedEntry> Photos = Entries(TEXT("Photo"));
    Photos.StableSort([](const FNamedEntry& A, const FNamedEntry& B)
    {
        return A.Value->UnlockDay > B.Value->UnlockDay;
    });
    for (const FNamedEntry& EntryPair : Photos)
    {
        const FName RowName = EntryPair.Key;
        const FSHStoryPhoneEntry& Photo = *EntryPair.Value;
        if (!Photo.Image) { continue; }

        List->AddSlot().Padding(4, 0, 8, 8)
        [
            SNew(SButton).ButtonStyle(&ButtonSkin).ContentPadding(FMargin(8, 7))
            .HAlign(HAlign_Fill).VAlign(VAlign_Center)
            .OnClicked_Lambda([this, RowName, Album]
            {
                if (const TSharedPtr<SScrollBox> Source = Album.Pin())
                {
                    AlbumPhotoScrollOffset = Source->GetScrollOffset();
                }
                ActivePhoto = RowName;
                Show(EScreen::Photo);
                return FReply::Handled();
            })
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)
                [
                    SNew(SBox).WidthOverride(56).HeightOverride(42)
                    [
                        SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
                        [SNew(SImage).Image(GetPhotoThumbnail(RowName, *Photo.Image))]
                    ]
                ]
                + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()[Text(Photo.Title, 15)]
                    + SVerticalBox::Slot().AutoHeight().Padding(0, 3, 0, 0)[Text(Photo.Date, 12, Muted)]
                ]
            ]
        ];
    }
    Layout->AddSlot().FillHeight(1)[List];
    if (AlbumPhotoScrollOffset.IsSet())
    {
        List->SetScrollOffset(AlbumPhotoScrollOffset.GetValue());
        AlbumPhotoScrollOffset.Reset();
    }
    return Layout;
}

TSharedRef<SWidget> SSHStoryPhone::BuildPhoto()
{
    const FSHStoryPhoneEntry* Photo = Entry(ActivePhoto);
    if (!Photo || !Photo->Image) { return BuildAlbum(); }
    if (bStoryPreview || !SeenPhotos.Contains(ActivePhoto))
    {
        if (!bStoryPreview) { SeenPhotos.Add(ActivePhoto); }
        Narration->SetLine(SHLanguage::Text(Photo->Caption));
        PhotoCaptionRemaining = 4.0f;
    }
    PhotoArt.SetResourceObject(Photo->Image);
    PhotoArt.DrawAs = ESlateBrushDrawType::Image;
    PhotoArt.SetImageSize(FVector2D(Photo->Image->GetSizeX(), Photo->Image->GetSizeY()));
    const TSharedRef<SVerticalBox> Layout = Page(Photo->Title);
    Layout->AddSlot().FillHeight(1).Padding(5, 7, 5, 9)
    [
        SNew(SButton).ButtonStyle(&ButtonSkin).ContentPadding(5)
        .HAlign(HAlign_Fill).VAlign(VAlign_Fill).OnClicked(this, &SSHStoryPhone::EnlargePhoto)
        [
            SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
            [SNew(SImage).Image(&PhotoArt)]
        ]
    ];
    Layout->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 2, 0, 9)
    [Text(Photo->Date, 13, Muted)];
    Layout->AddSlot().AutoHeight().Padding(5, 0, 5, 5)
    [Action(T(TEXT("크게 보기")), FOnClicked::CreateSP(this, &SSHStoryPhone::EnlargePhoto))];
    return Layout;
}

FReply SSHStoryPhone::EnlargePhoto()
{
    EnlargedPhoto->SetContent(
        SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
        .BorderBackgroundColor(FLinearColor(0.94f, 0.96f, 0.96f, 0.98f)).Padding(0)
        [
            SNew(SConstraintCanvas)
            + SConstraintCanvas::Slot()
            .Anchors(FAnchors(0.04f, 0.04f, 0.96f, 0.89f)).Offset(FMargin(0))
            [
                SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
                [SNew(SImage).Image(&PhotoArt)]
            ]
            + SConstraintCanvas::Slot()
            .Anchors(FAnchors(0.5f, 0.945f)).Alignment(FVector2D(0.5, 0.5)).Offset(FMargin(0)).AutoSize(true)
            [Action(T(TEXT("사진 닫기")), FOnClicked::CreateSP(this, &SSHStoryPhone::CloseEnlargedPhoto))]
        ]);
    bPhotoEnlarged = true;
    return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::SetDirectly);
}

FReply SSHStoryPhone::CloseEnlargedPhoto()
{
    bPhotoEnlarged = false;
    EnlargedPhoto->SetContent(SNullWidget::NullWidget);
    return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::SetDirectly);
}

TSharedRef<SWidget> SSHStoryPhone::BuildNotes()
{
    const TSharedRef<SVerticalBox> Layout = Page(T(TEXT("메모")));
    const TSharedRef<SScrollBox> List = SNew(SScrollBox).Style(&ListStyle).ScrollBarStyle(&ScrollStyle).ScrollBarThickness(FVector2D(4, 4)).AnimateWheelScrolling(true);
    TArray<FNamedEntry> Memos = Entries(TEXT("FurnitureMemo"));
    if (!bFurnitureOnly)
    {
        TArray<FNamedEntry> StoryMemos = Entries(TEXT("Memo"));
        StoryMemos.StableSort([](const FNamedEntry& A, const FNamedEntry& B)
        {
            return A.Value->UnlockDay > B.Value->UnlockDay;
        });
        Memos.Append(StoryMemos);
    }
    for (const FNamedEntry& Memo : Memos)
    {
        List->AddSlot().Padding(4, 0, 8, 8)
        [
            SNew(SButton).ButtonStyle(&ButtonSkin).ContentPadding(FMargin(14, 9)).HAlign(HAlign_Fill)
            .OnClicked_Lambda([this, Name = Memo.Key]
            {
                ActiveMemo = Name;
                Show(EScreen::Memo);
                return FReply::Handled();
            })
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight()[Text(Memo.Value->Title, 15)]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)[Text(Memo.Value->Date, 11, Muted)]
            ]
        ];
    }
    Layout->AddSlot().FillHeight(1)[List];
    return Layout;
}

TSharedRef<SWidget> SSHStoryPhone::BuildMemo()
{
    const FSHStoryPhoneEntry* Memo = Entry(ActiveMemo);
    if (!Memo) { return BuildNotes(); }
    const TSharedRef<SVerticalBox> Layout = Page(Memo->Title);
    Layout->AddSlot().FillHeight(1)
    [
        SNew(SScrollBox).Style(&ListStyle).ScrollBarStyle(&ScrollStyle).ScrollBarThickness(FVector2D(4, 4)).AnimateWheelScrolling(true)
        + SScrollBox::Slot().Padding(10, 6, 10, 5)[Text(Memo->Date, 12, Muted)]
        + SScrollBox::Slot().Padding(10, 8, 10, 8)[Text(Memo->Body, 16, Ink, TextWidth)]
    ];
    return Layout;
}
