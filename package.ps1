# Builds Calloo from scratch and puts everything it needs into one folder and a zip file.
# Usage: powershell -ExecutionPolicy Bypass -File package.ps1
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\scripts\Slipway.ps1"

# The package contains the Slipway of external/Slipway, which must be the one that was tested.
$working = Join-Path (Split-Path $PSScriptRoot) 'Slipway'
if (Test-Path "$working\.git") {
    $tested = & git -C $working rev-parse HEAD
    $packed = & git -C "$PSScriptRoot\external\Slipway" rev-parse HEAD
    if ((& git -C $working status --porcelain -- . ':!CLAUDE.md') -or $tested -ne $packed) {
        throw 'Slipway has changed. Commit and push it, then update external\Slipway.'
    }
}

# Folders of its own, so that no files of earlier builds end up in the package.
$output = "$PSScriptRoot\build\Package"
foreach ($old in $output, "$PSScriptRoot\build\obj\Package") {
    if (Test-Path $old) { Remove-Item -Recurse -Force $old }
}
Invoke-MSBuild -Project "$PSScriptRoot\src\Calloo.App\Calloo.App.vcxproj" -Configuration 'Release' -Properties '-p:CallooPackage=true'

$folder = "$output\Calloo"
Copy-Item -Recurse "$output\Calloo.App" $folder
# Only needed for linking and debugging.
Remove-Item "$folder\*" -Include '*.pdb', '*.lib', '*.exp', '*.ilk'
# Belongs to a restart function of the Windows App SDK that Calloo does not use.
Remove-Item "$folder\RestartAgent.exe"
# WinUI brings its own texts in more than 80 languages. Only those that Calloo speaks are needed.
$languages = 'cs-CZ', 'de-DE', 'en-us', 'es-ES', 'fi-FI', 'fr-FR', 'hu-HU', 'id-ID', 'it-IT', 'ja-JP', 'ko-KR', 'nb-NO',
             'nl-NL', 'pl-PL', 'pt-BR', 'ro-RO', 'ru-RU', 'sv-SE', 'tr-TR', 'uk-UA', 'vi-VN', 'zh-CN'
foreach ($language in $languages) {
    if (-not (Test-Path "$folder\$language\*.dll.mui")) { throw "WinUI has no texts for $language." }
}
Get-ChildItem $folder -Directory |
    Where-Object { $_.Name -notin $languages -and (Test-Path "$($_.FullName)\*.dll.mui") } |
    Remove-Item -Recurse

# Other computers may lack the C++ runtime.
$runtime = @(Get-ChildItem "$(Get-VisualStudioPath)\VC\Redist\MSVC\*\x64\Microsoft.VC145.CRT" -Directory | Sort-Object FullName)
if ($runtime.Count -eq 0) { throw 'The C++ runtime (Microsoft.VC145.CRT) was not found in Visual Studio.' }
Copy-Item "$($runtime[-1].FullName)\*.dll" $folder

# The licenses of icons and sound are already there. These belong to the libraries.
$licenses = @{
    'microsoft.windows.cppwinrt\*\LICENSE'              = 'LICENSE-cppwinrt.txt'
    'microsoft.windows.implementationlibrary\*\LICENSE' = 'LICENSE-wil.txt'
    'microsoft.windowsappsdk.winui\*\license.txt'       = 'LICENSE-windows-app-sdk.txt'
    'microsoft.windowsappsdk.winui\*\NOTICE.txt'        = 'NOTICE-winui.txt'
    'microsoft.windowsappsdk.base\*\NOTICE.txt'         = 'NOTICE-windows-app-sdk.txt'
    'microsoft.web.webview2\*\LICENSE.txt'              = 'LICENSE-webview2.txt'
    'microsoft.web.webview2\*\NOTICE.txt'               = 'NOTICE-webview2.txt'
}
foreach ($license in $licenses.GetEnumerator()) {
    $source = @(Get-Item "$PSScriptRoot\packages\$($license.Key)" | Sort-Object FullName)
    if ($source.Count -eq 0) { throw "License not found: $($license.Key)" }
    Copy-Item $source[-1].FullName "$folder\licenses\$($license.Value)"
}

$version = (Get-Item "$folder\Calloo.exe").VersionInfo.ProductVersion
$zip = "$output\Calloo-$version-x64.zip"
# Not Compress-Archive: it writes backslashes into the paths, which violates the zip format.
& "$env:SystemRoot\System32\tar.exe" -a -cf $zip -C $output 'Calloo'
if ($LASTEXITCODE -ne 0) { throw "Creating the zip file failed (exit code $LASTEXITCODE)." }
Write-Host "Program folder: $folder" -ForegroundColor Green
Write-Host "Zip file:       $zip" -ForegroundColor Green
