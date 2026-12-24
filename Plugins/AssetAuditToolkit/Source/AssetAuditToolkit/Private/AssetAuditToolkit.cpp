#include "CoreMinimal.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetManagerEditorModule.h"
#include "Engine/AssetManager.h"
#include "Engine/World.h"
#include "DesktopPlatformModule.h"
#include "IDesktopPlatform.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Views/SListView.h"
#include "Widgets/Views/SHeaderRow.h"
#include "Widgets/Text/STextBlock.h"
#include "WorkspaceMenuStructure.h"
#include "WorkspaceMenuStructureModule.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/ScopedSlowTask.h"
#include "Misc/AutomationTest.h"

#include "AuditModel.h"
#include "ContentBrowserModule.h"
#include "IContentBrowserSingleton.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "UObject/UObjectHash.h"
#include "FileHelpers.h"
#include "ObjectTools.h"
#include "AssetToolsModule.h"
#include "IAssetTools.h"
#include "UObject/ObjectRedirector.h"
#include "Misc/MessageDialog.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Serialization/JsonSerializer.h"

namespace AssetAudit
{
    // 화면에 보이는 행만 생성한다.
    class SEntry final : public SMultiColumnTableRow<FItem>
    {
        FItem Record;
    public:
        SLATE_BEGIN_ARGS(SEntry) {}
        SLATE_END_ARGS()
        void Construct(const FArguments&, const TSharedRef<STableViewBase>& Owner, FItem Item)
        {
            Record = Item;
            SMultiColumnTableRow<FItem>::Construct(FSuperRowType::FArguments().Padding(3), Owner);
        }
        TSharedRef<SWidget> GenerateWidgetForColumn(const FName& Column) override
        {
            for (int32 I = 0; I < Count; ++I)
            {
                if (Column == FName(Labels[I]))
                {
                    FText Value = FText::FromString(Record->Cells[I]);
                    return SNew(STextBlock).Text(Value).ToolTipText(Value);
                }
            }
            return SNullWidget::NullWidget;
        }
    };

    // 선택한 행과 정리 미리보기는 스캔 또는 필터 변경 시 폐기한다.
    class SAudit final : public SCompoundWidget
    {
        FScan Data;
        TArray<FItem> VisibleRows;
        TSharedPtr<SListView<FItem>> List;
        TSharedPtr<SEditableTextBox> Folder;
        TSharedPtr<STextBlock> Message;
        TSharedPtr<SMultiLineEditableTextBox> Details;
        FString Query, LastScope;
        int32 Filter = 0, SortIndex = Path;
        EColumnSortMode::Type Mode = EColumnSortMode::Ascending;

        static IContentBrowserSingleton& Browser()
        {
            return FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser").Get();
        }

        void Note(const FString& Text) { Message->SetText(FText::FromString(Text)); }
        void Show(const FString& Text) { Details->SetText(FText::FromString(Text)); }

        void Describe(FItem Item, ESelectInfo::Type)
        {
            FString Text;
            if (Item)
            {
                for (int32 I = 0; I < Count; ++I)
                    if (!Item->Cells[I].IsEmpty()) Text += FString(Labels[I]) + TEXT(": ") + Item->Cells[I] + TEXT("\n");
            }
            Show(Text);
        }

        void Refresh()
        {
            List->ClearSelection();
            VisibleRows.Reset();
            int64 Total = 0, Reclaim = 0;
            int32 External = 0;
            TSet<FName> Seen;
            for (const FItem& Row : Data.Rows)
            {
                if ((Filter > 0 && Filter <= 4 && Row->Cells[Status] != Filters[Filter]) ||
                    (Filter == 5 && Row->Cells[Protection] != TEXT("Yes")) ||
                    (Filter == 6 && Row->Cells[Blockers].IsEmpty()) ||
                    (Filter == 7 && (!Row->Asset.IsValid() || !Row->Asset.IsRedirector()))) continue;
                bool Match = Query.IsEmpty();
                for (const auto& Cell : Row->Cells)
                    if (Cell.Contains(Query)) { Match = true; break; }
                if (!Match) continue;
                VisibleRows.Add(Row);
                if (!Row->Cells[Blockers].IsEmpty()) ++External;
                if (Row->Asset.IsValid() && !Seen.Contains(Row->Package))
                {
                    Seen.Add(Row->Package);
                    Total += FCString::Atoi64(*Row->Cells[Bytes]);
                    Reclaim += FCString::Atoi64(*Row->Cells[Estimate]);
                }
            }
            VisibleRows.Sort([this](const FItem& A, const FItem& B)
            {
                const FString& X = A->Cells[SortIndex];
                const FString& Y = B->Cells[SortIndex];
                if (SortIndex >= Bytes && SortIndex <= Estimate)
                {
                    int64 L = FCString::Atoi64(*X), R = FCString::Atoi64(*Y);
                    if (L != R) return Mode == EColumnSortMode::Ascending ? L < R : R < L;
                }
                return Mode == EColumnSortMode::Ascending ? X < Y : Y < X;
            });
            List->RequestListRefresh();
            Note(FString::Printf(TEXT("%d / %d rows   |   %.2f MiB   |   Estimated reclaim %.2f MiB   |   %d blocked   |   Project: %d missing paths, %d review hints"),
                VisibleRows.Num(), Data.Rows.Num(), Total / 1048576., Reclaim / 1048576., External, Data.MissingPaths.Num(), Data.DynamicWarnings));
            Show(TEXT("Select a row for chains and direct edges. Diagnostics cover the whole project. Candidates require manual review."));
        }

        // 이전 결과를 정리한 뒤 새 경로의 전체 그래프를 구성한다.
        bool Scan()
        {
            FScopedSlowTask Task(1, FText::FromString(TEXT("Checking dependencies...")));
            Task.MakeDialog();
            FString Error;
            LastScope = Folder->GetText().ToString().TrimStartAndEnd();
            Data = FScan();
            bool Ok = Data.Collect(FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get(), LastScope, Error);
            if (!Ok) Data = FScan();
            Refresh();
            if (!Ok) Note(Error);
            return Ok;
        }

        void SelectedFolders()
        {
            TArray<FString> Paths;
            Browser().GetSelectedFolders(Paths);
            if (Paths.IsEmpty()) Browser().GetSelectedPathViewFolders(Paths);
            if (Paths.IsEmpty()) { Note(TEXT("Select folders in the Content Browser.")); return; }
            for (auto& P : Paths) if (P.StartsWith(TEXT("/All/"))) P.RightChopInline(4);
            Folder->SetText(FText::FromString(FString::Join(Paths, TEXT(";"))));
            Scan();
        }

        void Navigate(bool Viewer)
        {
            TArray<FAssetData> Assets;
            TArray<FName> Packages;
            for (auto& Row : List->GetSelectedItems())
                if (Row->Asset.IsValid()) { Assets.Add(Row->Asset); Packages.AddUnique(Row->Package); }
            if (Assets.IsEmpty()) { Note(TEXT("Select asset rows first.")); return; }
            if (Viewer) IAssetManagerEditorModule::Get().OpenReferenceViewerUI(Packages);
            else Browser().SyncBrowserToAssets(Assets);
        }

        void Inspect()
        {
            if (!GEditor || GEditor->PlayWorld) return;
            int32 Loaded = 0;
            for (const auto& Row : List->GetSelectedItems())
                if (Row->Asset.IsValid() && !Row->Asset.IsRedirector() && Row->Asset.GetClass() && Row->Asset.GetClass()->IsChildOf(UBlueprint::StaticClass()) && Row->Asset.GetAsset()) ++Loaded;
            if (Scan()) Show(FString::Printf(TEXT("Loaded %d selected assets. Loaded Blueprint defaults and component templates were inspected."), Loaded));
        }

        void Protect(bool Folders, bool Enable)
        {
            if (!Data.Complete || LastScope != Folder->GetText().ToString().TrimStartAndEnd() || Data.Folders.IsEmpty())
            { Note(TEXT("Run a valid scan first.")); return; }
            TArray<FString> Paths;
            if (Folders) Paths = Data.Folders;
            else for (const auto& Row : List->GetSelectedItems())
                if (Row->Asset.IsValid()) Paths.AddUnique(Row->Package.ToString());
            if (Paths.IsEmpty() || !Data.UpdateProtection(Paths, Enable))
            { Note(TEXT("Select assets or check write access to the protection file.")); return; }
            Scan();
        }

        void Export(const FString& Ext)
        {
            if (!Data.Complete || Data.Folders.IsEmpty()) { Note(TEXT("Run a scan first.")); return; }
            auto* Desktop = FDesktopPlatformModule::Get();
            TArray<FString> Files;
            const FString Pattern = Ext.ToUpper() + TEXT(" (*.") + Ext + TEXT(")|*.") + Ext;
            if (!Desktop || !Desktop->SaveFileDialog(FSlateApplication::Get().FindBestParentWindowHandleForDialogs(AsShared()),
                TEXT("Export audit"), FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()), TEXT("AssetAudit.") + Ext,
                Pattern, 0, Files) || Files.IsEmpty()) return;
            const FString Output = Ext == TEXT("md") ? Data.Manifest() : Report(VisibleRows, Ext == TEXT("json"));
            const bool Saved = FPaths::GetExtension(Files[0]).Equals(Ext, ESearchCase::IgnoreCase) &&
                !FPaths::GetCleanFilename(Files[0]).Equals(TEXT("README.md"), ESearchCase::IgnoreCase) &&
                FFileHelper::SaveStringToFile(Output, *Files[0], FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
            Note(Saved ? TEXT("Report saved.") : TEXT("Cannot write report. Check the extension and avoid README.md."));
        }

        enum class EAction { Preview, Delete, Replace, Fix };
        void Review(EAction Action);

    public:
        SLATE_BEGIN_ARGS(SAudit) {}
        SLATE_END_ARGS()
        void Construct(const FArguments&)
        {
            auto Header = SNew(SHeaderRow);
            for (int32 I : { Name, Status, Protection, Type, Bytes, Refs, Estimate, Path, Hard, Soft, Reason, Chain, Blockers, Incoming, HardPaths, SoftPaths })
            {
                Header->AddColumn(SHeaderRow::Column(FName(Labels[I])).DefaultLabel(FText::FromString(Labels[I]))
                    .ManualWidth(I == Name ? 220.f : (I == Path || I >= Reason ? 340.f : (I == Status ? 155.f : 115.f)))
                    .SortMode_Lambda([this,I]{ return SortIndex == I ? Mode : EColumnSortMode::None; })
                    .OnSort_Lambda([this,I](EColumnSortPriority::Type, const FName&, EColumnSortMode::Type NewMode)
                    { SortIndex = I; Mode = NewMode; Refresh(); }));
            }
            auto Tools = SNew(SWrapBox).UseAllottedSize(true);
            auto Add = [&Tools](const TCHAR* Label, const TCHAR* Help, TFunction<void()> Work)
            {
                Tools->AddSlot().Padding(2)[SNew(SButton).Text(FText::FromString(Label)).ToolTipText(FText::FromString(Help))
                    .OnClicked_Lambda([Work]{ Work(); return FReply::Handled(); })];
            };
            Add(TEXT("All assets"), TEXT("Scan /Game and enabled project content plugins"), [this]{ Folder->SetText(FText::FromString(TEXT("*"))); Scan(); });
            Add(TEXT("Selected folders"), TEXT("Scan Content Browser folders"), [this]{ SelectedFolders(); });
            Add(TEXT("Inspect Blueprints"), TEXT("Load selected Blueprint defaults and components, then rescan"), [this]{ Inspect(); });
            Add(TEXT("Browse"), TEXT("Locate selection in Content Browser"), [this]{ Navigate(false); });
            Add(TEXT("Reference Viewer"), TEXT("View dependencies and referencers"), [this]{ Navigate(true); });
            Add(TEXT("Protect assets"), TEXT("Persist protection for selected packages"), [this]{ Protect(false, true); });
            Add(TEXT("Unprotect assets"), TEXT("Remove exact rule for selected packages"), [this]{ Protect(false, false); });
            Add(TEXT("Protect folders"), TEXT("Persist protection for scanned roots"), [this]{ Protect(true, true); });
            Add(TEXT("Unprotect folders"), TEXT("Remove exact rule for scanned roots"), [this]{ Protect(true, false); });
            Add(TEXT("CSV"), TEXT("Export filtered rows"), [this]{ Export(TEXT("csv")); });
            Add(TEXT("JSON"), TEXT("Export filtered rows"), [this]{ Export(TEXT("json")); });
            Add(TEXT("Manifest"), TEXT("Export project installation manifest"), [this]{ Export(TEXT("md")); });
            Add(TEXT("Cleanup preview"), TEXT("Review selection or visible candidates"), [this]{ Review(EAction::Preview); });
            Add(TEXT("Delete selected"), TEXT("Recheck selected candidates before confirmation"), [this]{ Review(EAction::Delete); });
            Add(TEXT("Replace references"), TEXT("Select one source row and a same-class target in Content Browser. Keep source."), [this]{ Review(EAction::Replace); });
            Add(TEXT("Fix redirectors"), TEXT("Fix selected redirectors without deleting them"), [this]{ Review(EAction::Fix); });
            ChildSlot.Padding(8)[SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight()[
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot()[SAssignNew(Folder, SEditableTextBox).Text(FText::FromString(TEXT("/Game")))
                        .ToolTipText(FText::FromString(TEXT("Package folders separated by ; or * for all project roots")))]
                    + SHorizontalBox::Slot().AutoWidth()[SNew(SButton).Text(FText::FromString(TEXT("Scan / Validate")))
                        .OnClicked_Lambda([this]{ Scan(); return FReply::Handled(); })]
                    + SHorizontalBox::Slot()[SNew(SSearchBox).OnTextChanged_Lambda([this](const FText& Text){ Query = Text.ToString(); Refresh(); })]
                    + SHorizontalBox::Slot().AutoWidth()[SNew(SButton).Text_Lambda([this]{ return FText::FromString(FString(TEXT("Filter: ")) + Filters[Filter]); })
                        .OnClicked_Lambda([this]{ Filter = (Filter + 1) % UE_ARRAY_COUNT(Filters); Refresh(); return FReply::Handled(); })]
                ]
                + SVerticalBox::Slot().AutoHeight()[Tools]
                + SVerticalBox::Slot().AutoHeight().Padding(2,5)[SAssignNew(Message, STextBlock).AutoWrapText(true)
                    .Text(FText::FromString(TEXT("Scan saved assets. Use semicolons for multiple folders.")))]
                + SVerticalBox::Slot()[SNew(SScrollBox).Orientation(Orient_Horizontal)
                    + SScrollBox::Slot()[SNew(SBox).MinDesiredWidth(3410)[
                        SAssignNew(List, SListView<FItem>).ListItemsSource(&VisibleRows).HeaderRow(Header)
                        .SelectionMode(ESelectionMode::Multi).OnSelectionChanged(this, &SAudit::Describe)
                        .OnGenerateRow_Lambda([](FItem Item, const TSharedRef<STableViewBase>& Owner) -> TSharedRef<ITableRow>
                        { return SNew(SEntry, Owner, Item); })]]]
                + SVerticalBox::Slot().FillHeight(.32f).Padding(0,6)[SAssignNew(Details, SMultiLineEditableTextBox).IsReadOnly(true).AutoWrapText(true)]
            ];
        }
    };

    // 저장되지 않은 패키지나 PIE가 있으면 디스크 기준 판단을 변경 작업에 사용하지 않는다.
    static bool Busy()
    {
        TArray<UPackage*> Content, Maps;
        FEditorFileUtils::GetDirtyContentPackages(Content);
        FEditorFileUtils::GetDirtyWorldPackages(Maps);
        return !GEditor || GEditor->PlayWorld || !Maps.IsEmpty() || !Content.IsEmpty() ||
            FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get().IsFixupReferencersInProgress();
    }

    // 확인 직전 전체 그래프와 보호 규칙을 다시 읽고, 작업 후 누락 경로의 차이를 남긴다.
    void SAudit::Review(EAction Action)
    {
        auto Requested = List->GetSelectedItems();
        if (Requested.IsEmpty() && Action == EAction::Preview)
            for (auto& Row : VisibleRows) if (Row->CanDelete()) Requested.Add(Row);
        if (Requested.IsEmpty() || LastScope != Folder->GetText().ToString().TrimStartAndEnd())
        { Note(TEXT("Scan the current scope and select assets first.")); return; }
        if (Action != EAction::Preview && Busy())
        { Note(TEXT("Finish PIE / fixup and review unsaved maps and content first.")); return; }

        TArray<FAssetData> Target;
        if (Action == EAction::Replace) Browser().GetSelectedAssets(Target);
        if (!Scan()) return;
        if (!Data.Complete) { Note(TEXT("Source scan incomplete. Changes blocked.")); return; }

        TMap<FString,FItem> Latest;
        for (auto& Row : Data.Rows) if (Row->Asset.IsValid()) Latest.Add(Row->Cells[Path], Row);
        TArray<FAssetData> Selected;
        TSet<FName> Referencers;
        FString Summary;
        int64 Size = 0;
        bool Blocked = false;
        for (const auto& Old : Requested)
        {
            const auto Row = Latest.FindRef(Old->Cells[Path]);
            if (!Row || !Old->Asset.IsValid() || Old->Asset.AssetClassPath != Row->Asset.AssetClassPath)
            { Note(TEXT("Selection changed or contains diagnostics. Select asset rows again.")); return; }
            const FNode& Node = Data.Nodes.FindChecked(Row->Package);
            bool Allowed = Row->CanDelete();
            if (Action == EAction::Replace || Action == EAction::Fix)
            {
                Allowed = Row->Cells[Protection] == TEXT("No") && Row->Package.ToString().StartsWith(TEXT("/Game/")) &&
                    Node.Assets == 1 && (Action == EAction::Fix ? Node.Redirect : !Node.Redirect && !Node.Parents.IsEmpty());
                for (FName Parent : Node.Parents)
                {
                    if (Data.IsProtected(Parent.ToString()) || !Parent.ToString().StartsWith(TEXT("/Game/"))) Allowed = false;
                    Referencers.Add(Parent);
                }
            }
            Blocked |= !Allowed;
            Selected.Add(Row->Asset);
            Size += FCString::Atoi64(*Row->Cells[Estimate]);
            Summary += FString(Allowed ? TEXT("Eligible: ") : TEXT("Blocked: ")) + Row->Cells[Path] + TEXT("  |  ") +
                Row->Cells[Status] + TEXT("  |  Protected: ") + Row->Cells[Protection] + TEXT("  |  Inbound: ") +
                Row->Cells[Refs] + TEXT("\n") + Row->Cells[Blockers] + TEXT("\n");
        }
        const FString Stats = FString::Printf(TEXT("%d selected. Estimated reclaim %.2f MiB. %d missing paths, %d unresolved hints project-wide.\n"),
            Selected.Num(), Size / 1048576., Data.MissingPaths.Num(), Data.DynamicWarnings);
        Show(Stats + Summary);
        if (Action == EAction::Preview || Blocked)
        {
            Note(Blocked ? TEXT("Blocked entries found. No changes made.") : TEXT("Preview only. Reselect assets to request deletion."));
            return;
        }

        FString Prompt;
        if (Action == EAction::Replace)
        {
            if (Selected.Num() != 1 || Target.Num() != 1 || Target[0].IsRedirector() ||
                Target[0].AssetClassPath != Selected[0].AssetClassPath || Target[0].PackageName == Selected[0].PackageName ||
                !Target[0].PackageName.ToString().StartsWith(TEXT("/Game/")) ||
                Data.IsProtected(Target[0].PackageName.ToString()) || Referencers.Contains(Target[0].PackageName))
            { Note(TEXT("Choose one source and a distinct unprotected same-type Content Browser target without a back-reference.")); return; }
            Prompt = TEXT("Replace object references with ") + Target[0].GetObjectPathString() +
                TEXT("?\nOriginal retained. Asset editors may close. Review and save changed packages. Code and config remain unchanged.\n");
        }
        else if (Action == EAction::Fix)
            Prompt = TEXT("Fix references to these redirectors? Referencers may be saved. Keep redirectors.\n");
        else
            Prompt = TEXT("Delete the listed assets from disk? This cannot be undone. Check backups and runtime paths first. No force deletion.\n");
        if (Selected.Num() > 20) { Note(TEXT("Review at most 20 assets per change.")); return; }
        if (FMessageDialog::Open(EAppMsgType::YesNo, EAppReturnType::No, FText::FromString(Prompt + Stats + Summary)) != EAppReturnType::Yes) return;

        TArray<UObject*> Objects;
        TArray<UObjectRedirector*> Redirectors;
        for (const auto& Asset : Selected)
        {
            UObject* Object = Asset.GetAsset();
            if (!IsValid(Object) || Object->GetPathName() != Asset.GetObjectPathString() || Object->IsA<UWorld>())
            { Note(TEXT("Load failed or unsafe type. No changes made.")); return; }
            Objects.Add(Object);
            if (auto* Redirect = Cast<UObjectRedirector>(Object)) Redirectors.Add(Redirect);
        }

        // 교체 범위는 저장된 직접 참조 패키지에 한정하고 소스 삭제 옵션을 끈다.
        TSet<UObject*> Within, Excluded;
        UObject* Destination = nullptr;
        if (Action == EAction::Replace)
        {
            Destination = Target[0].GetAsset();
            if (!IsValid(Destination) || Destination->GetClass() != Objects[0]->GetClass() ||
                Destination->GetPathName() != Target[0].GetObjectPathString()) { Note(TEXT("Invalid replacement target.")); return; }
            for (FName Parent : Referencers)
            {
                UPackage* Package = LoadPackage(nullptr, *Parent.ToString(), LOAD_None);
                if (!IsValid(Package) || Package->ContainsMap())
                { Note(TEXT("Map or unavailable referencer. Replace those references manually.")); return; }
                TArray<UObject*> Parts;
                GetObjectsWithOuter(Package, Parts, EGetObjectsFlags::IncludeNestedObjects);
                for (auto* Part : Parts) if (IsValid(Part)) Within.Add(Part);
            }
            if (Within.IsEmpty()) { Note(TEXT("No editable referencers.")); return; }
        }
        // 로드된 기본값에서 새 참조가 드러나면 이전 승인은 무효다.
        if (Busy() || !Scan() || !Data.Complete) { Note(TEXT("Editor state changed. Recheck the audit.")); return; }
        for (const auto& Asset : Selected)
        {
            const FItem* Found = Data.Rows.FindByPredicate([&](const FItem& Row){ return Row->Asset == Asset; });
            if (!Found || Data.IsProtected(Asset.PackageName.ToString()) ||
                (Action == EAction::Delete && !(*Found)->CanDelete()))
            { Note(TEXT("New evidence or protection found. Aborted.")); return; }
            for (FName Parent : Data.Nodes.FindChecked(Asset.PackageName).Parents)
                if (!Referencers.Contains(Parent) || Data.IsProtected(Parent.ToString()))
                { Note(TEXT("Referencers changed. Aborted.")); return; }
        }

        const TSet<FString> Before = Data.MissingPaths;
        FString Result;
        if (Action == EAction::Delete)
        {
            // 위에서 개별 승인을 받았으므로 강제 삭제 선택지가 없는 엔진의 일반 참조 검사를 사용한다.
            int32 Deleted = ObjectTools::DeleteObjects(Objects, false);
            Result = FString::Printf(TEXT("Deleted %d / %d."), Deleted, Objects.Num());
        }
        else if (Action == EAction::Fix)
        {
            if (Redirectors.Num() != Selected.Num()) return;
            FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get().FixupReferencers(
                Redirectors, true, ERedirectFixupMode::LeaveFixedUpRedirectors);
            Result = TEXT("Fixup requested. Validate again after any outstanding saves.");
        }
        else
        {
            const auto Changes = ObjectTools::ConsolidateObjects(Destination, Objects, Within, Excluded, false);
            Result = FString::Printf(TEXT("%d dirty packages, %d invalid, %d failed. Review, save and validate again."),
                Changes.DirtiedPackages.Num(), Changes.InvalidConsolidationObjs.Num(), Changes.FailedConsolidationObjs.Num());
        }
        if (!Scan()) { Show(Result + TEXT(" Post-check pending. Run Scan / Validate.")); return; }
        FString Added;
        for (const auto& P : Data.MissingPaths) if (!Before.Contains(P)) Added += P + TEXT("\n");
        Show(Result + FString::Printf(TEXT("\nSaved dependency check: %d missing before, %d after. New paths:\n"),
            Before.Num(), Data.MissingPaths.Num()) + (Added.IsEmpty() ? TEXT("None") : Added));
    }
}

#if WITH_DEV_AUTOMATION_TESTS
// 디스크를 변경하지 않고 순환 참조, 보호 경계, 미해결 경로 및 내보내기를 확인한다.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAssetAuditTest, "AssetAuditToolkit.GraphAndCsv", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAssetAuditTest::RunTest(const FString&)
{
    using namespace AssetAudit;
    FScan Model;
    Model.Folders.Add(TEXT("/Game/A"));
    Model.ProtectedPaths = Model.Folders;
    Model.Nodes.Add(TEXT("/Game/Root")).Required = true;
    Model.Nodes[TEXT("/Game/Root")].HardOut.Add(TEXT("/Game/A/B"));
    auto& B = Model.Nodes.Add(TEXT("/Game/A/B"));
    B.Outside = TEXT("/Game/Root -> /Game/A/B");
    B.SoftOut.Add(TEXT("/Game/A/C"));
    Model.Nodes.Add(TEXT("/Game/A/C")).HardOut.Add(TEXT("/Game/A/B"));
    Model.Nodes.Add(TEXT("/Game/Dynamic/One"));
    Model.Hint(TEXT("/Game/Dynamic/%s"), TEXT("C++"), false, true);
    Model.Issue(TEXT("/Game/Missing"), TEXT("Example"), true);
    Model.Propagate();
    const auto& C = Model.Nodes.FindChecked(TEXT("/Game/A/C"));
    TestTrue(TEXT("Recursive graph"), C.Required && C.Trail.Contains(TEXT("soft")) && !C.Outside.IsEmpty());
    TestTrue(TEXT("Protection"), Model.IsProtected(TEXT("/Game/A/B")) && !Model.IsProtected(TEXT("/Game/AA")));
    TestTrue(TEXT("Dynamic prefix"), Model.Nodes[TEXT("/Game/Dynamic/One")].Review);
    TestTrue(TEXT("Missing"), Model.Manifest().Contains(TEXT("/Game/Missing")));
    FString Fields[Count];
    Fields[0] = TEXT("a,\"b");
    TestTrue(TEXT("Quotes"), CsvLine(Fields).StartsWith(TEXT("\"a,\"\"b\",")));
    TArray<TSharedPtr<FJsonValue>> Parsed;
    TestTrue(TEXT("JSON"), FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Report(Model.Rows, true)), Parsed) && Parsed.Num() == 2);
    auto& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get();
    Registry.WaitForCompletion();
    FScan Real;
    FString Error;
    TestTrue(TEXT("Scan"), Real.Collect(Registry, TEXT("*"), Error));
    int32 Maps = 0, Candidates = 0, Ready = 0;
    for (const auto& Row : Real.Rows)
    {
        if (Row->Cells[Type] == TEXT("World"))
        {
            ++Maps;
            TestEqual(TEXT("Map root"), Row->Cells[Status], FString(TEXT("Required")));
        }
        if (Row->Cells[Status] == Filters[2]) ++Candidates;
        if (Row->CanDelete()) ++Ready;
    }
    AddInfo(FString::Printf(TEXT("Audit packages=%d maps=%d candidates=%d eligible=%d missing=%d hints=%d packs=%d"),
        Real.Nodes.Num(), Maps, Candidates, Ready, Real.MissingPaths.Num(), Real.DynamicWarnings, Real.Packs.Num()));
    TestTrue(TEXT("Maps found"), Maps > 0);
    return true;
}
#endif
// 창 메뉴의 단일 도킹 탭을 관리한다.
class FAssetAuditToolkitModule final : public IModuleInterface
{
    const FName TabId = TEXT("AssetAuditToolkit");

    // 명령줄 작업에서는 슬레이트를 초기화하지 않는다.
    virtual void StartupModule() override
    {
        if (!IsRunningCommandlet())
        {
            FGlobalTabmanager::Get()->RegisterNomadTabSpawner(TabId,
                FOnSpawnTab::CreateRaw(this, &FAssetAuditToolkitModule::OpenTab))
                .SetDisplayName(FText::FromString(TEXT("Asset Audit Toolkit")))
                .SetGroup(WorkspaceMenu::GetMenuStructure().GetDeveloperToolsProfilingCategory());
        }
    }

    // 모듈 코드가 해제되기 전에 위젯과 생성 콜백을 분리한다.
    virtual void ShutdownModule() override
    {
        if (!IsRunningCommandlet() && FSlateApplication::IsInitialized())
        {
            auto Tabs = FGlobalTabmanager::Get();
            Tabs->UnregisterNomadTabSpawner(TabId);
            if (auto Tab = Tabs->FindExistingLiveTab(FTabId(TabId)))
            {
                Tab->SetContent(SNullWidget::NullWidget);
                Tab->RequestCloseTab();
            }
        }
    }

    // 탭 수명 동안 하나의 검사 세션을 유지한다.
    TSharedRef<SDockTab> OpenTab(const FSpawnTabArgs&)
    {
        return SNew(SDockTab).TabRole(ETabRole::NomadTab)[SNew(AssetAudit::SAudit)];
    }
};

IMPLEMENT_MODULE(FAssetAuditToolkitModule, AssetAuditToolkit)
