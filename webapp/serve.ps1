param(
    [int]$Port = 8080
)

$python = "$env:LOCALAPPDATA\Programs\Python\Python312\python.exe"
if (-not (Test-Path $python)) {
    $python = "python"
}

Write-Host "Serving Web App at http://localhost:$Port" -ForegroundColor Green
Write-Host "Tip for Android Chrome over USB: adb reverse tcp:$Port tcp:$Port" -ForegroundColor Cyan
& $python -m http.server $Port --directory $PSScriptRoot
