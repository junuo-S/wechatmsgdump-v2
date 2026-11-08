$ErrorActionPreference = 'Stop'
$repoRoot = (& git rev-parse --show-toplevel).Trim()
$relativeFiles = & git -C $repoRoot ls-files 'Coding/*.h' 'Coding/*.hpp' 'Coding/*.cpp'
$relativeFiles = $relativeFiles | Where-Object { $_ -notmatch '^Coding/third_party/' }
$violations = New-Object 'System.Collections.Generic.List[string]'
foreach ($relativeFile in $relativeFiles)
{
    $fullPath = Join-Path $repoRoot $relativeFile
    $lines = [System.IO.File]::ReadAllLines($fullPath)
    $braceKinds = New-Object 'System.Collections.Generic.Stack[bool]'
    $pending = New-Object 'System.Text.StringBuilder'
    for ($index = 0; $index -lt $lines.Count; $index++)
    {
        $line = $lines[$index]
        $lineNumber = $index + 1
        $expanded = $line.Replace("`t", '    ')
        if ($expanded.Length -gt 160)
        {
            $violations.Add("${relativeFile}:${lineNumber}: line exceeds 160 columns")
        }
        if ($line.Trim().Length -eq 0)
        {
            if ($braceKinds.Count -gt 0 -and $braceKinds.Peek())
            {
                $violations.Add("${relativeFile}:${lineNumber}: blank line inside function")
            }
            continue
        }
        $inString = [char]0
        $escaped = $false
        for ($position = 0; $position -lt $line.Length; $position++)
        {
            $character = $line[$position]
            if ($inString -ne [char]0)
            {
                if ($escaped)
                {
                    $escaped = $false
                    continue
                }
                if ($character -eq [char]92)
                {
                    $escaped = $true
                    continue
                }
                if ($character -eq $inString)
                {
                    $inString = [char]0
                }
                continue
            }
            if ($character -eq [char]34 -or $character -eq [char]39)
            {
                $inString = $character
                [void]$pending.Append($character)
                continue
            }
            if ($character -eq [char]47 -and $position + 1 -lt $line.Length)
            {
                $nextCharacter = $line[$position + 1]
                if ($nextCharacter -eq [char]47 -or $nextCharacter -eq [char]42)
                {
                    $violations.Add("${relativeFile}:${lineNumber}: comment is forbidden")
                    break
                }
            }
            if ($character -eq [char]123)
            {
                $statement = $pending.ToString()
                $isFunction = ($statement -match '\)\s*(const|noexcept|override|final|\s)*$') -and ($statement -notmatch '\b(class|struct|namespace|enum|union)\b')
                $braceKinds.Push([bool]$isFunction)
                [void]$pending.Clear()
                continue
            }
            if ($character -eq [char]125)
            {
                if ($braceKinds.Count -gt 0)
                {
                    [void]$braceKinds.Pop()
                }
                [void]$pending.Clear()
                continue
            }
            if ($character -eq [char]59)
            {
                [void]$pending.Clear()
                continue
            }
            [void]$pending.Append($character)
        }
        if ($relativeFile -match '\.cpp$' -and $line -match '^\s*namespace\b')
        {
            $violations.Add("${relativeFile}:${lineNumber}: namespace block is forbidden in cpp")
        }
        if ($line -match '^#include\s*[<"](QtWidgets|QtGui|QIcon|QWidget|QPixmap)')
        {
            $violations.Add("${relativeFile}:${lineNumber}: UI include is forbidden")
        }
        if ($line -match '\bnew\s*\[' -or $line -match '\bmalloc\s*\(' -or $line -match '\bfree\s*\(' -or $line -match '\bdelete\s*\[')
        {
            $violations.Add("${relativeFile}:${lineNumber}: forbidden allocation")
        }
    }
}
$textFiles = & git -C $repoRoot ls-files
foreach ($relativeFile in $textFiles)
{
    if ($relativeFile -match '\.(png|jpg|jpeg|ico|svg|gif|webp|pdf|dll|lib|exe|pdb|qm|db|zip|bin)$')
    {
        continue
    }
    $fullPath = Join-Path $repoRoot $relativeFile
    if (-not (Test-Path $fullPath -PathType Leaf))
    {
        continue
    }
    $bytes = [System.IO.File]::ReadAllBytes($fullPath)
    if ($bytes.Length -eq 0)
    {
        continue
    }
    $trailingNewlines = 0
    for ($position = $bytes.Length - 1; $position -ge 0; $position--)
    {
        if ($bytes[$position] -eq 10)
        {
            $trailingNewlines++
            continue
        }
        if ($bytes[$position] -eq 13)
        {
            continue
        }
        break
    }
    if ($trailingNewlines -ne 1)
    {
        $violations.Add("${relativeFile}: file must end with exactly one newline")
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
Write-Output 'style check passed'
