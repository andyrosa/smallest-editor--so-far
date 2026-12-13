param(
    [string] $Output = (Join-Path $PSScriptRoot 'WinUIEditor.exe')
)
$ErrorActionPreference = 'Stop'
if (Test-Path -LiteralPath $Output) {
    $outputCheck = [IO.File]::Open($Output, [IO.FileMode]::Open, [IO.FileAccess]::ReadWrite, [IO.FileShare]::None)
    $outputCheck.Dispose()
}
$buildDirectory = Join-Path 'C:\dfc\temp' ('winui-editor-build-' + [guid]::NewGuid().ToString('N'))
$buildLog = Join-Path 'C:\dfc\temp' ('winui-editor-build-' + [guid]::NewGuid().ToString('N') + '.log')
try {
    New-Item -ItemType Directory -Path $buildDirectory | Out-Null
    $project = Join-Path $PSScriptRoot 'winui\WinUIEditor.csproj'
    $publishDirectory = Join-Path $buildDirectory 'publish'
    $intermediateDirectory = (Join-Path $buildDirectory 'obj') + '\'
    $binaryDirectory = (Join-Path $buildDirectory 'bin') + '\'
    $ErrorActionPreference = 'Continue'
    & dotnet publish $project --configuration Release --output $publishDirectory `
        "-p:BaseIntermediateOutputPath=$intermediateDirectory" "-p:BaseOutputPath=$binaryDirectory" `
        2>&1 | Tee-Object -FilePath $buildLog
    $publishExitCode = $LASTEXITCODE
    $ErrorActionPreference = 'Stop'
    if ($publishExitCode -ne 0) { throw "WinUI build failed with exit code $publishExitCode; log: $buildLog" }
    $files = @(Get-ChildItem -LiteralPath $publishDirectory -File -Recurse)
    if ($files.Count -ne 1 -or $files[0].Name -ne 'WinUIEditor.exe') {
        throw "Expected one self-contained WinUIEditor.exe; found $($files.Count) files; log: $buildLog"
    }
    Copy-Item -LiteralPath $files[0].FullName -Destination $Output
    Write-Output ("{0} = {1} bytes" -f $Output, (Get-Item -LiteralPath $Output).Length)
} finally {
    $resolvedDirectory = [IO.Path]::GetFullPath($buildDirectory)
    if (-not $resolvedDirectory.StartsWith('C:\dfc\temp\winui-editor-build-', [StringComparison]::OrdinalIgnoreCase)) {
        throw "Unexpected build directory: $resolvedDirectory"
    }
    if (Test-Path -LiteralPath $resolvedDirectory) { Remove-Item -LiteralPath $resolvedDirectory -Recurse -Force }
}
