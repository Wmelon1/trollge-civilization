#include "TCNames.h"

namespace
{
	const TCHAR* const Fronts[] = {TEXT("Alder"), TEXT("Amber"), TEXT("Ash"), TEXT("Barrow"), TEXT("Birch"), TEXT("Briar"), TEXT("Bright"), TEXT("Clear"), TEXT("Cold"), TEXT("Copper"), TEXT("Crow"), TEXT("Elder"), TEXT("Elk"), TEXT("Elm"), TEXT("Fair"), TEXT("Falcon"), TEXT("Fern"), TEXT("Fox"), TEXT("Frost"), TEXT("Glen"), TEXT("Gold"), TEXT("Green"), TEXT("Hart"), TEXT("Hawk"), TEXT("Hazel"), TEXT("Heather"), TEXT("High"), TEXT("Holly"), TEXT("Iron"), TEXT("Juniper"), TEXT("Kestrel"), TEXT("Lake"), TEXT("Larch"), TEXT("Lark"), TEXT("Linden"), TEXT("Long"), TEXT("Maple"), TEXT("Marsh"), TEXT("Mead"), TEXT("Moss"), TEXT("Oak"), TEXT("Otter"), TEXT("Quarry"), TEXT("Raven"), TEXT("Ridge"), TEXT("Rock"), TEXT("Rose"), TEXT("Rowan"), TEXT("Salt"), TEXT("Sand"), TEXT("Silver"), TEXT("Slate"), TEXT("Spruce"), TEXT("Stag"), TEXT("Stone"), TEXT("Storm"), TEXT("Swan"), TEXT("Thorn"), TEXT("Timber"), TEXT("West"), TEXT("Willow"), TEXT("Winter"), TEXT("Wolf")};
	const TCHAR* const Backs[] = {TEXT("borough"), TEXT("bridge"), TEXT("brook"), TEXT("bury"), TEXT("cliff"), TEXT("combe"), TEXT("crest"), TEXT("dale"), TEXT("field"), TEXT("ford"), TEXT("gate"), TEXT("grove"), TEXT("ham"), TEXT("haven"), TEXT("hill"), TEXT("hollow"), TEXT("hurst"), TEXT("ley"), TEXT("mere"), TEXT("mont"), TEXT("moor"), TEXT("mouth"), TEXT("point"), TEXT("port"), TEXT("ridge"), TEXT("shore"), TEXT("side"), TEXT("stead"), TEXT("ton"), TEXT("vale"), TEXT("view"), TEXT("ville"), TEXT("water"), TEXT("well"), TEXT("wick"), TEXT("wood"), TEXT("worth")};
	const TCHAR* const Families[] = {TEXT("Ashford"), TEXT("Barlow"), TEXT("Brandt"), TEXT("Calder"), TEXT("Calloway"), TEXT("Decker"), TEXT("Donovan"), TEXT("Ellery"), TEXT("Garrick"), TEXT("Halloran"), TEXT("Harker"), TEXT("Holt"), TEXT("Keller"), TEXT("Lockhart"), TEXT("Lowell"), TEXT("Marlow"), TEXT("Mercer"), TEXT("Morrow"), TEXT("Pryce"), TEXT("Ramsey"), TEXT("Sinclair"), TEXT("Stroud"), TEXT("Thorne"), TEXT("Vance"), TEXT("Whitaker"), TEXT("Winslow")};

	TArray<const TCHAR*> Kinds(const FString& Type, const FString& Spec)
	{
		if (Type == TEXT("HQ")) return {TEXT("Headquarters"), TEXT("Tower"), TEXT("Center"), TEXT("House")};
		if (Spec == TEXT("Trade")) return {TEXT("Logistics"), TEXT("Trade Center"), TEXT("Business Park"), TEXT("Freight Office"), TEXT("Exchange"), TEXT("Office Park"), TEXT("Distribution Center")};
		if (Spec == TEXT("Farming")) return {TEXT("Cooperative"), TEXT("Growers"), TEXT("Seed Company"), TEXT("Farm Bureau"), TEXT("Agricultural Center"), TEXT("Orchards"), TEXT("Annex")};
		if (Spec == TEXT("Technology")) return {TEXT("Data Center"), TEXT("Systems"), TEXT("Computing"), TEXT("Network Center"), TEXT("Microelectronics"), TEXT("Tech Park")};
		if (Spec == TEXT("Science")) return {TEXT("Research Park"), TEXT("Laboratories"), TEXT("Institute"), TEXT("Science Center"), TEXT("Observatory")};
		if (Spec == TEXT("Medical")) return {TEXT("Medical"), TEXT("Clinic"), TEXT("Health Center"), TEXT("Pharmaceuticals"), TEXT("Medical Center")};
		if (Spec == TEXT("Military")) return {TEXT("Relay Station"), TEXT("Command Post"), TEXT("Barracks"), TEXT("Depot"), TEXT("Signal Office")};
		return {TEXT("Plaza"), TEXT("Offices"), TEXT("Utilities"), TEXT("Insurance"), TEXT("Holdings"), TEXT("Printing Works"), TEXT("Waterworks"), TEXT("Tax Office"), TEXT("Arcade")};
	}

	FString Place(FRandomStream& R)
	{
		for (;;)
		{
			const FString A = Fronts[R.RandRange(0, UE_ARRAY_COUNT(Fronts) - 1)], B = Backs[R.RandRange(0, UE_ARRAY_COUNT(Backs) - 1)];
			// "Mossside" and "Ridgeridge" are not names
			if (FChar::ToLower(A[A.Len() - 1]) == B[0] || A.Equals(B, ESearchCase::IgnoreCase)) continue;
			return A + B;
		}
	}
}

FString TCNames::Office(const FString& Type, const FString& Spec, FRandomStream& R, TArray<FString>& Taken)
{
	const TArray<const TCHAR*> L = Kinds(Type, Spec);
	FString Best;
	for (int32 Try = 0; Try < 60; ++Try)
	{
		const bool bFamily = R.FRand() < .22f;
		FString First = bFamily ? FString(Families[R.RandRange(0, UE_ARRAY_COUNT(Families) - 1)]) : Place(R);
		FString N = First + TEXT(" ") + L[R.RandRange(0, L.Num() - 1)];
		if (Spec == TEXT("Military") && R.FRand() < .55f)
		{
			// soldiers name things after people
			static const TCHAR* const Post[] = {TEXT(""), TEXT(" Bunker"), TEXT(" Garrison")};
			First = Families[R.RandRange(0, UE_ARRAY_COUNT(Families) - 1)];
			N = (R.FRand() < .7f ? TEXT("Fort ") : TEXT("Camp ")) + First + Post[R.RandRange(0, 2)];
		}
		Best = N;
		// neither the place nor the kind of house twice in one world, as long as there is a choice
		const FString Kind = N.Mid(First.Len()).TrimStart();
		if (Taken.ContainsByPredicate([&](const FString& T) { return T.Contains(First) || (Try < 25 && !Kind.IsEmpty() && T.EndsWith(Kind)); })) continue;
		break;
	}
	Taken.Add(Best);
	return Best;
}
