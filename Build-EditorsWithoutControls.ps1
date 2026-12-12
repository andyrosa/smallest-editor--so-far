# Each executable is built from its own source so the two sizes are independent.
$ErrorActionPreference = 'Stop'
$compiler = (Get-Command clang.exe -CommandType Application).Source
$common = @('--target=x86_64-w64-windows-gnu', '-Oz', '-Wall', '-Wextra', '-Werror',
    '-nostdlib', '-fno-builtin', '-fno-asynchronous-unwind-tables', '-Wl,--entry=start', '-Wl,--strip-all',
    '-Wl,--no-insert-timestamp', '-lkernel32', '-luser32', '-lshell32')
$buildFolder = Join-Path 'C:\dfc\temp' ('editors-without-controls-' + [guid]::NewGuid())
$null = New-Item -ItemType Directory -Path $buildFolder
$originalTemp = $env:TEMP
$originalTmp = $env:TMP
try {
    $env:TEMP = $buildFolder
    $env:TMP = $buildFolder
    foreach ($target in 'window', 'console') {
        $options = @('-mwindows', '-lgdi32')
        if ($target -eq 'console') { $options = @('-mconsole') }
        $source = Join-Path $PSScriptRoot "$target-editor-without-controls.c"
        $image = Join-Path $buildFolder "$target-editor-without-controls.exe"
        & $compiler @common @options $source -o $image
        $status = $LASTEXITCODE
        if ($status -ne 0) { throw "clang failed for $target with exit code $status" }
        $bytes = [IO.File]::ReadAllBytes($image)
        if ($bytes.Length -lt 2 -or $bytes[0] -ne 77 -or $bytes[1] -ne 90) {
            throw "Invalid executable for $target"
        }
        $destination = Join-Path $PSScriptRoot "$target-editor-without-controls.exe"
        Copy-Item -LiteralPath $image -Destination $destination -Force
        Write-Output "$destination = $($bytes.Length) bytes"
    }
} finally {
    $env:TEMP = $originalTemp
    $env:TMP = $originalTmp
    foreach ($name in 'window-editor-without-controls.exe', 'console-editor-without-controls.exe') {
        $image = Join-Path $buildFolder $name
        if (Test-Path -LiteralPath $image) { Remove-Item -LiteralPath $image }
    }
    [IO.Directory]::Delete($buildFolder, $false)
}
