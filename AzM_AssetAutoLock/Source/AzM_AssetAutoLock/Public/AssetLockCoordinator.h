#pragma once

#include "CoreMinimal.h"
#include "AssetLockTypes.h"
#include "AssetLockBackend.h"

class FAssetLockCoordinator
{
public:
	FAssetLockCoordinator();
	~FAssetLockCoordinator();

	static FAssetLockCoordinator* GetInstance();
	void TestConnection();
	void EnqueueLockRequest(const FString& RepoRelativePath);
	void ReleaseLockRequest(const FString& RepoRelativePath);
	void RequestMyLocks();

	FPathLockState GetState(const FString& RepoRelativePath) const;

private:
	void OnLockAcquireComplete(const FAssetLockResult& Result, int32 Generation, const FString& RepoRelativePath);

	static FAssetLockCoordinator* Instance;
	TMap<FString, FPathLockState> LockStates;
	int32 GlobalGeneration = 0;
	TSharedPtr<FAssetLockBackend> Backend;
};