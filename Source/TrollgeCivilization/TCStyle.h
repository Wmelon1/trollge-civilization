#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateTypes.h"
#include "Fonts/SlateFontInfo.h"
#include "Input/Reply.h"
#include "Widgets/SWidget.h"

/** Shared look of every screen: dark glass, one cool accent, warm warnings. */
namespace TCS
{
	inline const FLinearColor Ink(.010f, .014f, .018f, .94f);
	inline const FLinearColor Panel(.022f, .030f, .037f, .93f);
	inline const FLinearColor Card(.045f, .060f, .072f, .95f);
	inline const FLinearColor Line(.12f, .17f, .19f, 1.f);
	inline const FLinearColor Accent(.10f, .78f, .72f, 1.f);
	inline const FLinearColor White(.90f, .94f, .95f, 1.f);
	inline const FLinearColor Dim(.42f, .50f, .54f, 1.f);
	inline const FLinearColor Good(.30f, .85f, .42f, 1.f);
	inline const FLinearColor Warn(1.f, .62f, .12f, 1.f);
	inline const FLinearColor Bad(1.f, .20f, .13f, 1.f);

	FSlateFontInfo Font(int32 Size, bool bBold = false);
	/** Rounded box, cached per colour and radius. */
	const FSlateBrush* Box(const FLinearColor& C, float Radius = 6.f, const FLinearColor& Outline = FLinearColor::Transparent, float Width = 0.f);
	const FSlateBrush* White1();
	/** MakeBox ignores the colour inside a brush; this multiplies it in. */
	inline FLinearColor Tinted(const FSlateBrush* B, const FLinearColor& C = FLinearColor::White) { return B ? B->GetTint(FWidgetStyle()) * C : C; }
	const FSlateBrush* Icon(FName Id);
	const FSlateBrush* Texture(const FString& Path);
	const FButtonStyle& Button();
	const FButtonStyle& Primary();
	const FButtonStyle& Ghost();
	const FButtonStyle& Danger();
	const FEditableTextBoxStyle& Edit();
	const FCheckBoxStyle& Check();
	const FSliderStyle& Slider();
	const FScrollBarStyle& Scroll();

	TSharedRef<SWidget> Text(const FString& S, int32 Size = 12, const FLinearColor& C = White, bool bBold = false, bool bWrap = false);
	TSharedRef<SWidget> Live(TFunction<FString()> F, int32 Size = 12, const FLinearColor& C = White, bool bBold = false);
	TSharedRef<SWidget> LiveColor(TFunction<FString()> F, TFunction<FLinearColor()> C, int32 Size = 12, bool bBold = false);
	/** Thin progress bar. */
	TSharedRef<SWidget> Bar(TFunction<float()> F, TFunction<FLinearColor()> C, float H = 6.f, float W = 0.f);
	TSharedRef<SWidget> Btn(const FString& S, TFunction<void()> F, const FButtonStyle* Style = nullptr, int32 Size = 12, TFunction<bool()> Enabled = nullptr, const FString& Tip = FString());
	TSharedRef<SWidget> Toggle(const FString& S, TFunction<bool()> Get, TFunction<void(bool)> Set, const FString& Tip = FString());
	TSharedRef<SWidget> Framed(TSharedRef<SWidget> W, const FLinearColor& C = Card, float Pad = 10.f, float Radius = 8.f);
	TSharedRef<SWidget> Title(const FString& S);
	void Sound(FName N = TEXT("Click"));
	FLinearColor Level(float V01);
}
