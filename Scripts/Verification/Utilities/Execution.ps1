function Resolve-UnrealEngine {
    param([string]$Association, [string]$Override)
    $candidates = @()
    if ($Override) {
        $candidates += $Override
    } else {
        foreach ($key in @('HKCU:\Software\Epic Games\Unreal Engine\Builds',
                           "HKLM:\SOFTWARE\EpicGames\Unreal Engine\$Association",
                           "HKLM:\SOFTWARE\WOW6432Node\EpicGames\Unreal Engine\$Association")) {
            if (-not (Test-Path -LiteralPath $key)) { continue }
            $name = if ($key -like '*\Builds') { $Association } else { 'InstalledDirectory' }
            $entry = (Get-ItemProperty -LiteralPath $key).PSObject.Properties[$name]
            if ($entry -and $entry.Value) { $candidates += $entry.Value }
        }
        if ($Association -match '^\d+\.\d+$') {
            $candidates += (Join-Path $env:ProgramFiles "Epic Games\UE_$Association")
        }
    }
    foreach ($candidate in $candidates) {
        $engine = if ((Split-Path -Leaf $candidate.TrimEnd('\','/')) -eq 'Engine') { $candidate }
                  else { Join-Path $candidate 'Engine' }
        $editor = Join-Path $engine 'Binaries/Win64/UnrealEditor.exe'
        $build = Join-Path $engine 'Build/BatchFiles/Build.bat'
        $metadata = Join-Path $engine 'Build/Build.version'
        if (-not ((Test-Path -LiteralPath $editor -PathType Leaf) -and
                  (Test-Path -LiteralPath $build -PathType Leaf) -and
                  (Test-Path -LiteralPath $metadata -PathType Leaf))) { continue }
        $data = Get-Content -LiteralPath $metadata -Raw | ConvertFrom-Json
        $minor = "$($data.MajorVersion).$($data.MinorVersion)"
        if ($Association -match '^\d+\.\d+$' -and $minor -ne $Association) { continue }
        return [pscustomobject]@{Editor=(Resolve-Path -LiteralPath $editor).Path
            Build=(Resolve-Path -LiteralPath $build).Path; Version="$minor.$($data.PatchVersion)"}
    }
    throw "EngineAssociation=$Association 엔진을 찾지 못했습니다. -EngineRoot로 설치 위치를 지정하세요."
}

function Assert-EditorClosed {
    if (Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue) {
        throw '실행 중인 Unreal Editor에서 작업을 저장하고 종료한 뒤 다시 실행하세요.'
    }
}

function New-Result {
    param([string]$Status,[string]$Actual,[double]$Seconds=0,[string]$Log='',[string[]]$Evidence=@())
    [pscustomobject]@{Status=$Status;Actual=$Actual;Seconds=$Seconds;Log=$Log;Evidence=$Evidence}
}

function Invoke-VerificationProcess {
    param([string]$File,[string]$Arguments,[string]$Transcript,[int]$TimeoutMinutes,[switch]$Console,[string]$Request)
    $timer = [Diagnostics.Stopwatch]::StartNew()
    $info = [Diagnostics.ProcessStartInfo]::new()
    $info.FileName = $File
    $info.Arguments = $Arguments
    $info.WorkingDirectory = $root
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $Console.IsPresent
    $info.RedirectStandardOutput = $true
    $info.RedirectStandardError = $true
    if ($Request) { $info.EnvironmentVariables['LOSTARK_VERIFY_REQUEST'] = $Request }
    $proc = [Diagnostics.Process]::Start($info)
    try {
        $out = $proc.StandardOutput.ReadToEndAsync()
        $err = $proc.StandardError.ReadToEndAsync()
        $timedOut = -not $proc.WaitForExit($TimeoutMinutes * 60000)
        if ($timedOut -and -not $proc.HasExited) {
            # 이 호출에서 생성한 프로세스 트리만 정리한다.
            $null = & "$env:SystemRoot\System32\taskkill.exe" /PID $proc.Id /T /F 2>&1
        }
        if (-not $proc.WaitForExit(10000)) { throw "시간 초과 프로세스 종료 실패: PID $($proc.Id)" }
        if (-not [Threading.Tasks.Task]::WaitAll([Threading.Tasks.Task[]]@($out,$err),10000)) {
            throw "프로세스 출력 수집 실패: $File"
        }
        [IO.File]::WriteAllText((Join-Path $runDir $Transcript), $out.Result + [Environment]::NewLine + $err.Result, $utf8)
        [pscustomobject]@{ExitCode=$proc.ExitCode;TimedOut=$timedOut;Seconds=[math]::Round($timer.Elapsed.TotalSeconds,2)}
    } finally {
        try {
            if (-not $proc.HasExited) { $proc.Kill() }
        } finally { $proc.Dispose() }
    }
}

function Read-BuildResult($Execution,[string]$Log) {
    $available = Test-Path -LiteralPath $Log -PathType Leaf
    $build = if ($available) { Get-Content -LiteralPath $Log -Raw -Encoding UTF8 } else { '' }
    if (-not $Execution.TimedOut -and $Execution.ExitCode -eq 0 -and $build -match '(?m)^\s*Result:\s*Succeeded\b') {
        $steps = @(foreach ($step in @(@{Name='UHT';Regex='(?i)Running (?:Internal )?UnrealHeaderTool|UHT processed'},
                                         @{Name='컴파일';Regex='Compile \['}, @{Name='링크';Regex='Link \['})) {
            if ($build -match $step.Regex) { "$($step.Name) 실행" } else { "$($step.Name) 실행 기록 없음" }
        })
        return New-Result 'PASS' ("UBT 성공 · " + ($steps -join ' · ')) $Execution.Seconds 'Build.log'
    }
    $errors = @($build -split '\r?\n' | Where-Object { $_ -match '(?i)\berror\b|fatal|Result:' } | Select-Object -Last 8)
    if (-not $errors.Count) {
        $errors = @(Get-Content -LiteralPath (Join-Path $runDir 'Build-process.log') -Tail 8 -Encoding UTF8)
    }
    $file = if ($available) { 'Build.log' } else { 'Build-process.log' }
    New-Result 'FAIL' ("종료 코드 $($Execution.ExitCode), 시간 초과=$($Execution.TimedOut) · " + ($errors -join ' / ')) $Execution.Seconds $file
}

function Read-EditorResults($Batch,[string]$Events,[string]$Log,$Execution) {
    $ids = @($Batch | ForEach-Object { $_.id })
    $begun = @{}
    $received = @{}
    $complete = $false
    $protocolError = ''
    if (Test-Path -LiteralPath $Events -PathType Leaf) {
        foreach ($line in Get-Content -LiteralPath $Events -Encoding UTF8) {
            try {
                $event = ConvertFrom-Json -InputObject $line
                if ($complete) { throw '종료 표식 뒤 추가 이벤트' }
                switch ($event.event) {
                    'start' {
                        if ($event.id -notin $ids -or $begun.ContainsKey($event.id) -or $received.ContainsKey($event.id)) {
                            throw "잘못된 시작 이벤트: $($event.id)"
                        }
                        $begun[$event.id] = $true
                    }
                    'result' {
                        if ($event.id -notin $ids -or $received.ContainsKey($event.id) -or
                            (-not $begun.ContainsKey($event.id) -and $event.status -ne 'NOT RUN') -or
                            $event.status -notin @('PASS','FAIL','NOT RUN','NOT VERIFIED','NOT APPLICABLE','MANUAL TEST REQUIRED') -or
                            [string]::IsNullOrWhiteSpace($event.actual) -or $event.seconds -lt 0) {
                            throw "잘못된 결과 이벤트: $($event.id)"
                        }
                        $received[$event.id] = $event
                    }
                    'complete' { $complete = $true }
                    'fatal' { throw $event.actual }
                    default { throw "알 수 없는 이벤트: $($event.event)" }
                }
            } catch {
                $protocolError = $_.Exception.Message
                break
            }
        }
    }
    $failure = if ($Execution.TimedOut) { 'Editor 실행 제한 시간 초과' }
        elseif ($Execution.ExitCode -ne 0) { "Editor 비정상 종료 (코드 $($Execution.ExitCode))" }
        elseif ($protocolError) { "결과 스트림 오류: $protocolError" }
        elseif (-not $complete -or $received.Count -ne $ids.Count) { '완료 표식 또는 예상 결과 누락' }
        else { '' }
    foreach ($item in $Batch) {
        if ($received.ContainsKey($item.id)) {
            $row = $received[$item.id]
            $evidence = if ($row.PSObject.Properties['evidence']) { @($row.evidence) } else { @() }
            $results[$item.id] = New-Result $row.status $row.actual $row.seconds $Log $evidence
        } elseif ($begun.ContainsKey($item.id)) {
            $results[$item.id] = New-Result 'FAIL' "시작 후 결과 누락: $failure" $Execution.Seconds $Log
        } else {
            $results[$item.id] = New-Result 'NOT RUN' "실행 증거 없음: $failure" 0 $Log
        }
    }
    return $failure
}

function Format-Cell([string]$Value) {
    ($Value -replace '\r?\n','<br>') -replace '\|','\|'
}

function Write-VerificationReport {
    $lines = [Collections.Generic.List[string]]::new()
    $lines.Add('# LostArk 로컬 검증 보고서')
    $lines.Add('')
    $lines.Add("- 시작 $($startedAt.ToString('o')) · 완료 $([DateTimeOffset]::Now.ToString('o')) · 총 $([math]::Round($elapsed.Elapsed.TotalSeconds,2))초")
    $lines.Add("- 실행 선택 $selection · Editor Win64 Development · EngineAssociation=$association · 엔진 $version")
    $lines.Add("- Git HEAD $head · 원본 로그 [실행 폴더](../../Saved/Verification/$runId/)")
    if ($configInputs.Count) {
        $lines.Add("- 프로젝트 및 Config 입력 [SHA-256 기록](../../Saved/Verification/$runId/project-config-sha256.txt)")
    }
    $lines.Add('')
    $lines.Add('## 시작 시점 작업 트리')
    $lines.Add('')
    $lines.Add('~~~~text')
    foreach ($line in $gitStatus) { $lines.Add([string]$line) }
    $lines.Add('~~~~')
    $lines.Add('')
    $lines.Add('## 판정')
    $lines.Add('')
    $lines.Add((($results.Values | Group-Object Status | ForEach-Object { "$($_.Name) $($_.Count)" }) -join ' · '))
    $lines.Add('')
    $lines.Add('| 시나리오 | 대상 | 기대 | 판정 | 실제 및 제한 | 초 | 로그 |')
    $lines.Add('|---|---|---|---|---|---:|---|')
    foreach ($id in $results.Keys) {
        $row = $results[$id]
        $target = if ($known.ContainsKey($id)) { $known[$id].target } else { '현재 로컬 프로젝트' }
        $expected = if ($known.ContainsKey($id)) { $known[$id].expected }
                    elseif ($id -eq 'build') { 'UBT 증분 빌드 성공 및 필요한 UHT·컴파일·링크' }
                    else { '정상 실행과 일치하는 결과 수집' }
        $link = if ($row.Log) { "[로그](../../Saved/Verification/$runId/$($row.Log))" } else { '—' }
        $lines.Add("| $id | $(Format-Cell $target) | $(Format-Cell $expected) | $($row.Status) | $(Format-Cell $row.Actual) | $($row.Seconds) | $link |")
    }
    foreach ($id in $results.Keys) {
        $row = $results[$id]
        if (-not $row.Evidence) { continue }
        $lines.Add('')
        $lines.Add("### $id 계측")
        $lines.Add('')
        foreach ($entry in $row.Evidence) { $lines.Add("- $entry") }
    }
    $lines.Add('')
    $lines.Add('## 남은 확인')
    $lines.Add('')
    $pending = @($results.Keys | Where-Object { $results[$_].Status -in @('FAIL','NOT RUN','NOT VERIFIED','MANUAL TEST REQUIRED') })
    foreach ($id in $pending) { $lines.Add("- $id · $($results[$id].Status) · $($results[$id].Actual)") }
    if (-not $pending.Count) { $lines.Add('- 선택한 항목에서 추가 확인 필요 없음') }
    $lines.Add('- 미구현 경로와 수동 확인 절차는 [운영 문서](../Verification/README.md)를 참조한다.')
    $file = [IO.File]::Open($report, [IO.FileMode]::CreateNew)
    try {
        $writer = [IO.StreamWriter]::new($file,$utf8)
        try { foreach ($line in $lines) { $writer.WriteLine($line) } } finally { $writer.Dispose() }
    } finally { $file.Dispose() }
}
