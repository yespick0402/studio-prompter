$ErrorActionPreference = 'Stop'
function Check { if ($LASTEXITCODE -ne 0) { throw "Native command failed: $LASTEXITCODE" } }
$root = (Get-Location).Path
$stage = Join-Path $root 'package-stage'
$out = Join-Path $root 'package-out'
$verify = Join-Path $root 'package-verify'
foreach ($p in @($stage,$out,$verify)) { New-Item -ItemType Directory -Path $p -Force | Out-Null }
Copy-Item 'native-build/Release/PrompterEngineLab.exe' $stage
$exe = Join-Path $stage 'PrompterEngineLab.exe'
$deploy = (Get-Command windeployqt.exe -ErrorAction Stop).Source
$help = & $deploy --help | Out-String
$argsDeploy = @('--release','--no-translations','--no-compiler-runtime','--no-opengl-sw','--no-system-d3d-compiler')
if ($help -match '--no-system-dxc-compiler') { $argsDeploy += '--no-system-dxc-compiler' }
& $deploy @argsDeploy $exe; Check
foreach ($dir in @('tls','networkinformation','sqldrivers','multimedia','position','geoservices')) {
  $p=Join-Path $stage $dir
  if (Test-Path $p) { Remove-Item $p -Recurse -Force }
}
Get-ChildItem $stage -Filter '*.dll' -File | ForEach-Object {
  if ($_.Name -notmatch '^Qt6[A-Za-z0-9]+\.dll$') { throw "Unexpected third-party runtime: $($_.Name)" }
}
if ((Get-Item $exe).VersionInfo.ProductVersion -ne '0.5.80') { throw "Windows version mismatch" }
Copy-Item 'native/packaging/README_TEST.txt' $stage
Copy-Item 'native/packaging/THIRD_PARTY_NOTICES.txt' $stage
Copy-Item 'qt-notices' (Join-Path $stage 'QT_NOTICES') -Recurse
Set-Content -Path (Join-Path $stage 'qt.conf') -Encoding ascii -Value @('[Paths]','Prefix=.','Plugins=.')
python native/packaging/package_checks.py manifest $stage windows-x64 $env:GITHUB_SHA; Check
python native/packaging/package_checks.py verify $stage; Check
$zip=Join-Path $out 'StudioPrompter-EngineLab-0.5.80-windows-x64.zip'
Compress-Archive -Path "$stage\*" -DestinationPath $zip -CompressionLevel Optimal
Expand-Archive -Path $zip -DestinationPath $verify
python native/packaging/package_checks.py verify $verify; Check
$hash=(Get-FileHash -Path $zip -Algorithm SHA256).Hash.ToLowerInvariant()
Set-Content -Path "$zip.sha256" -Encoding ascii -Value "$hash  $([IO.Path]::GetFileName($zip))"
Write-Host "PACKAGE_SHA256 $hash"
$env:PATH="$env:SystemRoot\System32;$env:SystemRoot"
foreach($name in @('QT_PLUGIN_PATH','QT_QPA_PLATFORM_PLUGIN_PATH','QML2_IMPORT_PATH','QML_IMPORT_PATH','QTDIR','QT_ROOT_DIR','QT_QPA_PLATFORM')){Remove-Item "Env:$name" -ErrorAction SilentlyContinue}
$env:QT_QUICK_BACKEND='software'
$report=Join-Path $out 'integration-report.txt'
$p=Start-Process -FilePath (Join-Path $verify 'PrompterEngineLab.exe') -ArgumentList @('--integration', ('"'+$report+'"')) -WorkingDirectory $verify -PassThru
if (-not $p.WaitForExit(240000)) { $p.Kill(); throw 'Package launch timeout' }
if (Test-Path $report) { Get-Content $report }
if ($p.ExitCode -ne 0) { throw "Package launch failed: $($p.ExitCode)" }
if (!(Test-Path $report) -or !(Select-String -Path $report -Pattern "^INTEGRATION_PASS checks=" -Quiet)) { throw "Missing integration PASS" }
if (!(Select-String -Path $report -Pattern '^UI_SETTINGS_INLINE_PASS keys=1 conflict=1 navigation=1 discard=1 presets=1 refresh=1 diagnostics=1$' -Quiet)) { throw "Missing inline settings PASS" }
if (!(Select-String -Path $report -Pattern '^UI_FORMAT_BUTTONS_PASS checkable=7 icons=5$' -Quiet)) { throw "Missing format button PASS" }
if (!(Select-String -Path $report -Pattern '^UI_COLOR_PICKER_PASS drag=1 favorite_drop=1 invalid_outside=1 ' -Quiet)) { throw "Missing favorite drag PASS" }
if (!(Select-String -Path $report -Pattern '^FORMAT_KEYS_PASS custom=1 migration=1 selection=1 whole=1 scope=1 toolbar=1$' -Quiet)) { throw "Missing format keys PASS" }
if (!(Select-String -Path $report -Pattern '^SPEED_STEPS_PASS increments=1 persistence=1 old_table=1 output_scope=1 active_zero=1$' -Quiet)) { throw "Missing speed steps PASS" }
Write-Host "PACKAGE_INTEGRATION_PASS"

# Separate isolated packaged processes exercise Qt fractional scale.
foreach ($scale in @('1.25','1.5')) {
  $env:QT_SCALE_FACTOR=$scale
  $dpiReport=Join-Path $out "dpi-$scale.txt"
  $p=Start-Process -FilePath (Join-Path $verify 'PrompterEngineLab.exe') -ArgumentList @('--ui-dpi-probe', ('"'+$dpiReport+'"')) -WorkingDirectory $verify -PassThru
  if (-not $p.WaitForExit(60000)) { $p.Kill(); throw 'UI DPI probe timeout' }
  if (Test-Path $dpiReport) { Get-Content $dpiReport }
  Write-Host "UI_DPI_PROCESS scale=$scale exit=$($p.ExitCode)"
  if ($p.ExitCode -ne 0 -or !(Test-Path $dpiReport) -or !(Select-String -Path $dpiReport -Pattern '^UI_DPI_PASS$' -Quiet)) { throw "UI DPI probe failed: $scale" }
}
Remove-Item Env:QT_SCALE_FACTOR -ErrorAction SilentlyContinue
Write-Host 'PACKAGE_DPI_PASS'
