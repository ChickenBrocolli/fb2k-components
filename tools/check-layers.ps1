# Checks that each folder of components\foo_groupplaylist\src includes only the folders below it.
# The layers and why each file sits where it does: docs\foo_groupplaylist\src-restructure.md (part A).
# Files right in src: stdafx.h and resource.h may be included from anywhere, and component.cpp may include anything.
# Exit code 1 means some file includes a folder it may not.

$ErrorActionPreference = 'Stop'
$source = Join-Path (Split-Path -Parent $PSScriptRoot) 'components\foo_groupplaylist\src'

$below = @{
	'common'      = @()
	'text'        = @()
	'scrolling'   = @()
	'controls'    = @()
	'columns'     = @('common')
	'groups'      = @('common', 'text')
	'settings'    = @('common', 'scrolling')
	'ratings'     = @('common', 'scrolling', 'settings')
	'language'    = @('common', 'text', 'columns')
	'view'        = @('common', 'text', 'scrolling', 'controls', 'columns', 'groups', 'settings', 'ratings', 'language')
	'preset_editor' = @('common', 'text', 'scrolling', 'controls', 'columns', 'groups', 'settings', 'ratings', 'language', 'view')
	'preferences' = @('common', 'text', 'scrolling', 'controls', 'columns', 'groups', 'settings', 'ratings', 'language', 'view', 'preset_editor')
}

$problems = @()
foreach ($folder in Get-ChildItem $source -Directory) {
	if (-not $below.ContainsKey($folder.Name)) {
		$problems += "$($folder.Name)\: a folder with no layer. Add it to check-layers.ps1 and src-restructure.md."
		continue
	}
	foreach ($file in Get-ChildItem $folder.FullName -Include *.h, *.cpp -Recurse) {
		$number = 0
		foreach ($line in Get-Content -Encoding UTF8 $file.FullName) {
			$number++
			if ($line -notmatch '^\s*#include "([^"/]+)/[^"]+"') { continue }
			$target = $Matches[1]
			if ($target -ne $folder.Name -and $below[$folder.Name] -notcontains $target) {
				$problems += "$($folder.Name)\$($file.Name):$number includes $target\, which is not below $($folder.Name)\."
			}
		}
	}
}

if ($problems) {
	$problems | ForEach-Object { Write-Output $_ }
	exit 1
}
Write-Output 'layers: every include points to the same folder or one below it'
exit 0
