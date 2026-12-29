# Signs a file with Azure Artifact Signing (account coldsun-signing,
# profile effigy-public-clean — see metadata.json beside this script).
# Invoked by Tauri's bundle.windows.signCommand with the target file as %1.
#
# Requirements on this machine:
#   - Azure CLI logged in (az login) as the account holding the
#     "Artifact Signing Certificate Profile Signer" role
#   - Artifact Signing Client Tools (winget: Microsoft.Azure.ArtifactSigningClientTools)
#   - Windows SDK signtool 10.0.2261.755+
param([Parameter(Mandatory = $true)][string]$File)

# The signing dlib shells out to `az`; make sure it's on PATH even when the
# parent process was started before the Azure CLI was installed.
$azDir = "C:\Program Files\Microsoft SDKs\Azure\CLI2\wbin"
if ($env:PATH -notlike "*$azDir*") { $env:PATH = "$azDir;$env:PATH" }

$signtool = "C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64\signtool.exe"
$dlib = "$env:LOCALAPPDATA\Microsoft\MicrosoftArtifactSigningClientTools\Azure.CodeSigning.Dlib.dll"
$metadata = Join-Path $PSScriptRoot "metadata.json"

# Wait for the file to be openable for writing before handing it to signtool.
#
# Tauri patches the exe with bundle-type information immediately before asking
# for a signature, and on the NSIS pass signtool regularly arrives while the
# handle from that write — or Windows Defender's scan of it — is still open.
# signtool reports "The file is being used by another process" and exits 1,
# which Tauri surfaces only as `failed to run powershell`, so the real cause is
# invisible from the build log. Waiting here is what makes the NSIS bundle
# reproducible; the MSI pass happened to win the race and never needed it.
function Wait-Unlocked([string]$path, [int]$timeoutSeconds = 60) {
  $deadline = (Get-Date).AddSeconds($timeoutSeconds)
  while ((Get-Date) -lt $deadline) {
    try {
      $stream = [System.IO.File]::Open(
        $path, [System.IO.FileMode]::Open,
        [System.IO.FileAccess]::ReadWrite, [System.IO.FileShare]::None)
      $stream.Close()
      return $true
    } catch { Start-Sleep -Milliseconds 500 }
  }
  return $false
}

if (-not (Wait-Unlocked $File)) {
  Write-Host "sign.ps1: $File stayed locked for 60s; signing anyway."
}

# /tr timestamping is mandatory: Artifact Signing certs are valid for only
# three days; the RFC3161 timestamp keeps signatures valid after expiry.
#
# Retry on the lock specifically. A signing-service failure is a real error and
# breaks out immediately rather than burning four more attempts on it.
$attempts = 5
for ($i = 1; $i -le $attempts; $i++) {
  $out = & $signtool sign /v /fd SHA256 /tr "http://timestamp.acs.microsoft.com" `
    /td SHA256 /dlib $dlib /dmdf $metadata $File 2>&1
  $code = $LASTEXITCODE
  $out | Out-String | Write-Host

  if ($code -eq 0) { break }
  if (($out | Out-String) -notmatch 'being used by another process') { break }
  if ($i -lt $attempts) {
    Write-Host "sign.ps1: file locked, retry $i of $($attempts - 1) in $($i * 2)s"
    Start-Sleep -Seconds ($i * 2)
    Wait-Unlocked $File | Out-Null
  }
}

exit $code
