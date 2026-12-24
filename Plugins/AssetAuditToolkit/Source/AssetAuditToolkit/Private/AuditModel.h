#pragma once

#include "CoreMinimal.h"
#include "AssetRegistry/AssetData.h"

class IAssetRegistry;

namespace AssetAudit
{
    // 수치 열은 문자열 표시와 별개로 숫자로 정렬한다.
    enum EField { Name, Path, Type, Bytes, Refs, Hard, Soft, Estimate, Status, Protection, Reason,
        Chain, Blockers, Incoming, HardPaths, SoftPaths, Count };
    inline const TCHAR* const Labels[] = { TEXT("Name"), TEXT("Path"), TEXT("Type"), TEXT("Disk bytes"),
        TEXT("References"), TEXT("Hard out"), TEXT("Soft out"), TEXT("Reclaim bytes"), TEXT("Status"),
        TEXT("Protected"), TEXT("Evidence"), TEXT("Reference chain"), TEXT("Outside scope"),
        TEXT("Referencers"), TEXT("Hard dependencies"), TEXT("Soft dependencies") };
    inline const TCHAR* const Filters[] = { TEXT("All"), TEXT("Required"), TEXT("Unused Candidate"),
        TEXT("Needs Review"), TEXT("Missing"), TEXT("Protected"), TEXT("Blockers"), TEXT("Redirectors") };

    // 표와 보고서가 같은 스냅샷을 사용한다.
    struct FEntry
    {
        FString Cells[Count];
        FName Package;
        FAssetData Asset;
        bool CanDelete() const;
    };
    using FItem = TSharedPtr<FEntry>;

    // 설치 정보와 사용 판정은 독립적이다. 알려지지 않은 정보는 비워 둔다.
    struct FPack
    {
        FString Title, Url, Folder, Purpose, Requirement;
    };

    // 패키지별 양방향 간선과 루트에서 도달한 첫 경로를 보존한다.
    struct FNode
    {
        TArray<FName> HardOut, SoftOut, Parents;
        FString Evidence, Trail, Outside;
        bool Required = false;
        bool Review = false;
        bool Redirect = false;
        int32 Assets = 0;
        int64 Size = -1;
    };

    struct FScan
    {
        TArray<FString> Folders, ProtectedPaths;
        TArray<FPack> Packs;
        TMap<FName, FNode> Nodes;
        TArray<FItem> Rows;
        TSet<FString> MissingPaths;
        int32 DynamicWarnings = 0;
        bool Complete = true;

        bool Collect(IAssetRegistry& Registry, FString Scope, FString& Error);
        bool InScope(const FString& Package) const;
        bool IsProtected(const FString& Package) const;
        bool UpdateProtection(const TArray<FString>& Paths, bool Protect) const;
        void Propagate();
        void ReadHints();
        void ReadBlueprints(const TArray<FAssetData>& Assets);
        void Hint(const FString& Line, const FString& Origin, bool Setting, bool Dynamic);
        void Issue(const FString& Target, const FString& Origin, bool Missing);
        FString Manifest() const;
    };

    FString CsvLine(const FString* Values);
    FString Report(const TArray<FItem>& Rows, bool Json);
}
