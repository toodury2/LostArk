#include "AuditModel.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Engine/World.h"
#include "Engine/AssetManager.h"
#include "Engine/Blueprint.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/SCS_Node.h"
#include "Components/ActorComponent.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/UnrealType.h"

namespace AssetAudit
{
    // 패키지 경계를 구분해 /Game/A 규칙이 /Game/AB에 적용되지 않게 한다.
    static bool ContainsPath(const TArray<FString>& Roots, const FString& PathName)
    {
        for (const auto& Root : Roots)
            if (PathName.Equals(Root, ESearchCase::IgnoreCase) || PathName.StartsWith(Root + TEXT("/"))) return true;
        return false;
    }

    bool FScan::InScope(const FString& Package) const { return ContainsPath(Folders, Package); }
    bool FScan::IsProtected(const FString& Package) const { return ContainsPath(ProtectedPaths, Package); }

    static FString RulesFile() { return FPaths::ProjectConfigDir() / TEXT("AssetAuditProtection.txt"); }

    bool FScan::UpdateProtection(const TArray<FString>& Paths, bool Protect) const
    {
        TArray<FString> Rules = ProtectedPaths;
        for (const FString& P : Paths)
        {
            Rules.RemoveAll([&](const FString& R){ return R.Equals(P, ESearchCase::IgnoreCase); });
            if (Protect) Rules.Add(P);
        }
        Rules.Sort();
        return FFileHelper::SaveStringArrayToFile(Rules, *RulesFile(), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    }

    bool FEntry::CanDelete() const
    {
        return Asset.IsValid() && Package.ToString().StartsWith(TEXT("/Game/")) &&
            Cells[Status] == Filters[2] && Cells[Protection] == TEXT("No") && Cells[Refs] == TEXT("0") &&
            Cells[Blockers].IsEmpty() && !Asset.IsRedirector();
    }

    void FScan::Issue(const FString& Target, const FString& Origin, bool Missing)
    {
        if (Missing) MissingPaths.Add(Target);
        else ++DynamicWarnings;
        FItem Row = MakeShared<FEntry>();
        Row->Cells[Name] = FPaths::GetCleanFilename(Target);
        Row->Cells[Path] = Target;
        Row->Cells[Type] = Missing ? TEXT("Missing dependency") : TEXT("Unresolved hint");
        Row->Cells[Status] = Filters[Missing ? 4 : 3];
        Row->Cells[Reason] = Origin;
        Row->Cells[Chain] = Origin + TEXT(" -> ") + Target;
        Row->Cells[Protection] = IsProtected(Target) ? TEXT("Yes") : TEXT("No");
        Rows.Add(Row);
    }

    // 정적 경로와 문자열로 조합하는 경로를 구별한다. 불확실한 접두사는 하위 패키지까지 보류한다.
    void FScan::Hint(const FString& Line, const FString& Origin, bool Setting, bool Dynamic)
    {
        int32 Start = 0;
        bool Found = false;
        while ((Start = Line.Find(TEXT("/Game/"), ESearchCase::IgnoreCase, ESearchDir::FromStart, Start)) != INDEX_NONE)
        {
            Found = true;
            int32 End = Start + 6;
            while (End < Line.Len() && !FCString::Strchr(TEXT("\"',() \t.;:+%{}[]*?\\"), Line[End])) ++End;
            const FString Literal = Line.Mid(Start, End - Start);
            Start = End;
            const bool Partial = Literal.EndsWith(TEXT("/")) || (End < Line.Len() &&
                FCString::Strchr(TEXT("%{*?+"), Line[End])) || Line.Contains(TEXT(" + ")) || Line.Contains(TEXT("Printf("));
            if (FNode* Node = Nodes.Find(FName(*Literal)); Node && !Partial)
            {
                if (Setting) Node->Required = true;
                else Node->Review = true;
                if (!Node->Evidence.Contains(Origin)) Node->Evidence += TEXT(" ") + Origin;
                continue;
            }
            bool Matched = false;
            for (auto& Pair : Nodes)
            {
                if (Pair.Key.ToString().StartsWith(Literal))
                {
                    Matched = true;
                    Pair.Value.Review = true;
                    if (Pair.Value.Evidence.IsEmpty()) Pair.Value.Evidence = Origin + TEXT(" (prefix)");
                }
            }
            const bool ObjectPath = End < Line.Len() && Line[End] == '.';
            Issue(Literal, Origin, !Partial && !Matched && (ObjectPath || Setting) && !FPackageName::DoesPackageExist(Literal));
        }
        if (!Found && Dynamic) Issue(TEXT("Runtime path"), Origin, false);
    }

    void FScan::ReadHints()
    {
        TArray<FString> Files;
        auto Gather = [&](const FString& Base)
        {
            auto& Manager = IFileManager::Get();
            Manager.FindFilesRecursive(Files, *(Base / TEXT("Config")), TEXT("*.ini"), true, false);
            for (const TCHAR* Pattern : { TEXT("*.cpp"), TEXT("*.h"), TEXT("*.inl"), TEXT("*.hpp") })
                Manager.FindFilesRecursive(Files, *(Base / TEXT("Source")), Pattern, true, false);
        };
        Gather(FPaths::ProjectDir());
        for (const auto& Plugin : IPluginManager::Get().GetEnabledPlugins())
            if (Plugin->GetLoadedFrom() == EPluginLoadedFrom::Project && Plugin->GetName() != TEXT("AssetAuditToolkit"))
                Gather(Plugin->GetBaseDir());

        for (const auto& File : Files)
        {
            const bool Config = File.EndsWith(TEXT(".ini"));
            TArray<FString> Lines;
            if (!FFileHelper::LoadFileToStringArray(Lines, *File))
            {
                Complete = false;
                Issue(File, TEXT("Unreadable source"), false);
                continue;
            }
            for (int32 Index = 0; Index < Lines.Num(); ++Index)
            {
                const FString Line = Lines[Index].TrimStart();
                if (Line.StartsWith(TEXT(";")) || Line.StartsWith(TEXT("//"))) continue;
                const bool Dynamic = !Config && (Line.Contains(TEXT("LoadObject<")) || Line.Contains(TEXT("LoadClass<")) ||
                    Line.Contains(TEXT("RequestAsyncLoad(")) || Line.Contains(TEXT("TryLoad(")) ||
                    Line.Contains(TEXT("LoadAsset(")) || Line.Contains(TEXT("StaticLoadObject(")) ||
                    Line.Contains(TEXT("LoadSynchronous(")) || Line.Contains(TEXT("FSoftObjectPath(")));
                if (!Dynamic && !Line.Contains(TEXT("/Game/"))) continue;
                const bool Setting = Config && !Line.StartsWith(TEXT("-")) && !Line.Contains(TEXT("Redirects="))
                    && !Line.Contains(TEXT("NeverCook")) && !Line.Contains(TEXT("Exclude"));
                Hint(Line, FString::Printf(TEXT("%s %s:%d"), Config ? TEXT("Config") : TEXT("C++"),
                    *FPaths::GetCleanFilename(File), Index + 1), Setting, Dynamic);
            }
        }
    }

    // 저장된 블루프린트는 레지스트리 간선을 사용하고 이미 로드한 클래스의 기본값과 부품은 추가로 검사한다.
    void FScan::ReadBlueprints(const TArray<FAssetData>& Assets)
    {
        for (const auto& Asset : Assets)
        {
            if (Asset.IsRedirector() || !Asset.IsAssetLoaded()) continue;
            UBlueprint* BP = Cast<UBlueprint>(Asset.FastGetAsset());
            if (!IsValid(BP) || !IsValid(BP->GeneratedClass)) continue;
            auto Inspect = [&](UObject* Object)
            {
                if (!IsValid(Object)) return;
                for (TFieldIterator<FProperty> It(Object->GetClass()); It; ++It)
                {
                    if (It->HasAnyPropertyFlags(CPF_Transient | CPF_Deprecated)) continue;
                    FString Value;
                    It->ExportText_InContainer(0, Value, Object, nullptr, Object, PPF_None);
                    if (!Value.Contains(TEXT("/Game/"))) continue;
                    const FString Source = Asset.PackageName.ToString() + TEXT(":") + Object->GetName() + TEXT(".") + It->GetName();
                    Hint(Value, Source, false, false);
                }
            };
            UObject* Defaults = BP->GeneratedClass->GetDefaultObject(false);
            Inspect(Defaults);
            if (Defaults)
            {
                TArray<UObject*> Parts;
                Defaults->GetDefaultSubobjects(Parts);
                for (auto* Part : Parts) if (IsValid(Cast<UActorComponent>(Part))) Inspect(Part);
            }
            if (IsValid(BP->SimpleConstructionScript))
                for (USCS_Node* Node : BP->SimpleConstructionScript->GetAllNodes())
                    if (IsValid(Node)) Inspect(Node->ComponentTemplate);
        }
    }

    static FString Names(const TArray<FName>& Values)
    {
        return FString::JoinBy(Values, TEXT(" ; "), [](FName Value){ return Value.ToString(); });
    }

    // 세 종류의 시작점에서 각각 너비 우선 탐색한다. 순환 경로는 한 번만 방문한다.
    void FScan::Propagate()
    {
        for (int32 Pass = 0; Pass < 3; ++Pass)
        {
            TArray<FName> Queue;
            for (auto& Pair : Nodes)
            {
                FNode& Node = Pair.Value;
                if (Pass == 0 ? Node.Required : Pass == 1 ? Node.Review && !Node.Required : !Node.Outside.IsEmpty())
                {
                    if (Pass != 2) Node.Trail = Pair.Key.ToString();
                    Queue.Add(Pair.Key);
                }
            }
            for (int32 I = 0; I < Queue.Num(); ++I)
            {
                const FNode& From = Nodes.FindChecked(Queue[I]);
                auto Follow = [&](const TArray<FName>& Edges, const TCHAR* Kind)
                {
                    for (FName Next : Edges)
                    {
                        FNode* To = Nodes.Find(Next);
                        if (!To) continue;
                        if (Pass == 2)
                        {
                            if (!To->Outside.IsEmpty() || !InScope(Next.ToString())) continue;
                            To->Outside = From.Outside + Kind + Next.ToString();
                        }
                        else
                        {
                            if (!To->Trail.IsEmpty()) continue;
                            To->Required = Pass == 0;
                            To->Review |= Pass == 1;
                            To->Trail = From.Trail + Kind + Next.ToString();
                        }
                        Queue.Add(Next);
                    }
                };
                Follow(From.HardOut, TEXT(" -hard-> "));
                Follow(From.SoftOut, TEXT(" -soft-> "));
            }
        }
    }

    bool FScan::Collect(IAssetRegistry& Registry, FString Scope, FString& Error)
    {
        if (Registry.IsLoadingAssets() || !UAssetManager::IsInitialized())
        { Error = TEXT("Asset discovery is in progress. Retry shortly."); return false; }

        TArray<FString> Mounts = { TEXT("/Game") };
        for (const auto& Plugin : IPluginManager::Get().GetEnabledPlugins())
        {
            if (Plugin->GetLoadedFrom() != EPluginLoadedFrom::Project || !Plugin->CanContainContent()) continue;
            FString Root = Plugin->GetMountedAssetPath();
            Root.RemoveFromEnd(TEXT("/"));
            if (!Root.IsEmpty()) Mounts.AddUnique(Root);
        }
        if (Scope == TEXT("*")) Folders = Mounts;
        else Scope.ParseIntoArray(Folders, TEXT(";"), true);
        if (Folders.IsEmpty()) { Error = TEXT("Enter a project folder."); return false; }
        for (FString& P : Folders)
        {
            P.TrimStartAndEndInline();
            P.RemoveFromEnd(TEXT("/"));
            if (!ContainsPath(Mounts, P) || (!Mounts.Contains(P) && !Registry.PathExists(FName(*P))))
            { Error = TEXT("Unknown project folder: ") + P; return false; }
        }

        if (IFileManager::Get().FileExists(*RulesFile()) && !FFileHelper::LoadFileToStringArray(ProtectedPaths, *RulesFile()))
        { Error = TEXT("Cannot read protection rules."); return false; }
        for (auto& Rule : ProtectedPaths)
        {
            Rule.TrimStartAndEndInline();
            Rule.RemoveFromEnd(TEXT("/"));
            if (!Rule.StartsWith(TEXT("/"))) { Error = TEXT("Invalid protection rule."); return false; }
        }

        TArray<FAssetData> Assets;
        for (const FString& Root : Mounts)
        {
            TArray<FAssetData> Found;
            Registry.GetAssetsByPath(FName(*Root), Found, true, true);
            Assets.Append(MoveTemp(Found));
        }
        for (const auto& Asset : Assets)
        {
            FNode& Node = Nodes.FindOrAdd(Asset.PackageName);
            ++Node.Assets;
            if (Asset.AssetClassPath == UWorld::StaticClass()->GetClassPathName())
            {
                Node.Required = true;
                Node.Evidence = TEXT("Map");
            }
            if (Asset.IsRedirector())
            {
                Node.Redirect = Node.Review = true;
                Node.Evidence = TEXT("Redirector");
            }
        }

        auto& Manager = UAssetManager::Get();
        TArray<FPrimaryAssetTypeInfo> Types;
        Manager.GetPrimaryAssetTypeInfoList(Types);
        for (const auto& Info : Types)
        {
            TArray<FPrimaryAssetId> Ids;
            Manager.GetPrimaryAssetIdList(Info.PrimaryAssetType, Ids);
            for (const auto& Id : Ids)
            {
                TArray<FName> Managed;
                Manager.GetManagedPackageList(Id, Managed);
                const auto Primary = Manager.GetPrimaryAssetPath(Id);
                if (!Primary.IsNull()) Managed.AddUnique(Primary.GetLongPackageFName());
                for (FName Key : Managed)
                    if (auto* Node = Nodes.Find(Key))
                    {
                        Node->Required = true;
                        Node->Evidence = TEXT("Asset Manager: ") + Id.ToString();
                    }
            }
        }

        using namespace UE::AssetRegistry;
        TMap<FName,bool> Known;
        for (auto& Pair : Nodes)
        {
            const FName Key = Pair.Key;
            const FString Package = Key.ToString();
            FNode& Node = Pair.Value;
            const auto Meta = Registry.GetAssetPackageDataCopy(Key);
            if (Meta) Node.Size = Meta->DiskSize;
            Registry.GetReferencers(Key, Node.Parents);
            Registry.GetDependencies(Key, Node.HardOut, EDependencyCategory::Package, EDependencyQuery::Hard);
            Registry.GetDependencies(Key, Node.SoftOut, EDependencyCategory::Package, EDependencyQuery::Soft);
            if (Node.Size < 0 || Node.Assets != 1 || Package.Contains(TEXT("/__External")))
            {
                Node.Review = true;
                Node.Evidence += TEXT(" Check package ownership or size");
            }
            for (FName Parent : Node.Parents)
            {
                if (!Nodes.Contains(Parent)) Node.Review = true;
                if (InScope(Package) && !InScope(Parent.ToString()))
                {
                    if (!Node.Outside.IsEmpty()) Node.Outside += TEXT(" ; ");
                    Node.Outside += Parent.ToString() + TEXT(" -> ") + Package;
                }
            }
            auto Validate = [&](const TArray<FName>& Links, const TCHAR* Kind)
            {
                for (FName Link : Links)
                {
                    if (Nodes.Contains(Link)) continue;
                    const FString P = Link.ToString();
                    if (P.StartsWith(TEXT("/Script/")) || P.StartsWith(TEXT("/Memory/")) || P.StartsWith(TEXT("/Temp/"))) continue;
                    if (!Known.Contains(Link)) Known.Add(Link, Registry.GetAssetPackageDataCopy(Link).IsSet() || FPackageName::DoesPackageExist(P));
                    if (!Known[Link])
                    {
                        Issue(P, Package + Kind, true);
                        Node.Review = true;
                        Node.Evidence += TEXT(" Missing: ") + P;
                    }
                }
            };
            Validate(Node.HardOut, TEXT(" (hard)"));
            Validate(Node.SoftOut, TEXT(" (soft)"));
        }
        ReadHints();
        ReadBlueprints(Assets);

        // README에서 확인한 복구 정보만 읽고 필수 팩이 없는 경우를 보고한다.
        FString Catalog;
        TArray<TSharedPtr<FJsonValue>> Items;
        if (FFileHelper::LoadFileToString(Catalog, *(FPaths::ProjectConfigDir() / TEXT("AssetAuditSources.json"))) &&
            FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Catalog), Items))
        {
            for (const auto& Item : Items)
            {
                if (!Item || Item->Type != EJson::Object) continue;
                const auto Obj = Item->AsObject();
                FPack Pack;
                Obj->TryGetStringField(TEXT("Name"), Pack.Title);
                Obj->TryGetStringField(TEXT("SourceURL"), Pack.Url);
                Obj->TryGetStringField(TEXT("InstallPath"), Pack.Folder);
                Obj->TryGetStringField(TEXT("Purpose"), Pack.Purpose);
                Obj->TryGetStringField(TEXT("Status"), Pack.Requirement);
                if (!Pack.Folder.StartsWith(TEXT("Content/"))) continue;
                FString Root = TEXT("/Game/") + Pack.Folder.Mid(8);
                Root.RemoveFromEnd(TEXT("/"));
                if (Pack.Requirement == TEXT("Required") && !Registry.PathExists(FName(*Root)))
                    Issue(Root, Pack.Title, true);
                Packs.Add(Pack);
            }
        }
        Propagate();
        for (const auto& Asset : Assets)
        {
            const FString Package = Asset.PackageName.ToString();
            if (!Asset.IsTopLevelAsset() || !InScope(Package)) continue;
            const FNode& Node = Nodes.FindChecked(Asset.PackageName);
            FItem Row = MakeShared<FEntry>();
            Row->Asset = Asset;
            Row->Package = Asset.PackageName;
            auto& V = Row->Cells;
            V[Name] = Asset.AssetName.ToString();
            V[Path] = Asset.GetObjectPathString();
            V[Type] = Asset.AssetClassPath.GetAssetName().ToString();
            V[Bytes] = Node.Size >= 0 ? LexToString(Node.Size) : TEXT("Unknown");
            V[Refs] = LexToString(Node.Parents.Num());
            V[Hard] = LexToString(Node.HardOut.Num());
            V[Soft] = LexToString(Node.SoftOut.Num());
            V[Protection] = IsProtected(Package) ? TEXT("Yes") : TEXT("No");
            V[Chain] = Node.Trail;
            V[Blockers] = Node.Outside;
            V[Incoming] = Names(Node.Parents);
            V[HardPaths] = Names(Node.HardOut);
            V[SoftPaths] = Names(Node.SoftOut);
            V[Status] = Filters[Node.Required ? 1 : (Node.Review || !Node.Outside.IsEmpty() || !Complete) ? 3 : 2];
            V[Reason] = Node.Evidence.IsEmpty() ? (Node.Trail.IsEmpty() ? TEXT("No known root") : TEXT("Dependency")) : Node.Evidence;
            V[Estimate] = Row->CanDelete() ? V[Bytes] : TEXT("0");
            Rows.Add(Row);
        }
        return true;
    }

    // 현재 정렬과 필터를 유지하며 따옴표를 이스케이프한다.
    FString CsvLine(const FString* Values)
    {
        FString Result;
        for (int32 I = 0; I < Count; ++I)
        {
            if (I) Result += TEXT(",");
            Result += TEXT("\"") + Values[I].Replace(TEXT("\""), TEXT("\"\"")) + TEXT("\"");
        }
        return Result + TEXT("\r\n");
    }


    // CSV와 JSON은 현재 필터 및 정렬 순서의 모든 열을 포함한다.
    FString Report(const TArray<FItem>& Rows, bool Json)
    {
        FString Header[Count];
        for (int32 I = 0; I < Count; ++I) Header[I] = Labels[I];
        if (!Json)
        {
            FString Result = CsvLine(Header);
            for (const auto& Row : Rows) Result += CsvLine(Row->Cells);
            return Result;
        }
        FString Result;
        auto Writer = TJsonWriterFactory<>::Create(&Result);
        Writer->WriteArrayStart();
        for (const auto& Row : Rows)
        {
            Writer->WriteObjectStart();
            for (int32 I = 0; I < Count; ++I)
            {
                const FString& Value = Row->Cells[I];
                if (I >= Bytes && I <= Estimate && Value.IsNumeric()) Writer->WriteValue(Header[I], FCString::Atoi64(*Value));
                else Writer->WriteValue(Header[I], Value);
            }
            Writer->WriteObjectEnd();
        }
        Writer->WriteArrayEnd();
        Writer->Close();
        return Result;
    }

    // 설치 경로와 외부 공급자 정보는 추측하지 않고 사용자 관리 목록을 우선한다.
    FString FScan::Manifest() const
    {
        FString Result = TEXT("# Asset recovery\n\nInstall the listed packs at their original paths. Verify versions and source URLs before installation. Reopen the editor and run All assets, then check Missing and Needs Review. Unknown does not mean optional.\n\n")
            TEXT("| Asset | Source URL | Installation path | Purpose | Required / Optional | Detected packages |\n|---|---|---|---|---|---:|\n");
        auto Escape = [](FString S)
        {
            return S.IsEmpty() ? FString(TEXT("Unknown")) : S.Replace(TEXT("|"), TEXT("\\|")).Replace(TEXT("\n"), TEXT(" ")).Replace(TEXT("\r"), TEXT(""));
        };
        for (const auto& Pack : Packs)
        {
            FString Root = TEXT("/Game/") + Pack.Folder.Mid(8);
            if (!Root.EndsWith(TEXT("/"))) Root += TEXT("/");
            int32 Found = 0;
            for (const auto& Pair : Nodes) if (Pair.Key.ToString().StartsWith(Root)) ++Found;
            Result += FString::Printf(TEXT("| %s | %s | %s | %s | %s | %d |\n"), *Escape(Pack.Title), *Escape(Pack.Url),
                *Escape(Pack.Folder), *Escape(Pack.Purpose), *Escape(Pack.Requirement), Found);
        }
        if (Packs.IsEmpty()) Result += TEXT("\nNo recovery records. Check Config/AssetAuditSources.json.\n");
        Result += TEXT("\n## Missing dependencies\n\n");
        TArray<FString> Missing = MissingPaths.Array();
        Missing.Sort();
        for (const FString& P : Missing) Result += TEXT("- ") + Escape(P) + TEXT("\n");
        return Result;
    }
}
