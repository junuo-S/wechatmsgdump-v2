$ErrorActionPreference = 'Stop'
$repoRoot = (& git rev-parse --show-toplevel).Trim()
$relativeFiles = & git -C $repoRoot ls-files
$violations = New-Object 'System.Collections.Generic.List[string]'
$allowedHex = @(
    '000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f',
    '000102030405060708090a0b0c0d0e0f',
    '53514c69746520666f726d6174203300',
    '19780d9cdf84d0944cf9a318666703b89ab6629c'
)
$syntheticFixtureFiles = @(
    'Coding/tests/msgcore/decrypt/reader_test.cpp',
    'Coding/tests/msgcore/decrypt/decryptor_test.cpp',
    'Coding/tests/msgcore/integration/real_decrypt_test.cpp',
    'Coding/tests/msgcore/view/viewcodec_test.cpp',
    'Coding/tests/msgui/qml/test_emojitext.qml'
)
$checksumManifestFiles = @(
    'Coding/msgcore/resource/emoji/checksums.sha256'
)
$binaryExtensions = @('.png', '.jpg', '.jpeg', '.ico', '.pdf', '.zip', '.7z', '.gz', '.exe', '.dll', '.pdb', '.lib', '.obj', '.pyc')
$artifactPattern = '^(build|build-debug|build-release|build-demo|keys|decrypted|out)/|\.(db|db-wal|db-shm|wal|material|kvdb|kvdb-wal|mmkv)$|(^|/)integration_result\.txt$|(^|/)run_integration\.flag$'
$hexPattern = '(?<![0-9a-fA-F])[0-9a-fA-F]{32}(?:[0-9a-fA-F]{8}){0,3}(?![0-9a-fA-F])'
$digestLinePattern = '^[0-9a-fA-F]{64}  .+$'
$accountPattern = 'wxid_[0-9A-Za-z]{6,}'
$profilePattern = '[A-Za-z]:[\\/]+(?:[^\\/\r\n"'']+[\\/])*(?:Users|用户)[\\/]'
$accountDirectoryPattern = '[A-Za-z]:[\\/]+(?:[^\\/\r\n"'']+[\\/])*xwechat_files(?![A-Za-z0-9_])'
$phonePattern = '(?<!\d)1[3-9]\d{9}(?!\d)'
foreach ($relativeFile in $relativeFiles)
{
    if ($relativeFile -match $artifactPattern)
    {
        $violations.Add("${relativeFile}: artifact must not be tracked")
        continue
    }
    $extension = [System.IO.Path]::GetExtension($relativeFile).ToLowerInvariant()
    if ($binaryExtensions -contains $extension)
    {
        continue
    }
    $isSynthetic = $syntheticFixtureFiles -contains $relativeFile
    $fullPath = Join-Path $repoRoot $relativeFile
    if (-not (Test-Path -LiteralPath $fullPath -PathType Leaf))
    {
        continue
    }
    $lines = [System.IO.File]::ReadAllLines($fullPath)
    for ($index = 0; $index -lt $lines.Count; $index++)
    {
        $line = $lines[$index]
        $lineNumber = $index + 1
        if (($checksumManifestFiles -contains $relativeFile) -and ($line -match $digestLinePattern))
        {
            continue
        }
        foreach ($match in [regex]::Matches($line, $hexPattern))
        {
            if ($allowedHex -contains $match.Value)
            {
                continue
            }
            # A commit hash inside a download URL (codeload tar.gz/<sha>) is not key material.
            if ($line -match 'tar\.gz/[0-9a-fA-F]{32,40}')
            {
                continue
            }
            $violations.Add("${relativeFile}:${lineNumber}: hex key material")
        }
        if (-not $isSynthetic)
        {
            foreach ($match in [regex]::Matches($line, $accountPattern))
            {
                $violations.Add("${relativeFile}:${lineNumber}: account identifier")
            }
            foreach ($match in [regex]::Matches($line, $profilePattern))
            {
                $violations.Add("${relativeFile}:${lineNumber}: user profile path")
            }
            foreach ($match in [regex]::Matches($line, $accountDirectoryPattern))
            {
                $violations.Add("${relativeFile}:${lineNumber}: account directory path")
            }
        }
        foreach ($match in [regex]::Matches($line, $phonePattern))
        {
            $violations.Add("${relativeFile}:${lineNumber}: phone number")
        }
    }
}
if ($violations.Count -gt 0)
{
    foreach ($violation in $violations)
    {
        Write-Error $violation -ErrorAction Continue
    }
    exit 1
}
Write-Output 'secret check passed'
