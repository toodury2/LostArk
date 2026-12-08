[CmdletBinding()]
param(
    [ValidateSet('Full','Build','Blueprint','Gameplay','HUD')][string]$Mode = 'Full',
    [string[]]$Scenario,
    [string]$EngineRoot,
    [ValidateRange(1,180)][int]$BuildTimeoutMinutes = 45,
    [ValidateRange(1,120)][int]$EditorTimeoutMinutes = 15,
    [switch]$ListScenarios
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$verification = Join-Path $PSScriptRoot 'Verification'
$root = Split-Path -Parent $PSScriptRoot
$project = Join-Path $root 'LostArk.uproject'
$manifest = Get-Content (Join-Path $verification 'scenarios.json') -Raw -Encoding UTF8 | ConvertFrom-Json
$known = @{}
foreach ($item in $manifest) {
    if ($known.ContainsKey($item.id) -or $item.id -notmatch '^[a-z][a-z0-9-]*$' -or
        $item.profile -notin @('NullRHI','Rendered','Manual') -or
        ($item.profile -ne 'Manual' -and $item.module -notmatch '^[a-z][a-z0-9_]*$')) {
        throw "잘못된 시나리오 정의: $($item.id)"
    }
    $known[$item.id] = $item
}
if ($ListScenarios) {
    $manifest | Select-Object id, @{Name='groups';Expression={$_.groups -join ', '}}, profile, target
    return
}
if ($Scenario -and $PSBoundParameters.ContainsKey('Mode')) { throw '-Scenario와 -Mode는 각각 단독으로 지정하세요.' }
foreach ($id in $Scenario) {
    if (-not $known.ContainsKey($id)) { throw "알 수 없는 시나리오: $id. -ListScenarios로 확인하세요." }
}
$selected = @(if ($Scenario) { $manifest | Where-Object { $_.id -in $Scenario } }
    elseif ($Mode -eq 'Full') { $manifest }
    elseif ($Mode -ne 'Build') { $manifest | Where-Object { $Mode -in $_.groups } })

. (Join-Path $verification 'Utilities/Execution.ps1')
$utf8 = [Text.UTF8Encoding]::new($false)
$startedAt = [DateTimeOffset]::Now
$elapsed = [Diagnostics.Stopwatch]::StartNew()
$runId = $startedAt.ToString('yyyy-MM-dd_HHmmss') + '_' + [guid]::NewGuid().ToString('N').Substring(0,8)
$runDir = Join-Path $root "Saved/Verification/$runId"
$report = Join-Path $root "Docs/Reports/$($runId)_Local_Verification_Report.md"
$null = New-Item -ItemType Directory -Path $runDir
$null = New-Item -ItemType Directory -Force -Path (Split-Path -Parent $report)

$head = '확인 불가'
$gitStatus = @('Git 상태 확인 전')
$association = '확인 불가'
$version = '확인 불가'
$configInputs = @()
$selection = if ($Scenario) { $Scenario -join ', ' } else { $Mode }
$results = [ordered]@{build=(New-Result 'NOT RUN' '빌드 전')}
foreach ($item in $selected) {
    $results[$item.id] = if ($item.profile -eq 'Manual') {
        New-Result 'MANUAL TEST REQUIRED' '운영 문서의 화면 비교 절차 참조'
    } else { New-Result 'NOT RUN' '선행 단계 미완료' }
}
$sha = [Security.Cryptography.SHA256]::Create()
try { $key = [BitConverter]::ToString($sha.ComputeHash($utf8.GetBytes($root.ToLowerInvariant()))).Replace('-','') }
finally { $sha.Dispose() }
$mutex = [Threading.Mutex]::new($false, "Local\LostArkVerify_$key")
$locked = $false
try {
    try { $locked = $mutex.WaitOne(0) } catch [Threading.AbandonedMutexException] { $locked = $true }
    if (-not $locked) { throw '동일 프로젝트의 검증이 실행 중입니다.' }
    $head = (& git --no-optional-locks -C $root rev-parse HEAD | Out-String).Trim()
    if ($LASTEXITCODE -ne 0) { throw 'Git HEAD 조회 실패' }
    $gitStatus = @(& git --no-optional-locks -C $root status --porcelain=v1 --untracked-files=all)
    if ($LASTEXITCODE -ne 0) { throw 'Git 작업 트리 조회 실패' }
    if (-not $gitStatus.Count) { $gitStatus = @('변경 없음') }
    [IO.File]::WriteAllLines((Join-Path $runDir 'working-tree.txt'), [string[]]$gitStatus, $utf8)

    $association = (Get-Content -LiteralPath $project -Raw | ConvertFrom-Json).EngineAssociation
    $configInputs = @(Get-Item -LiteralPath $project
                      Get-ChildItem -LiteralPath (Join-Path $root 'Config') -Filter '*.ini' -File)
    $configInputs = @(foreach ($file in $configInputs) {
        $hash = Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256
        "$($file.FullName.Substring($root.Length + 1))  $($hash.Hash)"
    })
    [IO.File]::WriteAllLines((Join-Path $runDir 'project-config-sha256.txt'), [string[]]$configInputs, $utf8)
    $automated = @($selected | Where-Object { $_.profile -ne 'Manual' })
    if ($Mode -eq 'Build' -or $automated.Count) {
        Assert-EditorClosed
        $engine = Resolve-UnrealEngine $association $EngineRoot
        $version = "$($engine.Version) · $($engine.Editor)"
        if (-not (Test-Path -LiteralPath (Join-Path $root 'Source/LostArkEditor.Target.cs') -PathType Leaf)) {
            throw 'LostArkEditor.Target.cs를 찾지 못했습니다.'
        }
        Write-Host 'LostArkEditor Win64 Development 증분 빌드를 실행합니다.'
        $buildLog = Join-Path $runDir 'Build.log'
        $argsForBuild = '/d /s /c ""{0}" LostArkEditor Win64 Development "-Project={1}" -WaitMutex -NoHotReloadFromIDE "-Log={2}""' -f $engine.Build,$project,$buildLog
        $execution = Invoke-VerificationProcess "$env:SystemRoot\System32\cmd.exe" $argsForBuild 'Build-process.log' $BuildTimeoutMinutes -Console
        $results['build'] = Read-BuildResult $execution $buildLog
    } else {
        $version = '미실행'
        $results['build'] = New-Result 'NOT APPLICABLE' '수동 항목만 선택됨'
    }

    $blocked = if ($results['build'].Status -ne 'PASS') { '선행 빌드 미통과' } else { '' }
    foreach ($profile in @('NullRHI','Rendered')) {
        $batch = @($automated | Where-Object { $_.profile -eq $profile })
        if (-not $batch.Count) { continue }
        if ($blocked) {
            foreach ($item in $batch) { $results[$item.id] = New-Result 'NOT RUN' $blocked }
            continue
        }
        $runner = Join-Path $verification 'editor_runner.py'
        if (-not (Test-Path -LiteralPath $runner -PathType Leaf)) { throw "Editor 실행 스크립트 누락: $runner" }
        $eligible = @(foreach ($item in $batch) {
            $module = Join-Path $verification "Scenarios/$($item.module).py"
            if (-not (Test-Path -LiteralPath $module -PathType Leaf)) {
                $results[$item.id] = New-Result 'FAIL' "시나리오 스크립트 누락: $module"
            } else { $item }
        })
        $includesBlueprint = 'blueprints' -in @($batch | ForEach-Object { $_.id })
        if ($includesBlueprint -and $results['blueprints'].Status -eq 'FAIL') {
            $blocked = '선행 Blueprint 스크립트 누락'
            foreach ($item in $eligible) { $results[$item.id] = New-Result 'NOT RUN' $blocked }
            continue
        }
        if (-not $eligible.Count) { continue }
        Assert-EditorClosed
        Write-Host "$profile Editor에서 $($eligible.Count)개 시나리오를 실행합니다."
        $events = Join-Path $runDir "$profile.jsonl"
        $request = Join-Path $runDir "$profile-request.json"
        [IO.File]::WriteAllText($request, (@{events=$events;scenarios=$eligible} | ConvertTo-Json -Depth 6), $utf8)
        $log = Join-Path $runDir "$profile.log"
        $argsForEditor = '"{0}" -EnablePlugins=PythonScriptPlugin -unattended -nosplash -NoSound -NoSourceControl -skipcompile "-ExecutePythonScript={1}" "-abslog={2}"' -f $project,$runner,$log
        if ($profile -eq 'NullRHI') { $argsForEditor += ' -NullRHI' }
        $execution = Invoke-VerificationProcess $engine.Editor $argsForEditor "$profile-process.log" $EditorTimeoutMinutes -Request $request
        $logName = if (Test-Path -LiteralPath $log) { "$profile.log" } else { "$profile-process.log" }
        $failure = Read-EditorResults $eligible $events $logName $execution
        if ($failure) {
            $results["editor-$profile"] = New-Result 'FAIL' $failure $execution.Seconds $logName
            $blocked = "이전 Editor 실행 중단: $failure"
        } elseif ($includesBlueprint -and $results['blueprints'].Status -ne 'PASS') {
            $blocked = '선행 Blueprint 검증 미통과'
        }
    }
} catch {
    $results['infrastructure'] = New-Result 'FAIL' $_.Exception.Message
} finally {
    try { Write-VerificationReport } finally {
        if ($locked) { $mutex.ReleaseMutex() }
        $mutex.Dispose()
    }
}
Write-Host "검증 보고서 $report"
$statuses = @($results.Values | ForEach-Object { $_.Status })
$statuses | Group-Object | ForEach-Object { Write-Host "$($_.Name) $($_.Count)" }
if ('FAIL' -in $statuses) { exit 1 }
if ($statuses | Where-Object { $_ -in @('NOT RUN','NOT VERIFIED','MANUAL TEST REQUIRED') }) { exit 2 }
exit 0
