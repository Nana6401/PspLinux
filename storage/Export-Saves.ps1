# Exports a read-only snapshot of a Street container. Never replaces an existing image.
param(
    [Parameter(Mandatory=$true)][string]$SaveFile,
    [string]$Destination = (Join-Path $PWD 'Street-files.img')
)
$ErrorActionPreference = 'Stop'
$source = (Resolve-Path -LiteralPath $SaveFile).ProviderPath
$inputStream = [System.IO.File]::OpenRead($source)
try {
    if ($inputStream.Length -ne (8MB + 1024)) { throw 'Unexpected container length' }
    foreach ($pair in @(@(0,'BEGIN'), @((8MB + 512),'END'))) {
        $inputStream.Position = $pair[0]
        $tag = [System.Text.Encoding]::ASCII.GetBytes('NUGGET-STREET-SAVE-01-' + $pair[1])
        foreach ($byte in $tag) {
            if ($inputStream.ReadByte() -ne $byte) { throw 'Missing Stage 4 marker' }
        }
        if ($inputStream.ReadByte() -ne 0) { throw 'Unexpected marker length' }
    }
    $inputStream.Position = 512
    $destStream = [System.IO.File]::Open([System.IO.Path]::GetFullPath($Destination),[System.IO.FileMode]::CreateNew,[System.IO.FileAccess]::Write)
    try {
        $buffer = [byte[]]::new(65536)
        $remaining = 8MB
        while ($remaining -gt 0) {
            $count = $inputStream.Read($buffer,0,[Math]::Min($remaining,$buffer.Length))
            if ($count -eq 0) { throw 'Unexpected end of file' }
            $destStream.Write($buffer,0,$count)
            $remaining -= $count
        }
    } finally { $destStream.Dispose() }
    Write-Output "Exported $Destination. Open this FAT image with 7-Zip."
} finally { $inputStream.Dispose() }
