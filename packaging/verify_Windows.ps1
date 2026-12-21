param([Parameter(Mandatory)][string] $Directory)

$ErrorActionPreference = 'Stop'

function Get-VerifiedSigner([string] $Path) {
    $signature = Get-AuthenticodeSignature -LiteralPath $Path
    $cert = $signature.SignerCertificate
    if (-not $cert -or $signature.SignatureType -ne 'Authenticode') {
        throw "Missing embedded signature on $Path"
    }

    # PowerShell maps CERT_E_UNTRUSTEDROOT to UnknownError. Permit only that
    # specific Windows error for the self-signed test certificate on main.
    $untrustedTestRoot = $env:GITHUB_REF -eq 'refs/heads/main' -and
        $cert.Subject -eq $cert.Issuer -and $signature.Status -eq 'UnknownError' -and
        $signature.StatusMessage -eq [ComponentModel.Win32Exception]::new(0x800B0109).Message
    if ($signature.Status -ne 'Valid' -and -not $untrustedTestRoot) {
        throw "Invalid signature on $Path ($($signature.StatusMessage))"
    }
    Write-Host "$Path — $($cert.Subject) ($($signature.Status))"
    return $cert.Thumbprint
}

$variants = 'x86-64', 'x86-64-AVX2', 'arm64'
$installers = @(Get-ChildItem -LiteralPath $Directory -Filter '*.msi' -File -Recurse)
if ($installers.Count -ne $variants.Count) {
    throw "Expected three signed MSIs, found $($installers.Count)"
}

$signer = $null
foreach ($variant in $variants) {
    $msi = Join-Path $Directory "$env:PRODUCT_NAME-$env:VERSION-Windows-$variant.msi"
    $thumbprint = Get-VerifiedSigner $msi
    if ($signer -and $signer -ne $thumbprint) {
        throw "Unexpected signer on $msi"
    }
    $signer = $thumbprint

    # Decompile without running the installer, including the ARM64 build on x64.
    $output = Join-Path $env:RUNNER_TEMP "verify-$variant"
    wix msi decompile $msi -x $output -o "$output.wxs" -sui
    if ($LASTEXITCODE) { throw "Failed to extract $msi" }
    [xml] $package = Get-Content -LiteralPath "$output.wxs" -Raw
    $files = $package.SelectNodes("//*[local-name()='File']")
    foreach ($extension in 'exe', 'dll', 'vst3') {
        $name = "$env:PRODUCT_NAME.$extension"
        $matchesByName = @($files | Where-Object { $_.GetAttribute('Name') -eq $name })
        if ($matchesByName.Count -ne 1) { throw "Expected exactly one $name in $msi" }

        # WiX extracts compressed files by File table ID. Give the PE a standard
        # extension for Windows signature verification, including the VST3 module.
        $id = $matchesByName[0].GetAttribute('Id')
        $binary = Join-Path $output ($name -replace '\.vst3$', '.vst3.dll')
        Copy-Item -LiteralPath (Join-Path $output "File/$id") -Destination $binary
        if ((Get-VerifiedSigner $binary) -ne $signer) {
            throw "Signer of $name differs from $msi"
        }
    }
}
