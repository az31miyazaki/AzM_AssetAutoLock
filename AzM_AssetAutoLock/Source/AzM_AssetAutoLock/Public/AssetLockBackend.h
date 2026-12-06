#pragma once

#include "CoreMinimal.h"
#include "AssetLockTypes.h"
#include "Interfaces/IHttpRequest.h"
#include "AssetLockSettings.h" 

DECLARE_DELEGATE_TwoParams(FOnLockRequestComplete, const FAssetLockResult& /*Result*/, int32 /*Generation*/);

class FAssetLockBackend
{
public:
	FAssetLockBackend();
	~FAssetLockBackend();

	void AcquireLock(const FString& RepoRelativePath, int32 Generation, FOnLockRequestComplete OnComplete);
	void ReleaseLock(const FString& LockId, FOnLockRequestComplete OnComplete);
	void ListMyLocks(FOnLockRequestComplete OnComplete);

private:
	void OnAcquireComplete(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bConnectedSuccessfully, const FString& RepoRelativePath, int32 Generation, FOnLockRequestComplete OnComplete);
	void OnReleaseComplete(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bConnectedSuccessfully, FOnLockRequestComplete OnComplete);
	void OnListComplete(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bConnectedSuccessfully, FOnLockRequestComplete OnComplete);

	void SetupCommonHeaders(TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request, const UAssetLockSettings* Settings);
};