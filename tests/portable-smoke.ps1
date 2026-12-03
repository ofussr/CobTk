# Run the bundled integration test from a relocated path outside MSYS2.
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
if (-not (Test-Path -LiteralPath (Join-Path $root 'bin\core-api.exe') -PathType Leaf)) {
    throw 'Bundle the core-api.exe test before running this check.'
}
$temp = Join-Path ([System.IO.Path]::GetTempPath()) ('CobTk portable ' + [guid]::NewGuid().ToString('N'))
$names = @('PATH','TCL_LIBRARY','TK_LIBRARY','TCLLIBPATH','COB_CONFIG_DIR','COB_COPY_DIR','COB_LIBRARY_PATH','COB_RUNTIME_CONFIG','MSYSTEM','MINGW_PREFIX','MSYS2_PATH_TYPE')
$previous = @{}
foreach ($name in $names) { $previous[$name] = [Environment]::GetEnvironmentVariable($name, 'Process') }
try {
    New-Item -ItemType Directory -Path $temp | Out-Null
    $relocated = Join-Path $temp 'Relocated bundle'
    Copy-Item -LiteralPath $root -Destination $relocated -Recurse -Force
    foreach ($name in $names) { [Environment]::SetEnvironmentVariable($name, $null, 'Process') }
    $env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
    Push-Location -LiteralPath $temp
    try {
        $exe = Join-Path $relocated 'bin\core-api.exe'
        $output = & $exe 2>&1
        $code = $LASTEXITCODE
        $output | ForEach-Object { Write-Host $_ }
        if ($code -ne 0 -or ($output -join "`n") -notmatch 'PASS: COBOL facade') {
            throw "Portable integration test failed (exit $code)."
        }
        Write-Host 'PASS: relocated Windows bundle, no MSYS2 on PATH'
    } finally { Pop-Location }
} finally {
    foreach ($name in $names) { [Environment]::SetEnvironmentVariable($name, $previous[$name], 'Process') }
    if (Test-Path -LiteralPath $temp) { Remove-Item -LiteralPath $temp -Recurse -Force }
}
