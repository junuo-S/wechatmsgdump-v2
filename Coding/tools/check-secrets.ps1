$ErrorActionPreference = 'Stop'
$repoRoot = (& git rev-parse --show-toplevel).Trim()
$relativeFiles = & git -C $repoRoot ls-files
$violations = New-Object 'System.Collections.Generic.List[string]'
$allowedHex = @('000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f')
$binaryExtensions = @('.png', '.jpg', '.jpeg', '.ico', '.pdf', '.zip', '.7z', '.gz', '.exe', '.dll', '.pdb', '.lib', '.obj', '.pyc')
$artifactPattern = '^build/|^decrypted/|\.(db|db-wal|db-shm|wal|material|kvdb|kvdb-wal|mmkv)$'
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
        foreach ($match in [regex]::Matches($line, '(?<![0-9a-fA-F])[0-9a-fA-F]{64}(?![0-9a-fA-F])'))
        {
            if ($allowedHex -contains $match.Value)
            {
                continue
            }
            $violations.Add("${relativeFile}:${lineNumber}: hex key material")
        }
        foreach ($match in [regex]::Matches($line, 'wxid_[0-9A-Za-z]{10,}'))
        {
            $violations.Add("${relativeFile}:${lineNumber}: account identifier")
        }
        foreach ($match in [regex]::Matches($line, '[A-Za-z]:\\Users\\'))
        {
            $violations.Add("${relativeFile}:${lineNumber}: user profile path")
        }
        foreach ($match in [regex]::Matches($line, '(?<!\d)1[3-9]\d{9}(?!\d)'))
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
