#include "Senses/PangeaNoiseLibrary.h"

#include "Engine/Engine.h"
#include "Engine/World.h"

void UPangeaNoiseLibrary::MakeNoise(const UObject* WorldContextObject, AActor* Source, const FVector Location, const float Range)
{
	const UWorld* const World = GEngine != nullptr ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	if (World != nullptr && World->GetNetMode() != NM_Client && Range > 0.0f)
	{
		OnNoise().Broadcast(*World, Source, Location, Range);
	}
}

FPangeaNoiseSignature& UPangeaNoiseLibrary::OnNoise()
{
	static FPangeaNoiseSignature Signature;
	return Signature;
}
