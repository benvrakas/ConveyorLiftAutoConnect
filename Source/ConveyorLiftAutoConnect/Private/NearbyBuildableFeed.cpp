#include "NearbyBuildableFeed.h"

#include "Buildables/FGBuildable.h"
#include "Components/BoxComponent.h"
#include "ConveyorLiftAutoConnectModule.h"
#include "FGBuildableSubsystem.h"
#include "FGPipeConnectionComponent.h"
#include "Hologram/FGBlueprintHologram.h"

namespace
{
	constexpr int32 MaxLoggedNames = 12;

	// The previous update's additions, for logging only when they change.
	TWeakObjectPtr<AFGBlueprintHologram> LastLoggedHologram;
	TSet<TWeakObjectPtr<AFGBuildable>> LastLoggedAdded;

	bool IsVerbose()
	{
		return !LogConveyorLiftAutoConnect.IsSuppressed(ELogVerbosity::Verbose);
	}

	FString DescribeConnection(const UFGConnectionComponent* Connection)
	{
		if (!IsValid(Connection))
		{
			return TEXT("none");
		}
		return FString::Printf(TEXT("%s.%s"), *GetNameSafe(Connection->GetOwner()), *Connection->GetName());
	}
}

FNearbyBuildableFeed::FNearbyBuildableFeed(AFGBlueprintHologram* InHologram)
	: Hologram(InHologram)
{
	if (!IsValid(Hologram) || !Hologram->AreAutomaticConnectionsEnabled())
	{
		return;
	}
	const UBoxComponent* Detector = Hologram->GetClearanceDetector();
	AFGBuildableSubsystem* Subsystem = AFGBuildableSubsystem::Get(Hologram);
	if (!IsValid(Detector) || !IsValid(Subsystem))
	{
		UE_LOG(LogConveyorLiftAutoConnect, Verbose, TEXT("Nearby feed: %s has no %s; vanilla's own nearby list is used alone"),
			*Hologram->GetName(), IsValid(Subsystem) ? TEXT("clearance detector") : TEXT("buildable subsystem"));
		return;
	}

	TArray<AFGBuildable*> InReach;
	Subsystem->GetCollidingBuildablesInBoundingBox(InReach, Detector->Bounds.GetBox());
	if (InReach.Num() == 0)
	{
		LogChanges();
		return;
	}

	TSet<const AFGBuildable*> Reported;
	Reported.Reserve(Hologram->mNearbyBuildables.Num());
	for (const TObjectPtr<AFGBuildable>& Buildable : Hologram->mNearbyBuildables)
	{
		Reported.Add(Buildable.Get());
	}

	for (AFGBuildable* Buildable : InReach)
	{
		if (IsValid(Buildable) && !Reported.Contains(Buildable))
		{
			Reported.Add(Buildable);
			Added.Add(Buildable);
			Hologram->OnNearbyBuildableOverlapBegin(Buildable);
		}
	}
	LogChanges();
}

FNearbyBuildableFeed::~FNearbyBuildableFeed()
{
	if (!IsValid(Hologram))
	{
		return;
	}
	for (AFGBuildable* Buildable : Added)
	{
		Hologram->OnNearbyBuildableOverlapEnd(Buildable);
	}
}

void FNearbyBuildableFeed::LogChanges() const
{
	if (!IsVerbose())
	{
		return;
	}

	TSet<TWeakObjectPtr<AFGBuildable>> Current;
	for (AFGBuildable* Buildable : Added)
	{
		Current.Add(Buildable);
	}
	const bool bSameHologram = LastLoggedHologram.Get() == Hologram;
	if (bSameHologram && Current.Num() == LastLoggedAdded.Num() && Current.Includes(LastLoggedAdded))
	{
		return;
	}
	if (!bSameHologram && Current.Num() == 0)
	{
		LastLoggedHologram = Hologram;
		LastLoggedAdded.Reset();
		return;
	}

	TArray<FString> Names;
	for (AFGBuildable* Buildable : Added)
	{
		if (Names.Num() == MaxLoggedNames)
		{
			break;
		}
		if (!LastLoggedAdded.Contains(Buildable) || !bSameHologram)
		{
			Names.Add(Buildable->GetName());
		}
	}
	UE_LOG(LogConveyorLiftAutoConnect, Verbose,
		TEXT("Nearby feed: %d buildables in reach of %s that the build gun had not reported (new: %s)"),
		Added.Num(), *Hologram->GetName(), Names.Num() > 0 ? *FString::Join(Names, TEXT(", ")) : TEXT("none"));

	LastLoggedHologram = Hologram;
	LastLoggedAdded = MoveTemp(Current);
}

void FNearbyBuildableFeed::LogPipeStateChange(
	const TArray<UFGConnectionComponent*>& Connections,
	UFGConnectionComponent* PreviousTarget,
	UFGConnectionComponent* NewTarget,
	bool bValid)
{
	if (!IsVerbose())
	{
		return;
	}
	const bool bPipe = Connections.ContainsByPredicate([](const UFGConnectionComponent* Connection)
	{
		return Cast<UFGPipeConnectionComponentBase>(Connection) != nullptr;
	});
	if (!bPipe)
	{
		return;
	}
	TArray<FString> Sources;
	for (const UFGConnectionComponent* Connection : Connections)
	{
		Sources.Add(DescribeConnection(Connection));
	}
	UE_LOG(LogConveyorLiftAutoConnect, Verbose, TEXT("Pipe auto-connect: %s -> %s (was %s) valid=%d"),
		*FString::Join(Sources, TEXT(", ")), *DescribeConnection(NewTarget), *DescribeConnection(PreviousTarget),
		bValid ? 1 : 0);
}
