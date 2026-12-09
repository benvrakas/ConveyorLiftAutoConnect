#pragma once

#include "CoreMinimal.h"

class AFGBlueprintHologram;
class AFGBuildable;
class UFGConnectionComponent;

// For the lifetime of one preview update, registers every buildable inside the blueprint hologram's clearance detector
// that the build gun has not reported as nearby, and unregisters them again on destruction.
class FNearbyBuildableFeed
{
public:
	explicit FNearbyBuildableFeed(AFGBlueprintHologram* InHologram);
	~FNearbyBuildableFeed();

	FNearbyBuildableFeed(const FNearbyBuildableFeed&) = delete;
	FNearbyBuildableFeed& operator=(const FNearbyBuildableFeed&) = delete;

	// Logs a pipe open connection's new target and validity.
	static void LogPipeStateChange(
		const TArray<UFGConnectionComponent*>& Connections,
		UFGConnectionComponent* PreviousTarget,
		UFGConnectionComponent* NewTarget,
		bool bValid);

private:
	void LogChanges() const;

	AFGBlueprintHologram* Hologram = nullptr;
	TArray<AFGBuildable*> Added;
};
