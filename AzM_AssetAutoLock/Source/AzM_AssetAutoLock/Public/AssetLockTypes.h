#pragma once
#include "CoreMinimal.h"

enum class EAssetLockStatus : uint8
{
	Unknown,
	Pending,
	OwnedByMe,
	OwnedByOther,
	Failed
};

struct FAssetLockResult
{
	EAssetLockStatus Status = EAssetLockStatus::Unknown;
	FString LockId;
	FString HolderId;
	FString HolderName;
	FString ErrorMessage;
	
	TMap<FString, FString> LocksMap; 
};

struct FPathLockState
{
	EAssetLockStatus Status = EAssetLockStatus::Unknown;
	FString LockId;
	FString HolderId;
	FString HolderName;
	FString LastError;
	int32 Generation = 0;
};