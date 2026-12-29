#include "TCStyle.h"
#include "TCCatalog.h"
#include "TCFx.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/Text/STextBlock.h"
#include "Rendering/DrawElements.h"

namespace TCS
{
	FSlateFontInfo Font(int32 Size, bool bBold) { return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size); }

	const FSlateBrush* Box(const FLinearColor& C, float R, const FLinearColor& O, float W)
	{
		static TMap<uint32, TSharedPtr<FSlateBrush>> M;
		const uint32 K = HashCombine(HashCombine(GetTypeHash(C), GetTypeHash(R)), HashCombine(GetTypeHash(O), GetTypeHash(W)));
		TSharedPtr<FSlateBrush>& B = M.FindOrAdd(K);
		if (!B) B = MakeShared<FSlateRoundedBoxBrush>(C, R, O, W);
		return B.Get();
	}
	const FSlateBrush* White1() { return FCoreStyle::Get().GetBrush("WhiteBrush"); }

	static const FSlateBrush* FromTexture(FName Key, UTexture2D* T)
	{
		static TMap<FName, TSharedPtr<FSlateBrush>> M;
		TSharedPtr<FSlateBrush>& B = M.FindOrAdd(Key);
		if (!B)
		{
			B = MakeShared<FSlateBrush>();
			if (T)
			{
				T->AddToRoot();
				B->SetResourceObject(T);
				B->ImageSize = FVector2D(T->GetSizeX(), T->GetSizeY());
				B->DrawAs = ESlateBrushDrawType::Image;
			}
			else B->DrawAs = ESlateBrushDrawType::NoDrawType;
		}
		return B.Get();
	}
	const FSlateBrush* Icon(FName Id) { return FromTexture(FName(*(TEXT("icon_") + Id.ToString())), TCCat::Icon(Id)); }
	const FSlateBrush* Texture(const FString& Path)
	{
		FString N;
		Path.Split(TEXT("/"), nullptr, &N, ESearchCase::CaseSensitive, ESearchDir::FromEnd);
		return FromTexture(*Path, LoadObject<UTexture2D>(nullptr, *(Path + TEXT(".") + N)));
	}

	static FButtonStyle Make(const FLinearColor& N, const FLinearColor& H, const FLinearColor& P, const FLinearColor& O)
	{
		FButtonStyle S;
		S.SetNormal(FSlateRoundedBoxBrush(N, 5.f, O, 1.f));
		S.SetHovered(FSlateRoundedBoxBrush(H, 5.f, Accent, 1.f));
		S.SetPressed(FSlateRoundedBoxBrush(P, 5.f, Accent, 1.f));
		S.SetDisabled(FSlateRoundedBoxBrush(FLinearColor(.03f, .035f, .04f, .7f), 5.f, FLinearColor(.06f, .07f, .08f), 1.f));
		S.SetNormalForeground(White);
		S.SetHoveredForeground(FLinearColor::White);
		S.SetPressedForeground(FLinearColor::White);
		S.SetDisabledForeground(FLinearColor(.25f, .29f, .31f));
		S.SetNormalPadding(FMargin(10, 5));
		S.SetPressedPadding(FMargin(10, 6, 10, 4));
		return S;
	}
	const FButtonStyle& Button() { static const FButtonStyle S = Make(FLinearColor(.06f, .08f, .095f, .96f), FLinearColor(.06f, .20f, .20f, .98f), FLinearColor(.05f, .30f, .28f, 1.f), Line); return S; }
	const FButtonStyle& Primary() { static const FButtonStyle S = Make(FLinearColor(.02f, .30f, .28f, .98f), FLinearColor(.03f, .46f, .42f, 1.f), FLinearColor(.02f, .56f, .52f, 1.f), FLinearColor(.06f, .52f, .48f)); return S; }
	const FButtonStyle& Ghost() { static const FButtonStyle S = Make(FLinearColor(0, 0, 0, 0), FLinearColor(.06f, .14f, .15f, .8f), FLinearColor(.05f, .22f, .21f, .9f), FLinearColor(0, 0, 0, 0)); return S; }
	const FButtonStyle& Danger() { static const FButtonStyle S = Make(FLinearColor(.24f, .035f, .02f, .97f), FLinearColor(.46f, .06f, .035f, 1.f), FLinearColor(.62f, .08f, .05f, 1.f), FLinearColor(.5f, .10f, .06f)); return S; }

	const FEditableTextBoxStyle& Edit()
	{
		static FEditableTextBoxStyle S = []
		{
			FEditableTextBoxStyle Q = FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
			Q.SetBackgroundImageNormal(FSlateRoundedBoxBrush(FLinearColor(.012f, .017f, .021f, 1.f), 5.f, Line, 1.f));
			Q.SetBackgroundImageHovered(FSlateRoundedBoxBrush(FLinearColor(.016f, .024f, .028f, 1.f), 5.f, Line, 1.f));
			Q.SetBackgroundImageFocused(FSlateRoundedBoxBrush(FLinearColor(.016f, .024f, .028f, 1.f), 5.f, Accent, 1.f));
			Q.SetBackgroundImageReadOnly(FSlateRoundedBoxBrush(FLinearColor(.012f, .017f, .021f, 1.f), 5.f, Line, 1.f));
			Q.SetForegroundColor(White);
			Q.SetFocusedForegroundColor(FLinearColor::White);
			Q.SetPadding(FMargin(10, 7));
			Q.SetFont(Font(13));
			return Q;
		}();
		return S;
	}
	const FCheckBoxStyle& Check()
	{
		static const FCheckBoxStyle S = []
		{
			FCheckBoxStyle Q;
			const FVector2f Sz(16, 16);
			Q.SetCheckBoxType(ESlateCheckBoxType::CheckBox);
			Q.SetUncheckedImage(FSlateRoundedBoxBrush(FLinearColor(.02f, .028f, .033f), 4.f, Line, 1.f, Sz));
			Q.SetUncheckedHoveredImage(FSlateRoundedBoxBrush(FLinearColor(.05f, .10f, .10f), 4.f, Accent, 1.f, Sz));
			Q.SetUncheckedPressedImage(FSlateRoundedBoxBrush(FLinearColor(.05f, .16f, .15f), 4.f, Accent, 1.f, Sz));
			Q.SetCheckedImage(FSlateRoundedBoxBrush(Accent, 4.f, FLinearColor(.4f, 1.f, .95f), 1.f, Sz));
			Q.SetCheckedHoveredImage(FSlateRoundedBoxBrush(FLinearColor(.2f, .9f, .85f), 4.f, FLinearColor::White, 1.f, Sz));
			Q.SetCheckedPressedImage(FSlateRoundedBoxBrush(FLinearColor(.08f, .6f, .56f), 4.f, FLinearColor::White, 1.f, Sz));
			return Q;
		}();
		return S;
	}
	const FSliderStyle& Slider()
	{
		static const FSliderStyle S = []
		{
			FSliderStyle Q;
			const FVector2f Sz(14, 14);
			Q.SetNormalBarImage(FSlateRoundedBoxBrush(FLinearColor(.08f, .11f, .13f), 2.f));
			Q.SetHoveredBarImage(FSlateRoundedBoxBrush(FLinearColor(.10f, .16f, .17f), 2.f));
			Q.SetDisabledBarImage(FSlateRoundedBoxBrush(FLinearColor(.04f, .05f, .06f), 2.f));
			Q.SetNormalThumbImage(FSlateRoundedBoxBrush(Accent, 7.f, FLinearColor::Transparent, 0.f, Sz));
			Q.SetHoveredThumbImage(FSlateRoundedBoxBrush(FLinearColor(.3f, .95f, .9f), 7.f, FLinearColor::Transparent, 0.f, Sz));
			Q.SetDisabledThumbImage(FSlateRoundedBoxBrush(FLinearColor(.2f, .2f, .2f), 7.f, FLinearColor::Transparent, 0.f, Sz));
			Q.SetBarThickness(4.f);
			return Q;
		}();
		return S;
	}
	const FScrollBarStyle& Scroll() { return FCoreStyle::Get().GetWidgetStyle<FScrollBarStyle>("ScrollBar"); }

	TSharedRef<SWidget> Text(const FString& S, int32 Size, const FLinearColor& C, bool bBold, bool bWrap)
	{
		return SNew(STextBlock).Text(FText::FromString(S)).Font(Font(Size, bBold)).ColorAndOpacity(C).AutoWrapText(bWrap);
	}
	TSharedRef<SWidget> Live(TFunction<FString()> F, int32 Size, const FLinearColor& C, bool bBold)
	{
		return SNew(STextBlock).Text_Lambda([F] { return FText::FromString(F()); }).Font(Font(Size, bBold)).ColorAndOpacity(C);
	}
	TSharedRef<SWidget> LiveColor(TFunction<FString()> F, TFunction<FLinearColor()> C, int32 Size, bool bBold)
	{
		return SNew(STextBlock).Text_Lambda([F] { return FText::FromString(F()); }).Font(Font(Size, bBold)).ColorAndOpacity_Lambda([C] { return FSlateColor(C()); });
	}

	class SBarW : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SBarW) {} SLATE_END_ARGS()
		void Construct(const FArguments&, TFunction<float()> InF, TFunction<FLinearColor()> InC, float InH, float InW) { F = InF; C = InC; H = InH; W = InW; SetCanTick(false); }
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(W > 0 ? W : 40.f, H); }
		virtual int32 OnPaint(const FPaintArgs& A, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 L, const FWidgetStyle& S, bool bEn) const override
		{
			const FVector2D Z = G.GetLocalSize();
			const float V = FMath::Clamp(F(), 0.f, 1.f);
			const FSlateBrush* Bg = Box(FLinearColor::White, 2.f);
			FSlateDrawElement::MakeBox(Out, L, G.ToPaintGeometry(), Bg, ESlateDrawEffect::None, FLinearColor(.02f, .028f, .033f, .95f));
			if (V > .005f) FSlateDrawElement::MakeBox(Out, L + 1, G.ToPaintGeometry(FVector2D(FMath::Max(2.0, Z.X * V), Z.Y), FSlateLayoutTransform()), White1(), ESlateDrawEffect::None, C());
			return L + 1;
		}
	private:
		TFunction<float()> F;
		TFunction<FLinearColor()> C;
		float H = 6.f, W = 0.f;
	};
	TSharedRef<SWidget> Bar(TFunction<float()> F, TFunction<FLinearColor()> C, float H, float W) { return SNew(SBarW, F, C, H, W); }

	void Sound(FName N)
	{
		if (GEngine && GEngine->GameViewport) if (UTCFx* Fx = UTCFx::Get(GEngine->GameViewport->GetWorld())) Fx->Play2D(N, .3f);
	}

	TSharedRef<SWidget> Btn(const FString& S, TFunction<void()> F, const FButtonStyle* Style, int32 Size, TFunction<bool()> En, const FString& Tip)
	{
		TSharedRef<SButton> B = SNew(SButton).ButtonStyle(Style ? Style : &Button()).HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(4, 2)).IsFocusable(false)
			.OnClicked_Lambda([F] { Sound(); F(); return FReply::Handled(); })
			[SNew(STextBlock).Text(FText::FromString(S)).Font(Font(Size, true)).ColorAndOpacity(FSlateColor::UseForeground())];
		if (En) B->SetEnabled(TAttribute<bool>::CreateLambda([En] { return En(); }));
		if (!Tip.IsEmpty()) B->SetToolTipText(FText::FromString(Tip));
		return B;
	}

	TSharedRef<SWidget> Toggle(const FString& S, TFunction<bool()> Get, TFunction<void(bool)> Set, const FString& Tip)
	{
		TSharedRef<SCheckBox> C = SNew(SCheckBox).Style(&Check()).Padding(FMargin(8, 0, 0, 0)).IsFocusable(false)
			.IsChecked_Lambda([Get] { return Get() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
			.OnCheckStateChanged_Lambda([Set](ECheckBoxState X) { Sound(); Set(X == ECheckBoxState::Checked); })
			[Text(S, 12)];
		if (!Tip.IsEmpty()) C->SetToolTipText(FText::FromString(Tip));
		return C;
	}

	TSharedRef<SWidget> Framed(TSharedRef<SWidget> W, const FLinearColor& C, float Pad, float R)
	{
		return SNew(SBorder).BorderImage(Box(C, R, Line, 1.f)).Padding(Pad)[W];
	}
	TSharedRef<SWidget> Title(const FString& S)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(3).HeightOverride(14)[SNew(SBorder).BorderImage(White1()).BorderBackgroundColor(Accent)]]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0).VAlign(VAlign_Center)[Text(S.ToUpper(), 11, Dim, true)];
	}
	FLinearColor Level(float V) { return V < .25f ? Bad : V < .5f ? Warn : Accent; }
}
