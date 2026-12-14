#include "SHStoryPhone.h"
#include "SHStoryPhoneData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/DataTable.h"
#include "Engine/TextureRenderTarget2D.h"
#include "SHPlayerCharacter.h"
#include "Misc/AutomationTest.h"
#include "Slate/WidgetRenderer.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    bool HasText(SWidget& Widget, const FString& Fragment, bool bExact = false)
    {
        if (Widget.GetType() == TEXT("STextBlock"))
        {
            const FString Value = static_cast<const STextBlock&>(Widget).GetText().BuildSourceString();
            if (bExact ? Value == Fragment : Value.Contains(Fragment)) { return true; }
        }
        FChildren* Children = Widget.GetChildren();
        for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
        {
            if (HasText(Children->GetChildAt(Index).Get(), Fragment, bExact)) { return true; }
        }
        return false;
    }

    TSharedPtr<SButton> FindButton(const TSharedRef<SWidget>& Widget, const FString& Label, bool bExact = false, bool bLast = false)
    {
        if (Widget->GetType() == TEXT("SButton") && HasText(Widget.Get(), Label, bExact))
        {
            return StaticCastSharedRef<SButton>(Widget);
        }
        FChildren* Children = Widget->GetChildren();
        for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
        {
            const int32 ChildIndex = bLast ? Children->Num() - 1 - Index : Index;
            if (TSharedPtr<SButton> Button = FindButton(Children->GetChildAt(ChildIndex), Label, bExact, bLast)) { return Button; }
        }
        return nullptr;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSHStoryPhoneRevealTest, "StillHere.Story.PhoneReveal",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSHStoryPhoneRevealTest::RunTest(const FString& Parameters)
{
    const UDataTable* Story = LoadObject<UDataTable>(nullptr,
        TEXT("/Game/StillHere/Story/Data/DT_SH_StoryPhone.DT_SH_StoryPhone"));
    if (!TestNotNull(TEXT("Story data table"), Story)) { return false; }
    for (const FName AlertName : { FName(TEXT("DaughterAlert")), FName(TEXT("MotherAlert")) })
    {
        const FSHStoryPhoneEntry* Alert = Story->FindRow<FSHStoryPhoneEntry>(AlertName, TEXT("PhoneReveal"), false);
        TestTrue(TEXT("Alert narration is stored in the story table"), Alert && !Alert->Caption.IsEmpty());
    }

    const TArray<UTexture2D*> NoIcons;
    TSharedRef<SSHStoryPhone> Phone = SNew(SSHStoryPhone, NoIcons, Story);
    auto Click = [this, &Phone](const TCHAR* Label, bool bLast = false)
    {
        TSharedPtr<SButton> Button = FindButton(Phone, Label, true, bLast);
        if (!Button) { Button = FindButton(Phone, Label, false, bLast); }
        if (!TestTrue(FString::Printf(TEXT("Button: %s"), Label), Button.IsValid())) { return; }
        Button->SimulateClick();
    };

    Phone->SetFurniturePlayer(GetMutableDefault<ASHPlayerCharacter>());
    Phone->OpenFurniture(1, 660, true, false);
    TestFalse(TEXT("Day one keeps family messages locked"), FindButton(Phone, TEXT("메시지"), true).IsValid());
    TestTrue(TEXT("Day one keeps cabin decorating accessible"), FindButton(Phone, TEXT("오두막 꾸미기"), true).IsValid());
    Click(TEXT("사진"));
    TestFalse(TEXT("Day one keeps later photos locked"), FindButton(Phone, TEXT("바닷가에서")).IsValid());
    Click(TEXT("일요일 아침"));
    TestTrue(TEXT("Day one family photo carries its story caption"), HasText(Phone.Get(), TEXT("금 간 컵")));

    Phone = SNew(SSHStoryPhone, NoIcons, Story);
    Phone->Open(1, 660, true);
    Click(TEXT("사진"));
    Click(TEXT("떠나던 날 아침"));
    TestTrue(TEXT("Preview includes the last morning photo"), HasText(Phone.Get(), TEXT("종이배는")));
    TestFalse(TEXT("Preview keeps the cabin memory locked"), Phone->HasSeenCabinMorningPhoto());
    Click(TEXT("크게 보기"));
    TestTrue(TEXT("The photo can be expanded"), FindButton(Phone, TEXT("사진 닫기")).IsValid());
    Click(TEXT("사진 닫기"));
    TestFalse(TEXT("Closing the overlay returns to the photo"), FindButton(Phone, TEXT("사진 닫기")).IsValid());
    TestTrue(TEXT("Photo remains available after zoom"), FindButton(Phone, TEXT("크게 보기")).IsValid());
    Click(TEXT("뒤로"));
    Click(TEXT("뒤로"));
    Click(TEXT("메시지"));
    Click(TEXT("서윤"), true);
    TestTrue(TEXT("Preview includes both parts of the last exchange"), HasText(Phone.Get(), TEXT("저 때문에"))
        && HasText(Phone.Get(), TEXT("네 잘못은 하나도 없어.")));
    TestFalse(TEXT("Preview does not send the reply"), Phone->HasReply() || FindButton(Phone, TEXT("보내기")).IsValid());

    Phone->Open(2, 599);
    TestTrue(TEXT("Day two starts with the sender on the lock screen"), HasText(Phone.Get(), TEXT("서윤")));
    TestFalse(TEXT("The lock screen keeps chat private"), HasText(Phone.Get(), TEXT("지금 통화돼요")));
    TestTrue(TEXT("The phone lock screen does not read the thread"),
        Phone->GetActiveThreadLead().IsNone() && !Phone->HasReadDaughterCall());
    Click(TEXT("서윤"));
    TestTrue(TEXT("Day two shows the new messages beside an old exchange"),
        HasText(Phone.Get(), TEXT("지금 통화돼요")) && HasText(Phone.Get(), TEXT("급한 건 아니에요. 시간 되실 때요."))
        && HasText(Phone.Get(), TEXT("생일 축하해")));
    TestTrue(TEXT("The daughter reaction becomes available in the actual conversation"),
        Phone->GetActiveThreadLead() == FName(TEXT("DaughterCall")) && Phone->HasReadDaughterCall());
    TestFalse(TEXT("The final question stays hidden on day two"), HasText(Phone.Get(), TEXT("저 때문에")));
    TestFalse(TEXT("The conversation has no gallery or notes shortcut"),
        FindButton(Phone, TEXT("사진"), true).IsValid() || FindButton(Phone, TEXT("메모"), true).IsValid());
    Click(TEXT("뒤로"));
    Click(TEXT("메모"));
    TestTrue(TEXT("Two personal notes are available immediately"),
        FindButton(Phone, TEXT("달걀")).IsValid() && FindButton(Phone, TEXT("빨래")).IsValid());
    TestFalse(TEXT("Later diary entries stay hidden"), FindButton(Phone, TEXT("주차비")).IsValid());
    Click(TEXT("빨래"));
    TestTrue(TEXT("A note opens in full"), HasText(Phone.Get(), TEXT("남색 양말 한 짝")));
    Click(TEXT("뒤로"));
    Click(TEXT("뒤로"));
    TestTrue(TEXT("Back from notes returns home"), FindButton(Phone, TEXT("메시지"), true).IsValid());
    Click(TEXT("사진"));
    TestTrue(TEXT("The opening album has a family photo"), FindButton(Phone, TEXT("일요일 아침")).IsValid());
    TestFalse(TEXT("The dock photo stays locked until day three"), FindButton(Phone, TEXT("바닷가에서")).IsValid());

    Phone->Open(3, 529);
    Click(TEXT("열기"));
    TestTrue(TEXT("Day three provides both current and earlier money messages"),
        HasText(Phone.Get(), TEXT("이번 달 돈")) && HasText(Phone.Get(), TEXT("등록금은 금요일"))
        && HasText(Phone.Get(), TEXT("전화할 거면 시간 먼저 말해 줘")));
    TestFalse(TEXT("The conversation has no family photo button"), FindButton(Phone, TEXT("일요일 아침")).IsValid());
    Click(TEXT("뒤로"));
    Click(TEXT("사진"));
    Click(TEXT("일요일 아침"));
    TestTrue(TEXT("An existing photo opens from the gallery"), HasText(Phone.Get(), TEXT("금 간 컵")));
    Click(TEXT("뒤로"));
    TestTrue(TEXT("Back from a photo returns to the gallery"), FindButton(Phone, TEXT("일요일 아침")).IsValid());
    Click(TEXT("바닷가에서"));
    TestTrue(TEXT("The dock photo still activates its memory"), Phone->HasSeenFamilyPhoto());
    Click(TEXT("뒤로"));
    Click(TEXT("바닷가에서"));
    TestFalse(TEXT("Reopening the photo does not repeat the caption"), HasText(Phone.Get(), TEXT("내 가족")));

    Phone->Open(4, 500);
    Click(TEXT("열기"));
    Click(TEXT("사진"));
    TestTrue(TEXT("The overseas move photo appears on day four"), FindButton(Phone, TEXT("이사하고 첫 아침")).IsValid());
    TestFalse(TEXT("The first ticket remains hidden until day five"), FindButton(Phone, TEXT("전자 항공권")).IsValid());

    Phone->Open(5, 450);
    TestTrue(TEXT("Day five opens directly on the travel conversation"),
        HasText(Phone.Get(), TEXT("표 끊었어")) && HasText(Phone.Get(), TEXT("막내 운동화")));
    TestFalse(TEXT("The conversation has no ticket button"), FindButton(Phone, TEXT("전자 항공권")).IsValid());
    Click(TEXT("뒤로"));
    Click(TEXT("뒤로"));
    Click(TEXT("사진"));
    TestFalse(TEXT("The visit photographs and changed flight are still hidden"),
        FindButton(Phone, TEXT("예약 변경 확인")).IsValid() || FindButton(Phone, TEXT("현관 앞에서")).IsValid());
    Click(TEXT("전자 항공권"));
    Click(TEXT("크게 보기"));
    TestTrue(TEXT("The ticket also supports zoom"), FindButton(Phone, TEXT("사진 닫기")).IsValid());
    Click(TEXT("사진 닫기"));
    Click(TEXT("뒤로"));
    TestTrue(TEXT("Back from a ticket returns to the gallery"), FindButton(Phone, TEXT("전자 항공권")).IsValid());

    Phone->Open(6, 359);
    TestTrue(TEXT("Day six reveals the visit timing and exchange"),
        HasText(Phone.Get(), TEXT("동네에 도착했어")) && HasText(Phone.Get(), TEXT("그 사람 아빠")));
    TestFalse(TEXT("The conversation has no visit photo or changed flight buttons"),
        FindButton(Phone, TEXT("현관 앞에서")).IsValid() || FindButton(Phone, TEXT("예약 변경 확인")).IsValid());
    Click(TEXT("뒤로"));
    Click(TEXT("뒤로"));
    Click(TEXT("사진"));
    TestTrue(TEXT("The gallery includes the visit photo and changed flight"),
        FindButton(Phone, TEXT("현관 앞에서")).IsValid() && FindButton(Phone, TEXT("예약 변경 확인")).IsValid());
    Click(TEXT("뒤로"));
    Click(TEXT("메모"));
    TestTrue(TEXT("The visit also unlocks two unrelated-looking observations"),
        FindButton(Phone, TEXT("복도 불")).IsValid() && FindButton(Phone, TEXT("충전기")).IsValid());
    TestFalse(TEXT("The cabin reservation note still belongs to day seven"), FindButton(Phone, TEXT("전화 한 통")).IsValid());

    Phone->Open(7, 269);
    TestTrue(TEXT("The full message unlocks on day seven and refers back to the call request"),
        HasText(Phone.Get(), TEXT("저 때문에")) && HasText(Phone.Get(), TEXT("저번에 통화하자고 한 건"))
        && Phone->GetActiveThreadLead() == FName(TEXT("FinalMessage")));
    TestTrue(TEXT("The last reply is available without reading a memo"), FindButton(Phone, TEXT("보내기")).IsValid());
    Click(TEXT("뒤로"));
    Click(TEXT("뒤로"));
    Click(TEXT("사진"));
    TestTrue(TEXT("The last gallery includes the room reservation"), FindButton(Phone, TEXT("숙소 예약 확인")).IsValid());
    Click(TEXT("떠나던 날 아침"));
    TestTrue(TEXT("Opening the cabin photo activates the room memory"), Phone->HasSeenCabinMorningPhoto());
    Click(TEXT("뒤로"));
    Click(TEXT("뒤로"));
    Click(TEXT("메시지"));
    Click(TEXT("서윤"), true);
    Click(TEXT("보내기"));
    TestTrue(TEXT("The reply still unlocks the ending"), Phone->HasReply());
    TestFalse(TEXT("The reply can be sent once"), FindButton(Phone, TEXT("보내기")).IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSHPhoneFirstPaintTest, "StillHere.Story.PhoneFirstPaint",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)

bool FSHPhoneFirstPaintTest::RunTest(const FString& Parameters)
{
    const TArray<UTexture2D*> Icons;
    const auto Phone = SNew(SSHStoryPhone, Icons, nullptr);
    Phone->Open(1, 660);
    FWidgetRenderer Renderer;
    for (const FIntPoint Size : { FIntPoint(1280, 900), FIntPoint(640, 420), FIntPoint(360, 640) })
    {
        const FVector2D DrawSize(Size.X, Size.Y);
        UTextureRenderTarget2D* Target = Renderer.DrawWidget(Phone, DrawSize);
        if (!TestNotNull(TEXT("Phone render target"), Target)) { return false; }
        FTextureRenderTargetResource* Resource = Target->GameThread_GetRenderTargetResource();
        TArray<FColor> First, Second;
        if (!Resource->ReadPixels(First)) { AddError(TEXT("Could not read first phone paint")); return false; }
        Renderer.DrawWidget(Target, Phone, DrawSize, 0.0f);
        if (!Resource->ReadPixels(Second)) { AddError(TEXT("Could not read second phone paint")); return false; }

        const FString Viewport = Size.ToString();
        TestTrue(TEXT("Stable phone pixels at ") + Viewport, First == Second);
        // The rim is brighter than the dimmed background. Both ends must be inside the viewport.
        int32 Top = Size.Y, Bottom = -1;
        for (int32 Y = 0; Y < Size.Y; ++Y)
        {
            if (First[Y * Size.X + Size.X / 2].R > 35) { Top = FMath::Min(Top, Y); Bottom = Y; }
        }
        TestTrue(TEXT("Complete handset on first paint at ") + Viewport,
            Top >= 9 && Bottom <= Size.Y - 15 && Bottom - Top > Size.Y / 2);
    }
    Phone->SetFurniturePlayer(GetMutableDefault<ASHPlayerCharacter>());
    Phone->OpenFurniture(1, 660, true, true);
    const auto SkyTab = FindButton(Phone, TEXT("하늘"), true);
    if (!TestTrue(TEXT("Sky is accessible from the shop"), SkyTab.IsValid())) { return false; }
    SkyTab->SimulateClick();
    for (const TCHAR* Label : {TEXT("호숫가"), TEXT("살구빛 수평선"), TEXT("물안개"), TEXT("별무리")})
    {
        TestTrue(FString(TEXT("Selectable sky: ")) + Label, FindButton(Phone, Label, true).IsValid());
    }
    const FVector2D CompactSize(640, 420);
    UTextureRenderTarget2D* Target = Renderer.DrawWidget(Phone, CompactSize);
    if (!TestNotNull(TEXT("Sky picker render target"), Target)) { return false; }
    auto* Resource = Target->GameThread_GetRenderTargetResource();
    TArray<FColor> First, Second;
    if (!Resource->ReadPixels(First)) { AddError(TEXT("Could not read first sky picker paint")); return false; }
    Renderer.DrawWidget(Target, Phone, CompactSize, 0.0f);
    TestTrue(TEXT("Sky previews and layout are ready on first paint"),
        Resource->ReadPixels(Second) && First == Second);
    auto FindHome = [](auto&& Self, const TSharedRef<SWidget>& Widget) -> TSharedPtr<SButton>
    {
        if (Widget->GetTag() == TEXT("PhoneHome") && Widget->GetType() == TEXT("SButton")) { return StaticCastSharedRef<SButton>(Widget); }
        FChildren* Children = Widget->GetChildren();
        for (int32 I = 0; Children && I < Children->Num(); ++I)
        {
            if (auto Result = Self(Self, Children->GetChildAt(I))) { return Result; }
        }
        return nullptr;
    };
    const auto HomeButton = FindHome(FindHome, Phone);
    if (!TestTrue(TEXT("Handset has a home indicator"), HomeButton.IsValid())) { return false; }
    HomeButton->SimulateClick();
    TestFalse(TEXT("Day one home keeps story apps locked"), FindButton(Phone, TEXT("메시지"), true).IsValid());
    const auto CabinApp = FindButton(Phone, TEXT("오두막 꾸미기"), true);
    if (!TestTrue(TEXT("Home indicator opens the launcher with the cabin app"), CabinApp.IsValid())) { return false; }
    CabinApp->SimulateClick();
    TestTrue(TEXT("Cabin app reopens the shop"), FindButton(Phone, TEXT("보관함"), true).IsValid());
    return true;
}

#endif
