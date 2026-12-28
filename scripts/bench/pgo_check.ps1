# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
<#
.SYNOPSIS
PGO diagnostic for an ORBVERSE build tree (docs/SPEED-PLAN.md 4.1.2 and the
"PGO check - correction" in its Implementation status section).

.DESCRIPTION
Counting profile warnings in the ninja log cannot work: Chromium 159's
build/config/compiler/pgo/BUILD.gn passes -Wno-profile-instr-unprofiled,
-Wno-profile-instr-out-of-date and -Wno-backend-plugin. Instead this script
recompiles a few hot translation units with those warnings turned back on
(output thrown away) and counts what clang reports:
  * "out of date" / "profile data may be out of date": the Chrome PGO profile
    no longer matches our sources or our clang (LLVM 23.1 vs Google clang,
    SPEED-PLAN 15 Q3);
  * "no profile data available": functions or files the profile misses.
It also checks the V8 builtins PGO profile (x64-rl.profile) exists.

Needs a tree where `gn gen` ran and the generated headers of the sample TUs
exist (an in-progress relay archive, build-artifact, is enough for base/ and
usually for v8/ and blink/). TUs that fail for another reason (missing
generated header) are reported as "not compiled" and do not fail the check.
Never part of the build relay: used by the pgo-check job of bench-x64.yml.

.PARAMETER Src
The Chromium source root (build\src), containing out\Default.

.PARAMETER Out
Directory for pgo-warnings.txt and pgo-summary.md.
#>
param(
  [Parameter(Mandatory = $true)][string]$Src,
  [string]$Out = 'pgo'
)

$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force $Out | Out-Null
$Out = (Resolve-Path $Out).Path
$warnings = Join-Path $Out 'pgo-warnings.txt'
$summary = Join-Path $Out 'pgo-summary.md'
Set-Content -Path $warnings -Value '' -Encoding utf8

$outDir = Join-Path $Src 'out\Default'
$ninja = Join-Path $Src 'third_party\ninja\ninja.exe'
if (-not (Test-Path $outDir)) { throw "no out\Default in $Src (gn gen has not run)" }
if (-not (Test-Path $ninja)) { throw "ninja not found at $ninja" }

$lines = @('# PGO check', '')

# 1. V8 builtins PGO profile (SPEED-PLAN 4.1.2; Windows hosts need -rl).
$v8Profile = Join-Path $Src 'v8\tools\builtins-pgo\profiles\x64-rl.profile'
if (Test-Path $v8Profile) {
  $lines += "- V8 builtins profile: present ($((Get-Item $v8Profile).Length) bytes)"
} else {
  $lines += '- V8 builtins profile: **MISSING** (builtins lose PGO; fail stage 1 on this)'
}

# 2. Chrome PGO profile in args.gn / the profile directory.
$pgoDir = Join-Path $Src 'chrome\build\pgo_profiles'
$profdata = @(Get-ChildItem $pgoDir -Filter '*.profdata' -ErrorAction SilentlyContinue)
$lines += "- Chrome PGO profiles in chrome\build\pgo_profiles: $($profdata.Count) ($(($profdata | ForEach-Object Name) -join ', '))"
$lines += ''
$lines += '| TU | result | out of date | no profile data | other profile warnings |'
$lines += '|---|---|---|---|---|'

# 3. Recompile hot TUs with the profile warnings re-enabled.
$tus = @(
  'obj/base/base/values.obj',
  'obj/v8/v8_base_without_compiler/objects.obj',
  'obj/third_party/blink/renderer/core/core/document.obj'
)
$totalOutOfDate = 0
$totalNoData = 0
foreach ($tu in $tus) {
  $cmd = & $ninja -C $outDir -t commands -s $tu 2>$null | Select-Object -Last 1
  if (-not $cmd) {
    $lines += "| $tu | no such target | | | |"
    continue
  }
  $cmd = $cmd `
    -replace '-Wno-profile-instr-out-of-date', '-Wprofile-instr-out-of-date' `
    -replace '-Wno-profile-instr-unprofiled', '-Wprofile-instr-unprofiled' `
    -replace '-Wno-backend-plugin', '-Wbackend-plugin' `
    -replace '/Fo\S+', '/FoNUL' `
    -replace '(^|\s)-o\s+\S+', '$1-o NUL'
  # Windows compile commands may start with `ninja -t msvc -e environment.x64
  # --`: load that environment block here and run the compiler directly.
  if ($cmd -match '^\s*\S*ninja(\.exe)?\s+-t\s+msvc\s+-e\s+(\S+)\s+--\s+(.*)$') {
    $envFile = Join-Path $outDir $Matches[2]
    $cmd = $Matches[3]
    foreach ($kv in ([IO.File]::ReadAllText($envFile) -split "`0")) {
      if ($kv -match '^([^=]+)=(.*)$') {
        Set-Item -Path "env:$($Matches[1])" -Value $Matches[2]
      }
    }
  }
  if ($cmd -notmatch '^\s*("[^"]+"|\S+)\s+(.*)$') {
    $lines += "| $tu | cannot parse command | | | |"
    continue
  }
  $exe = $Matches[1].Trim('"')
  # Compile command lines can pass cmd.exe's 8191-character limit: hand the
  # arguments to clang-cl in a response file.
  $rsp = Join-Path $Out 'tu.rsp'
  Set-Content -Path $rsp -Value $Matches[2] -Encoding ascii
  Push-Location $outDir
  $saved = $ErrorActionPreference
  $ErrorActionPreference = 'Continue'
  try {
    $output = @(& $exe "@$rsp" 2>&1 | ForEach-Object { "$_" })
    $exit = $LASTEXITCODE
  } catch {
    $output = @("$_")
    $exit = -1
  } finally {
    $ErrorActionPreference = $saved
    Pop-Location
  }
  $profileLines = @($output | Select-String -Pattern 'profile' | ForEach-Object { $_.Line })
  Add-Content -Path $warnings -Value "## $tu (exit $exit)" -Encoding utf8
  Add-Content -Path $warnings -Value $profileLines -Encoding utf8
  $outOfDate = @($profileLines | Where-Object { $_ -match 'out of date' }).Count
  $noData = @($profileLines | Where-Object { $_ -match 'no profile data' }).Count
  $other = $profileLines.Count - $outOfDate - $noData
  if ($exit -ne 0) {
    $firstError = @($output | Select-String -Pattern 'error' | Select-Object -First 1 | ForEach-Object { $_.Line })
    $lines += "| $tu | not compiled (exit $exit): $($firstError -join ' ' -replace '\|', '/') | $outOfDate | $noData | $other |"
  } else {
    $lines += "| $tu | compiled | $outOfDate | $noData | $other |"
    $totalOutOfDate += $outOfDate
    $totalNoData += $noData
  }
}
$lines += ''
$lines += "Total on compiled TUs: $totalOutOfDate out of date, $totalNoData without profile data."
$lines += 'Many "out of date" warnings on hot TUs mean the Chrome profile does not fit this'
$lines += 'toolchain: answer docs/SPEED-PLAN.md section 15 Q3 (Google clang package).'
Set-Content -Path $summary -Value $lines -Encoding utf8
Get-Content $summary
