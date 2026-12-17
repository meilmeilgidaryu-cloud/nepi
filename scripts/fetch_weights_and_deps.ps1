#Requires -Version 5.1
<#
.SYNOPSIS
  Download Visual C++ Redistributable, ONNX Runtime DLL package, and Multi-Head weights.
  Empty / unset weight URLs -> generate valid-enough dummy .onnx placeholders so CI still completes.
#>

[CmdletBinding()]
param(
    [string]$OutDir = "",
    [string]$OrtVersion = "1.17.1",
    [switch]$ForceRedownload
)

$ErrorActionPreference = "Stop"

# ---------------------------------------------------------------------------
# Configuration — fill real weight URLs when available; leave empty for dummy fallback
# ---------------------------------------------------------------------------
$WeightBaseUrl = ""   # e.g. "https://example.com/piano-ssm-xl/weights"

$WeightFiles = @(
    @{ Year = "2004"; File = "PianoSSM_XL_MH_2004_44100.onnx"; Url = "" },
    @{ Year = "2006"; File = "PianoSSM_XL_MH_2006_44100.onnx"; Url = "" },
    @{ Year = "2008"; File = "PianoSSM_XL_MH_2008_44100.onnx"; Url = "" },
    @{ Year = "2009"; File = "PianoSSM_XL_MH_2009_44100.onnx"; Url = "" },
    @{ Year = "2011"; File = "PianoSSM_XL_MH_2011_44100.onnx"; Url = "" },
    @{ Year = "2013"; File = "PianoSSM_XL_MH_2013_44100.onnx"; Url = "" },
    @{ Year = "2014"; File = "PianoSSM_XL_MH_2014_44100.onnx"; Url = "" },
    @{ Year = "2015"; File = "PianoSSM_XL_MH_2015_44100.onnx"; Url = "" },
    @{ Year = "2017"; File = "PianoSSM_XL_MH_2017_44100.onnx"; Url = "" },
    @{ Year = "2018"; File = "PianoSSM_XL_MH_2018_44100.onnx"; Url = "" }
)

# ---------------------------------------------------------------------------
# Paths
# ---------------------------------------------------------------------------
if (-not $OutDir) {
    $RepoRoot = Resolve-Path (Join-Path $PSScriptRoot "..")
    $OutDir = $RepoRoot.Path
} else {
    $OutDir = (Resolve-Path $OutDir).Path
}

$ModelsDir   = Join-Path $OutDir "models"
$DepsDir     = Join-Path $OutDir "deps"
$RuntimeDir  = Join-Path $OutDir "runtime_payload"
$VcRedistDir = Join-Path $DepsDir "vcredist"

New-Item -ItemType Directory -Force -Path $ModelsDir, $DepsDir, $RuntimeDir, $VcRedistDir | Out-Null

function Write-Info([string]$msg) { Write-Host "[fetch] $msg" }

function Get-UrlFile([string]$Url, [string]$Dest) {
    if (-not $Url) { return $false }
    Write-Info "Downloading $Url -> $Dest"
    try {
        Invoke-WebRequest -Uri $Url -OutFile $Dest -UseBasicParsing
        return (Test-Path $Dest) -and ((Get-Item $Dest).Length -gt 0)
    } catch {
        Write-Warning "Download failed: $Url — $($_.Exception.Message)"
        return $false
    }
}

# Minimal ONNX-like protobuf shell so tools treat the file as present.
# Not a real model; InferenceEngine treats load failure as placeholder.
function New-DummyOnnx([string]$Path, [string]$Year) {
    $marker = [System.Text.Encoding]::ASCII.GetBytes("NEPI_DUMMY_ONNX_HEAD_$Year`0")
    # Prepend a few nulls + ONNX magic-ish header comment for size > 64 bytes
    $pad = New-Object byte[] 128
    [Array]::Copy($marker, 0, $pad, 0, [Math]::Min($marker.Length, 128))
    [System.IO.File]::WriteAllBytes($Path, $pad)
    Write-Info "Dummy weight: $Path"
}

# ---------------------------------------------------------------------------
# 1) Visual C++ Redistributable (x64)
# ---------------------------------------------------------------------------
$VcUrl  = "https://aka.ms/vs/17/release/vc_redist.x64.exe"
$VcPath = Join-Path $VcRedistDir "vc_redist.x64.exe"

if ($ForceRedownload -or -not (Test-Path $VcPath)) {
    if (-not (Get-UrlFile $VcUrl $VcPath)) {
        Write-Warning "VC++ redist download failed — installer will skip runtime bootstrap if missing"
    } else {
        Write-Info "VC++ Redistributable saved: $VcPath"
    }
} else {
    Write-Info "VC++ Redistributable already present: $VcPath"
}

if (Test-Path $VcPath) {
    Copy-Item $VcPath (Join-Path $RuntimeDir "vc_redist.x64.exe") -Force
}

# ---------------------------------------------------------------------------
# 2) ONNX Runtime Windows x64 package (DLL)
# ---------------------------------------------------------------------------
$OrtName    = "onnxruntime-win-x64-$OrtVersion"
$OrtUrl     = "https://github.com/microsoft/onnxruntime/releases/download/v$OrtVersion/$OrtName.zip"
$OrtZip     = Join-Path $DepsDir "$OrtName.zip"
$OrtExtract = Join-Path $DepsDir $OrtName

if ($ForceRedownload) {
    if (Test-Path $OrtZip)     { Remove-Item $OrtZip -Force }
    if (Test-Path $OrtExtract) { Remove-Item $OrtExtract -Recurse -Force }
}

if (-not (Test-Path (Join-Path $OrtExtract "lib\onnxruntime.dll"))) {
    if (-not (Test-Path $OrtZip)) {
        if (-not (Get-UrlFile $OrtUrl $OrtZip)) {
            throw "ONNX Runtime download failed: $OrtUrl"
        }
    }
    if (Test-Path $OrtExtract) { Remove-Item $OrtExtract -Recurse -Force }
    Expand-Archive -Path $OrtZip -DestinationPath $DepsDir -Force
}

$OrtDll = Join-Path $OrtExtract "lib\onnxruntime.dll"
if (-not (Test-Path $OrtDll)) {
    throw "onnxruntime.dll not found under $OrtExtract"
}
Copy-Item $OrtDll (Join-Path $RuntimeDir "onnxruntime.dll") -Force
Write-Info "ONNX Runtime DLL: $OrtDll"

# Expose for subsequent workflow steps
Write-Output "ORT_ROOT=$OrtExtract"
if ($env:GITHUB_ENV) {
    echo "ORT_ROOT=$OrtExtract" | Out-File -FilePath $env:GITHUB_ENV -Append -Encoding utf8
}

# ---------------------------------------------------------------------------
# 3) Multi-Head weights (real URL or dummy fallback)
# ---------------------------------------------------------------------------
$manifestSrc = Join-Path $ModelsDir "models_manifest.json"
if (-not (Test-Path $manifestSrc)) {
    Write-Warning "models_manifest.json missing in models/ — continuing with weights only"
}

foreach ($w in $WeightFiles) {
    $dest = Join-Path $ModelsDir $w.File
    $url = $w.Url
    if (-not $url -and $WeightBaseUrl) {
        $url = "$WeightBaseUrl/$($w.File)"
    }

    $ok = $false
    if ($url) {
        if ($ForceRedownload -or -not (Test-Path $dest) -or (Get-Item $dest).Length -lt 32) {
            $ok = Get-UrlFile $url $dest
        } else {
            $ok = $true
            Write-Info "Weight present: $dest"
        }
    }

    if (-not $ok) {
        # Non-fatal fallback — keep CI / installer packaging green
        New-DummyOnnx -Path $dest -Year $w.Year
    }
}

Write-Info "Models directory:"
Get-ChildItem $ModelsDir | ForEach-Object { Write-Host ("  {0,12}  {1}" -f $_.Length, $_.Name) }

Write-Info "Runtime payload:"
Get-ChildItem $RuntimeDir | ForEach-Object { Write-Host ("  {0,12}  {1}" -f $_.Length, $_.Name) }

Write-Info "Done."
exit 0
