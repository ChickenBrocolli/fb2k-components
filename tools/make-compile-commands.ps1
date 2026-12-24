# Writes compile_commands.json at the repository root so clangd can follow the code
# (go to definition, find uses) with the same include folders and defines as the build.
# The settings come from MSBuild itself (-getItem), not from reading the .vcxproj files by hand.
# Run again after adding or removing source files or changing project settings.

param([string]$Configuration = 'Release')

$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$msbuild = & $vswhere -products * -latest -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
if (-not $msbuild) { throw 'MSBuild not found. Install Visual Studio 2022 Build Tools.' }

$projects = @(
	'components\foo_groupplaylist\src\foo_groupplaylist.vcxproj',
	'components\foo_groupplaylist\tests\group_model_tests.vcxproj'
)

function Split-List([string]$text) {
	@($text -split ';' | Where-Object { $_ -ne '' } | Select-Object -Unique)
}

$entries = foreach ($project in $projects) {
	$json = & $msbuild (Join-Path $repo $project) /p:Configuration=$Configuration /p:Platform=x64 -nologo -getItem:ClCompile
	if ($LASTEXITCODE -ne 0) { throw "MSBuild could not read $project" }
	$items = ($json | Out-String | ConvertFrom-Json).Items.ClCompile

	foreach ($item in $items) {
		$arguments = @('clang-cl', '--target=x86_64-pc-windows-msvc', '/TP')
		if ($item.LanguageStandard) { $arguments += '/std:' + ($item.LanguageStandard -replace '^stdcpp', 'c++') }
		switch ($item.ExceptionHandling) {
			'Sync'  { $arguments += '/EHsc' }
			'Async' { $arguments += '/EHa' }
		}
		$arguments += @($item.AdditionalOptions -split '\s+' | Where-Object { $_ -ne '' })
		$arguments += @(Split-List $item.PreprocessorDefinitions | ForEach-Object { '/D' + $_ })
		$arguments += @(Split-List $item.AdditionalIncludeDirectories | ForEach-Object { '/I' + $_.TrimEnd('\') })
		$arguments += $item.FullPath

		[ordered]@{
			directory = Split-Path -Parent $item.FullPath
			file      = $item.FullPath
			arguments = $arguments
		}
	}
}

$output = Join-Path $repo 'compile_commands.json'
[IO.File]::WriteAllText($output, (ConvertTo-Json @($entries) -Depth 4), (New-Object Text.UTF8Encoding $false))
Write-Host "Wrote $(@($entries).Count) files to $output"
