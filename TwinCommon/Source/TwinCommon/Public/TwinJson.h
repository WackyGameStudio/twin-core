#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

/**
 * Typed reading of JSON config files with located error messages ("vehicles/minicar.json: $.dynamics.wheelbase: must be > 0").
 *
 * Reading never stops at the first problem: each accessor records an error and returns a default, so a broken
 * file reports all of its problems at once. Check HasErrors() after reading.
 */
class TWINCOMMON_API FTwinJsonReader
{
public:
	explicit FTwinJsonReader(FString InSourceName);

	/** Load and parse a JSON object from disk. Records an error and returns nullptr on failure. */
	TSharedPtr<FJsonObject> LoadFile(const FString& FilePath);
	TSharedPtr<FJsonObject> ParseString(const FString& Text);

	/** Check the "format" / "format_version" header used by all Twin config files. */
	bool Header(const TSharedPtr<FJsonObject>& Root, const FString& ExpectedFormat, int32 ExpectedVersion);

	bool Has(const TSharedPtr<FJsonObject>& Object, const FString& Key) const;

	double Number(const TSharedPtr<FJsonObject>& Object, const FString& Key, const FString& Where);
	double Number(const TSharedPtr<FJsonObject>& Object, const FString& Key, const FString& Where, double Default);
	/** Required number that must be strictly positive. */
	double Positive(const TSharedPtr<FJsonObject>& Object, const FString& Key, const FString& Where);
	double Positive(const TSharedPtr<FJsonObject>& Object, const FString& Key, const FString& Where, double Default);
	int32 Integer(const TSharedPtr<FJsonObject>& Object, const FString& Key, const FString& Where);

	FString String(const TSharedPtr<FJsonObject>& Object, const FString& Key, const FString& Where);
	FString String(const TSharedPtr<FJsonObject>& Object, const FString& Key, const FString& Where, const FString& Default);
	bool Bool(const TSharedPtr<FJsonObject>& Object, const FString& Key, const FString& Where, bool Default);

	TSharedPtr<FJsonObject> Object(const TSharedPtr<FJsonObject>& Object, const FString& Key, const FString& Where, bool bRequired = true);
	TArray<TSharedPtr<FJsonValue>> Array(const TSharedPtr<FJsonObject>& Object, const FString& Key, const FString& Where, bool bRequired = true);
	/** Array of numbers; ExpectedCount < 0 accepts any length. */
	TArray<double> Numbers(const TSharedPtr<FJsonObject>& Object, const FString& Key, const FString& Where, int32 ExpectedCount = INDEX_NONE, bool bRequired = true);
	TSharedPtr<FJsonObject> AsObject(const TSharedPtr<FJsonValue>& Value, const FString& Where);

	void Error(const FString& Where, const FString& Message);
	bool HasErrors() const { return Errors.Num() > 0; }
	const TArray<FString>& GetErrors() const { return Errors; }
	/** All errors, one per line. */
	FString ErrorSummary() const;
	const FString& GetSourceName() const { return SourceName; }

	static FString Join(const FString& Where, const FString& Key) { return Where + TEXT(".") + Key; }

private:
	TSharedPtr<FJsonValue> Field(const TSharedPtr<FJsonObject>& Object, const FString& Key) const;

	FString SourceName;
	TArray<FString> Errors;
};

namespace TwinPaths
{
	/** Absolute, normalised path. Relative paths are taken relative to the project directory. */
	TWINCOMMON_API FString ResolveProjectPath(const FString& Path);

	/** Path relative to the project directory when inside it (for logs and metadata), else the absolute path. */
	TWINCOMMON_API FString ProjectRelative(const FString& Path);
}
