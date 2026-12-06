#include "AssetLockBackend.h"
#include "AssetLockSettings.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"

FAssetLockBackend::FAssetLockBackend() {}
FAssetLockBackend::~FAssetLockBackend() {}

void FAssetLockBackend::SetupCommonHeaders(TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request, const UAssetLockSettings* Settings)
{
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetHeader(TEXT("PRIVATE-TOKEN"), Settings->AuthToken);
	Request->SetHeader(TEXT("Authorization"), FString::Printf(TEXT("Bearer %s"), *Settings->AuthToken));
	Request->SetHeader(TEXT("accept"), TEXT("application/vnd.github.v3+json"));
}

void FAssetLockBackend::AcquireLock(const FString& RepoRelativePath, int32 Generation, FOnLockRequestComplete OnComplete)
{
	const UAssetLockSettings* Settings = UAssetLockSettings::Get();
	if (!Settings || Settings->AuthToken.IsEmpty() || Settings->ApiUrl.Contains(TEXT("yourprojectid")))
	{
		FAssetLockResult Result; Result.Status = EAssetLockStatus::Failed; Result.ErrorMessage = TEXT("Invalid Config");
		OnComplete.ExecuteIfBound(Result, Generation);
		return;
	}

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Settings->ApiUrl);
	Request->SetVerb(TEXT("POST"));
	SetupCommonHeaders(Request, Settings);

	TSharedRef<FJsonObject> BodyJson = MakeShared<FJsonObject>();
	FString FinalPath = RepoRelativePath.StartsWith(TEXT("/")) ? RepoRelativePath : TEXT("/") + RepoRelativePath;
	BodyJson->SetStringField(TEXT("file_path"), FinalPath);
	BodyJson->SetStringField(TEXT("branch_name"), Settings->BranchName); 
	
	FString BodyString;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&BodyString);
	FJsonSerializer::Serialize(BodyJson, Writer);
	Request->SetContentAsString(BodyString);

	Request->OnProcessRequestComplete().BindLambda(
		[this, RepoRelativePath, Generation, OnComplete](FHttpRequestPtr Req, FHttpResponsePtr Res, bool bSuccess) {
			this->OnAcquireComplete(Req, Res, bSuccess, RepoRelativePath, Generation, OnComplete);
		});
	Request->ProcessRequest();
}

void FAssetLockBackend::ReleaseLock(const FString& LockId, FOnLockRequestComplete OnComplete)
{
	const UAssetLockSettings* Settings = UAssetLockSettings::Get();
	if (!Settings) return;

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	FString FinalUrl = FString::Printf(TEXT("%s?lock_uid=%s&force=true"), *Settings->ApiUrl, *LockId);
	Request->SetURL(FinalUrl);
	Request->SetVerb(TEXT("DELETE"));
	SetupCommonHeaders(Request, Settings);

	Request->OnProcessRequestComplete().BindLambda(
		[this, OnComplete](FHttpRequestPtr Req, FHttpResponsePtr Res, bool bSuccess) {
			this->OnReleaseComplete(Req, Res, bSuccess, OnComplete);
		});
	Request->ProcessRequest();
}

void FAssetLockBackend::ListMyLocks(FOnLockRequestComplete OnComplete)
{
	const UAssetLockSettings* Settings = UAssetLockSettings::Get();
	if (!Settings) return;

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Settings->ApiUrl);
	Request->SetVerb(TEXT("GET"));
	SetupCommonHeaders(Request, Settings);

	Request->OnProcessRequestComplete().BindLambda(
		[this, OnComplete](FHttpRequestPtr Req, FHttpResponsePtr Res, bool bSuccess) {
			this->OnListComplete(Req, Res, bSuccess, OnComplete);
		});
	Request->ProcessRequest();
}

void FAssetLockBackend::OnAcquireComplete(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bConnectedSuccessfully, const FString& RepoRelativePath, int32 Generation, FOnLockRequestComplete OnComplete)
{
	FAssetLockResult Result;
	if (bConnectedSuccessfully && Response.IsValid())
	{
		int32 Code = Response->GetResponseCode();
		FString Content = Response->GetContentAsString();
		
		if (Code >= 200 && Code < 300)
		{
			Result.Status = EAssetLockStatus::OwnedByMe;
			TSharedPtr<FJsonObject> JsonObj;
			TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Content);
			if (FJsonSerializer::Deserialize(Reader, JsonObj) && JsonObj.IsValid())
			{
				if (JsonObj->HasField(TEXT("lock_uid"))) Result.LockId = JsonObj->GetStringField(TEXT("lock_uid"));
			}
		}
		else if (Code == 409 || Content.Contains(TEXT("already locked")) || Content.Contains(TEXT("Path already locked")))
		{
			Result.Status = EAssetLockStatus::OwnedByOther;
			
			// 尝试解析owner
			TSharedPtr<FJsonObject> JsonObj;
			TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Content);
			if (FJsonSerializer::Deserialize(Reader, JsonObj) && JsonObj.IsValid())
			{
				// 针对 GitLab/GongFeng 的 LFS 标准返回格式
				if (JsonObj->HasField(TEXT("lock")))
				{
					TSharedPtr<FJsonObject> LockObj = JsonObj->GetObjectField(TEXT("lock"));
					if (LockObj->HasField(TEXT("locked_by")))
					{
						TSharedPtr<FJsonObject> UserObj = LockObj->GetObjectField(TEXT("locked_by"));
						if (UserObj->HasField(TEXT("name"))) Result.HolderName = UserObj->GetStringField(TEXT("name"));
					}
					else if (LockObj->HasField(TEXT("owner")))
					{
						TSharedPtr<FJsonObject> UserObj = LockObj->GetObjectField(TEXT("owner"));
						if (UserObj->HasField(TEXT("name"))) Result.HolderName = UserObj->GetStringField(TEXT("name"));
					}
				}
				else if (JsonObj->HasField(TEXT("message")))
				{
					
					Result.HolderName = JsonObj->GetStringField(TEXT("message"));
				}
			}
		}
		else
		{
			Result.Status = EAssetLockStatus::Failed;
			Result.ErrorMessage = FString::Printf(TEXT("HTTP %d: %s"), Code, *Content);
		}
	}
	else
	{
		Result.Status = EAssetLockStatus::Failed;
		Result.ErrorMessage = TEXT("Network Error");
	}
	OnComplete.ExecuteIfBound(Result, Generation);
}

void FAssetLockBackend::OnReleaseComplete(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bConnectedSuccessfully, FOnLockRequestComplete OnComplete)
{
	FAssetLockResult Result;
	if (bConnectedSuccessfully && Response.IsValid() && Response->GetResponseCode() >= 200 && Response->GetResponseCode() < 300)
	{
		Result.Status = EAssetLockStatus::Unknown;
	}
	else
	{
		Result.Status = EAssetLockStatus::Failed;
	}
	OnComplete.ExecuteIfBound(Result, 0);
}

void FAssetLockBackend::OnListComplete(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bConnectedSuccessfully, FOnLockRequestComplete OnComplete)
{
	FAssetLockResult Result;
	if (bConnectedSuccessfully && Response.IsValid() && Response->GetResponseCode() == 200)
	{
		FString Content = Response->GetContentAsString();
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Content);
		TArray<TSharedPtr<FJsonValue>> JsonArray;
		
		if (FJsonSerializer::Deserialize(Reader, JsonArray))
		{
			for (const auto& Val : JsonArray)
			{
				TSharedPtr<FJsonObject> Obj = Val->AsObject();
				if (Obj.IsValid() && Obj->HasField(TEXT("path")) && Obj->HasField(TEXT("id")))
				{
					FString Path = Obj->GetStringField(TEXT("path"));
					while (Path.StartsWith(TEXT("/"))) Path.RemoveAt(0);
					Result.LocksMap.Add(Path, Obj->GetStringField(TEXT("id")));
				}
			}
		}
		Result.Status = EAssetLockStatus::OwnedByMe;
	}
	else
	{
		Result.Status = EAssetLockStatus::Failed;
	}
	OnComplete.ExecuteIfBound(Result, 0);
}