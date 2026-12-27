# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
#
# Frees disk space on a GitHub-hosted windows-2022 runner by removing large
# preinstalled toolchains ORBVERSE does not need. Never touches Visual Studio,
# the Windows SDK, Python, 7-Zip, Git or Node. Every removal is guarded.
# Usage: pwsh scripts/free_disk.ps1 [-MinFreeGB 100]
#   Does nothing if the C: drive already has at least MinFreeGB free.
param([int]$MinFreeGB = 100)

function Get-FreeGB { [math]::Round((Get-PSDrive C).Free / 1GB, 1) }

$before = Get-FreeGB
Write-Host "[orbverse-disk] free_disk.ps1: C: free before = $before GB (threshold $MinFreeGB GB)"
if ($before -ge $MinFreeGB) {
  Write-Host '[orbverse-disk] enough space, skipping cleanup'
  exit 0
}

$paths = @(
  'C:\Android',
  'C:\ghcup',
  'C:\hostedtoolcache\windows\go',
  'C:\hostedtoolcache\windows\Ruby',
  'C:\hostedtoolcache\windows\PyPy',
  'C:\hostedtoolcache\windows\CodeQL',
  'C:\Program Files\dotnet\sdk',
  'C:\Program Files\Haskell',
  'C:\Program Files\Microsoft SQL Server',
  'C:\Program Files\PostgreSQL',
  'C:\Program Files\MongoDB',
  'C:\Program Files\R',
  'C:\Program Files\Google\Chrome',
  'C:\Program Files\Mozilla Firefox',
  'C:\Strawberry',
  'C:\Julia',
  'C:\Miniconda',
  'C:\rtools44',
  'C:\selenium',
  'C:\tools\php'
)
foreach ($p in $paths) {
  if (Test-Path $p) {
    $t = Get-Date
    # cmd's rd is much faster than Remove-Item on large trees
    cmd /c "rd /s /q `"$p`"" 2>$null
    Write-Host ("[orbverse-disk] removed {0} in {1:n0}s" -f $p, ((Get-Date) - $t).TotalSeconds)
  }
}
if (Get-Command docker -ErrorAction SilentlyContinue) {
  docker system prune -af 2>$null | Out-Null
}
$after = Get-FreeGB
Write-Host "[orbverse-disk] free_disk.ps1: C: free after = $after GB (gained $([math]::Round($after - $before, 1)) GB)"
exit 0
