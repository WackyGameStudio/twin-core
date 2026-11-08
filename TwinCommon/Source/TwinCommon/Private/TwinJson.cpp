#include "TwinJson.h"

#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

FTwinJsonReader::FTwinJsonReader(FString InSourceName)
	: SourceName(MoveTemp(InSourceName))
{
}

TSharedPtr<FJsonObject> FTwinJsonReader::LoadFile(const FString& FilePath)
{
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *FilePath))
	{
		Error(TEXT("$"), FString::Printf(TEXT("cannot read file '%s'"), *FilePath));
		return nullptr;
	}
	return ParseString(Text);
}

TSharedPtr<FJsonObject> FTwinJsonReader::ParseString(const FString& Text)
{
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> JsonReader = TJsonReaderFactory<>::Create(Text);
	if (!FJsonSerializer::Deserialize(JsonReader, Root) || !Root.IsValid())
	{
		Error(TEXT("$"), FString::Printf(TEXT("invalid JSON: %s"), *JsonReader->GetErrorMessage()));
		return nullptr;
	}
	return Root;
}

bool FTwinJsonReader::Header(const TSharedPtr<FJsonObject>& Root, const FString& ExpectedFormat, int32 ExpectedVersion)
{
	const int32 ErrorsBefore = Errors.Num();
	const FString Format = String(Root, TEXT("format"), TEXT("$"));
	if (!Format.IsEmpty() && Format != ExpectedFormat)
	{
		Error(TEXT("$.format"), FString::Printf(TEXT("expected '%s', got '%s'"), *ExpectedFormat, *Format));
	}
	const int32 Version = Integer(Root, TEXT("format_version"), TEXT("$"));
	if (Version != ExpectedVersion && Errors.Num() == ErrorsBefore)
	{
		Error(TEXT("$.format_version"), FString::Printf(TEXT("unsupported version %d (expected %d)"), Version, ExpectedVersion));
	}
	return Errors.Num() == ErrorsBefore;
}

TSharedPtr<FJsonValue> FTwinJsonReader::Field(const TSharedPtr<FJsonObject>& Object, const FString& Key) const
{
	if (!Object.IsValid())
	{
		return nullptr;
	}
	const TSharedPtr<FJsonValue> Value = Object->TryGetField(Key);
	return (Value.IsValid() && Value->Type != EJson::Null) ? Value : nullptr;
}

bool FTwinJsonReader::Has(const TSharedPtr<FJsonObject>& Object, const FString& Key) const
{
	return Field(Object, Key).IsValid();
}

double FTwinJsonReader::Number(const TSharedPtr<FJsonObject>& Object, const FString& Key, const FString& Where)
{
	const TSharedPtr<FJsonValue> Value = Field(Object, Key);
	if (!Value.IsValid())
	{
		Error(Where, FString::Printf(TEXT("missing '%s'"), *Key));
		return 0.0;
	}
	if (Value->Type != EJson::Number || !FMath::IsFinite(Value->AsNumber()))
	{
		Error(Join(Where, Key), TEXT("expected a finite number"));
		return 0.0;
	}
	return Value->AsNumber();
}

double FTwinJsonReader::Number(const TSharedPtr<FJsonObject>& Object, const FString& Key, const FString& Where, double Default)
{
	return Has(Object, Key) ? Number(Object, Key, Where) : Default;
}

double FTwinJsonReader::Positive(const TSharedPtr<FJsonObject>& Object, const FString& Key, const FString& Where)
{
	const int32 ErrorsBefore = Errors.Num();
	const double Value = Number(Object, Key, Where);
	if (Errors.Num() == ErrorsBefore && Value <= 0.0)
	{
		Error(Join(Where, Key), TEXT("must be > 0"));
	}
	return Value;
}

double FTwinJsonReader::Positive(const TSharedPtr<FJsonObject>& Object, const FString& Key, const FString& Where, double Default)
{
	return Has(Object, Key) ? Positive(Object, Key, Where) : Default;
}

int32 FTwinJsonReader::Integer(const TSharedPtr<FJsonObject>& Object, const FString& Key, const FString& Where)
{
	const int32 ErrorsBefore = Errors.Num();
	const double Value = Number(Object, Key, Where);
	if (Errors.Num() == ErrorsBefore && (Value != FMath::RoundToDouble(Value) || FMath::Abs(Value) > MAX_int32))
	{
		Error(Join(Where, Key), TEXT("expected an integer"));
		return 0;
	}
	return static_cast<int32>(Value);
}

FString FTwinJsonReader::String(const TSharedPtr<FJsonObject>& Object, const FString& Key, const FString& Where)
{
	const TSharedPtr<FJsonValue> Value = Field(Object, Key);
	if (!Value.IsValid())
	{
		Error(Where, FString::Printf(TEXT("missing '%s'"), *Key));
		return FString();
	}
	if (Value->Type != EJson::String || Value->AsString().IsEmpty())
	{
		Error(Join(Where, Key), TEXT("expected a non-empty string"));
		return FString();
	}
	return Value->AsString();
}

FString FTwinJsonReader::String(const TSharedPtr<FJsonObject>& Object, const FString& Key, const FString& Where, const FString& Default)
{
	return Has(Object, Key) ? String(Object, Key, Where) : Default;
}

bool FTwinJsonReader::Bool(const TSharedPtr<FJsonObject>& Object, const FString& Key, const FString& Where, bool Default)
{
	const TSharedPtr<FJsonValue> Value = Field(Object, Key);
	if (!Value.IsValid())
	{
		return Default;
	}
	if (Value->Type != EJson::Boolean)
	{
		Error(Join(Where, Key), TEXT("expected true or false"));
		return Default;
	}
	return Value->AsBool();
}

TSharedPtr<FJsonObject> FTwinJsonReader::Object(const TSharedPtr<FJsonObject>& InObject, const FString& Key, const FString& Where, bool bRequired)
{
	const TSharedPtr<FJsonValue> Value = Field(InObject, Key);
	if (!Value.IsValid())
	{
		if (bRequired)
		{
			Error(Where, FString::Printf(TEXT("missing '%s'"), *Key));
		}
		return nullptr;
	}
	return AsObject(Value, Join(Where, Key));
}

TArray<TSharedPtr<FJsonValue>> FTwinJsonReader::Array(const TSharedPtr<FJsonObject>& Object, const FString& Key, const FString& Where, bool bRequired)
{
	const TSharedPtr<FJsonValue> Value = Field(Object, Key);
	if (!Value.IsValid())
	{
		if (bRequired)
		{
			Error(Where, FString::Printf(TEXT("missing '%s'"), *Key));
		}
		return {};
	}
	if (Value->Type != EJson::Array)
	{
		Error(Join(Where, Key), TEXT("expected a list"));
		return {};
	}
	return Value->AsArray();
}

TArray<double> FTwinJsonReader::Numbers(const TSharedPtr<FJsonObject>& Object, const FString& Key, const FString& Where, int32 ExpectedCount, bool bRequired)
{
	TArray<double> Out;
	const TArray<TSharedPtr<FJsonValue>> Values = Array(Object, Key, Where, bRequired);
	for (int32 Index = 0; Index < Values.Num(); ++Index)
	{
		if (!Values[Index].IsValid() || Values[Index]->Type != EJson::Number || !FMath::IsFinite(Values[Index]->AsNumber()))
		{
			Error(FString::Printf(TEXT("%s.%s[%d]"), *Where, *Key, Index), TEXT("expected a finite number"));
			continue;
		}
		Out.Add(Values[Index]->AsNumber());
	}
	if (ExpectedCount >= 0 && Values.Num() > 0 && Values.Num() != ExpectedCount)
	{
		Error(Join(Where, Key), FString::Printf(TEXT("expected %d numbers, got %d"), ExpectedCount, Values.Num()));
	}
	return Out;
}

TSharedPtr<FJsonObject> FTwinJsonReader::AsObject(const TSharedPtr<FJsonValue>& Value, const FString& Where)
{
	if (!Value.IsValid() || Value->Type != EJson::Object)
	{
		Error(Where, TEXT("expected an object"));
		return nullptr;
	}
	return Value->AsObject();
}

void FTwinJsonReader::Error(const FString& Where, const FString& Message)
{
	Errors.Add(FString::Printf(TEXT("%s: %s: %s"), *SourceName, *Where, *Message));
}

FString FTwinJsonReader::ErrorSummary() const
{
	return FString::Join(Errors, TEXT("\n"));
}

namespace TwinPaths
{
	FString ResolveProjectPath(const FString& Path)
	{
		FString Result = FPaths::IsRelative(Path) ? FPaths::Combine(FPaths::ProjectDir(), Path) : Path;
		Result = FPaths::ConvertRelativePathToFull(Result);
		FPaths::NormalizeFilename(Result);
		FPaths::CollapseRelativeDirectories(Result);
		return Result;
	}

	FString ProjectRelative(const FString& Path)
	{
		FString Full = ResolveProjectPath(Path);
		const FString ProjectDir = ResolveProjectPath(FPaths::ProjectDir());
		FString Relative = Full;
		if (FPaths::MakePathRelativeTo(Relative, *(ProjectDir / TEXT(""))) && !Relative.StartsWith(TEXT("..")))
		{
			return Relative;
		}
		return Full;
	}
}
