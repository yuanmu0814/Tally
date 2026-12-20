#requires -Version 7.2
# Build the portable executable from the very source zip that will be published.
[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

function Write-TallyArchive {
    param([string]$OutputFile, [string]$Base, [System.Collections.IDictionary]$Entries)
    $zip = [IO.Compression.ZipFile]::Open($OutputFile, [IO.Compression.ZipArchiveMode]::Create)
    try {
        foreach ($name in $Entries.Keys) {
            $path = Join-Path $Base $Entries[$name]
            $entry = $zip.CreateEntry($name, [IO.Compression.CompressionLevel]::Optimal)
            $entry.LastWriteTime = [DateTimeOffset]::new(2000,1,1,0,0,0,[TimeSpan]::Zero)
            $inputFile = [IO.File]::OpenRead($path)
            try {
                $output = $entry.Open()
                try { $inputFile.CopyTo($output) } finally { $output.Dispose() }
            } finally {
                $inputFile.Dispose()
            }
        }
    } finally {
        $zip.Dispose()
    }
}

$root = Split-Path -Parent $PSScriptRoot
Push-Location -LiteralPath $root
try {
    # Limit the archive to reviewed project files, including dotfiles. Never
    # pack build outputs, the entire working directory or untracked files.
    $paths = @(git -c core.quotepath=false ls-files --cached)
    if ($LASTEXITCODE -ne 0 -or $paths.Count -eq 0) { throw 'Run from a Git checkout with the release files tracked.' }
    git diff --quiet --no-ext-diff --
    if ($LASTEXITCODE -ne 0) { throw 'Review unstaged source changes before packaging.' }
    $source = [ordered]@{}
    foreach ($file in $paths) {
        if ($file -cnotmatch '^(?:[A-Za-z_.0-9-]+\.md|LICENSE|Makefile|\.gitignore|\.gitattributes|\.github/[\w./-]+\.(?:md|yml)|src/[\w.-]+\.(?:hpp|h|cpp|manifest|def|rc)|tests/[\w.-]+\.cpp|tools/(?:[\w.-]+\.cpp|package\.ps1)|docs/[\w./-]+\.md|docs/images/[\w.-]+\.(?:svg|png)|assets/(?:README\.md|regions\.bin|world\.bin)|licenses/COPYING\.MinGW-w64-runtime\.txt)$') {
            throw "Review unexpected tracked file before adding it to the release list: $file"
        }
        $source[$file] = $file
    }

    $resource = Get-Content -LiteralPath 'src/app.rc' -Raw
    if ($resource -notmatch 'VALUE "ProductVersion", "(\d+\.\d+\.\d+)\\0"') { throw 'Missing product version' }
    $version = $Matches[1]
    $shortVersion = $version -replace '\.0$',''
    $prefix = "Tally-$shortVersion"
    $stage = Join-Path $root ('build/package-' + [guid]::NewGuid().ToString('N'))
    $tree = Join-Path $stage 'source'
    # Keep release files separate from a running development build.
    $out = Join-Path $root "release/v$version"
    [void][IO.Directory]::CreateDirectory($stage)
    $sourceZip = Join-Path $stage "$prefix-source.zip"
    $portableZip = Join-Path $stage "$prefix-win64.zip"
    Write-TallyArchive $sourceZip $root $source
    [IO.Compression.ZipFile]::ExtractToDirectory($sourceZip, $tree)

    Push-Location -LiteralPath $tree
    try {
        make -j2 all test
        if ($LASTEXITCODE -ne 0) { throw 'Build or tests failed in extracted source tree' }
        $exe = Get-Item -LiteralPath 'dist/Tally.exe'
        if ($exe.VersionInfo.ProductName -ne 'Tally' -or $exe.VersionInfo.ProductVersion -ne $version) {
            throw 'Version metadata does not match the source tree'
        }
    } finally {
        Pop-Location
    }

    $portable = [ordered]@{
        'Tally.exe' = 'dist/Tally.exe'
        'README.md' = 'docs/GUIDE.md'
        'PRIVACY.md' = 'docs/PRIVACY.md'
        'LICENSE' = 'LICENSE'
        'THIRD_PARTY_NOTICES.md' = 'THIRD_PARTY_NOTICES.md'
        'assets/README.md' = 'assets/README.md'
        'licenses/COPYING.MinGW-w64-runtime.txt' = 'licenses/COPYING.MinGW-w64-runtime.txt'
    }
    Write-TallyArchive $portableZip $tree $portable
    $binaries = @($exe.FullName,$portableZip,$sourceZip)
    $checksums = foreach ($file in $binaries) {
        (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLowerInvariant() + '  ' + [IO.Path]::GetFileName($file)
    }
    $manifest = Join-Path $stage 'SHA256SUMS.txt'
    [IO.File]::WriteAllText($manifest, ($checksums -join [char]10) + [char]10, [Text.Encoding]::ASCII)
    [void][IO.Directory]::CreateDirectory($out)
    foreach ($file in ($binaries + $manifest)) {
        Copy-Item -LiteralPath $file -Destination $out -Force
    }
    Write-Output "Tally v$version release files in $out"
    Write-Output $checksums
} finally {
    Pop-Location
}
