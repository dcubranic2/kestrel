# ExtractImg.ps1 - extract all files from a FAT12/FAT16 disk image (.img)
# Works with floppy images (1.44 MB etc.) and small FAT16 hard-disk images
# without a partition table. Subfolders and long file names are supported.
#
# Usage (PowerShell or cmd):
#   powershell -ExecutionPolicy Bypass -File ExtractImg.ps1 blank.img
#   powershell -ExecutionPolicy Bypass -File ExtractImg.ps1 blank.img C:\out
# Default output folder: <image name>_files next to the image.

param(
    [Parameter(Mandatory = $true)][string]$Image,
    [string]$OutDir
)

$ErrorActionPreference = 'Stop'
$Image = (Resolve-Path $Image).Path
if (-not $OutDir) {
    $OutDir = Join-Path (Split-Path $Image) ([IO.Path]::GetFileNameWithoutExtension($Image) + '_files')
}
$b = [IO.File]::ReadAllBytes($Image)

function U16([int]$o) { return [int][BitConverter]::ToUInt16($b, $o) }
function U32([int]$o) { return [long][BitConverter]::ToUInt32($b, $o) }

# ---- boot sector (BPB) ----
$bps      = U16 11
$spc      = [int]$b[13]
$reserved = U16 14
$nfats    = [int]$b[16]
$rootEnt  = U16 17
$totSec   = U16 19
if ($totSec -eq 0) { $totSec = U32 32 }
$fatSz    = U16 22
if ($bps -notin 512, 1024, 2048, 4096 -or $spc -eq 0 -or $fatSz -eq 0) {
    throw "Not a FAT12/FAT16 image (or it has a partition table / is FAT32)."
}

$fatStart     = $reserved * $bps
$rootStart    = ($reserved + $nfats * $fatSz) * $bps
$rootSectors  = [math]::Ceiling($rootEnt * 32 / $bps)
$dataStart    = $rootStart + $rootSectors * $bps
$clusterBytes = $spc * $bps
$nClusters    = [math]::Floor(($totSec - ($reserved + $nfats * $fatSz + $rootSectors)) / $spc)
$isFat12      = $nClusters -lt 4085
$endMark      = if ($isFat12) { 0xFF8 } else { 0xFFF8 }

try   { $enc = [Text.Encoding]::GetEncoding(437) }   # DOS code page
catch { $enc = [Text.Encoding]::ASCII }

function NextCluster([int]$c) {
    if ($isFat12) {
        $o = $fatStart + [math]::Floor($c * 3 / 2)
        $v = [int]$b[$o] -bor ([int]$b[$o + 1] -shl 8)
        if ($c % 2) { return $v -shr 4 } else { return $v -band 0xFFF }
    }
    return U16 ($fatStart + $c * 2)
}

function ReadChain([int]$c) {
    $ms = New-Object IO.MemoryStream
    $steps = 0
    while ($c -ge 2 -and $c -lt $endMark -and $steps -le $nClusters) {
        $off = $dataStart + ($c - 2) * $clusterBytes
        if ($off + $clusterBytes -gt $b.Length) { break }
        $ms.Write($b, $off, $clusterBytes)
        $c = NextCluster $c
        $steps++
    }
    return ,$ms.ToArray()
}

function DosTime([int]$t, [int]$d) {
    try {
        $a = @(((($d -shr 9) -band 0x7F) + 1980), (($d -shr 5) -band 0xF), ($d -band 0x1F),
               (($t -shr 11) -band 0x1F), (($t -shr 5) -band 0x3F), (($t -band 0x1F) * 2))
        return New-Object DateTime -ArgumentList $a
    } catch { return $null }
}

$script:count = 0

function ExtractDir([byte[]]$dir, [string]$target) {
    New-Item -ItemType Directory -Force -Path $target | Out-Null
    $lfn = @{}
    for ($i = 0; $i + 32 -le $dir.Length; $i += 32) {
        $first = $dir[$i]
        if ($first -eq 0x00) { break }                 # end of directory
        if ($first -eq 0xE5) { $lfn = @{}; continue }  # deleted
        $attr = $dir[$i + 11]

        if ($attr -eq 0x0F) {                          # long file name part
            $seq = $first -band 0x1F
            $chars = New-Object byte[] 26
            [Array]::Copy($dir, $i + 1, $chars, 0, 10)
            [Array]::Copy($dir, $i + 14, $chars, 10, 12)
            [Array]::Copy($dir, $i + 28, $chars, 22, 4)
            $lfn[$seq] = [Text.Encoding]::Unicode.GetString($chars)
            continue
        }
        if ($attr -band 0x08) { $lfn = @{}; continue } # volume label

        $nameBytes = [byte[]]$dir[$i..($i + 7)]
        if ($nameBytes[0] -eq 0x05) { $nameBytes[0] = 0xE5 }
        $base = $enc.GetString($nameBytes).TrimEnd()
        $ext  = $enc.GetString([byte[]]$dir[($i + 8)..($i + 10)]).TrimEnd()
        $name = if ($ext) { "$base.$ext" } else { $base }

        if ($lfn.Count -gt 0) {
            $long = ''
            foreach ($k in ($lfn.Keys | Sort-Object)) { $long += $lfn[$k] }
            $long = ($long -split [char]0)[0]
            if ($long) { $name = $long }
        }
        $lfn = @{}
        if ($base -eq '.' -or $base -eq '..') { continue }

        $name  = $name -replace '[<>:"/\\|?*]', '_'
        $path  = Join-Path $target $name
        $start = [int][BitConverter]::ToUInt16($dir, $i + 26)
        $size  = [long][BitConverter]::ToUInt32($dir, $i + 28)
        $when  = DosTime ([BitConverter]::ToUInt16($dir, $i + 22)) ([BitConverter]::ToUInt16($dir, $i + 24))

        if ($attr -band 0x10) {                        # subdirectory
            Write-Host "  [dir] $name"
            ExtractDir (ReadChain $start) $path
        } else {
            $data = ReadChain $start
            if ($size -lt $data.Length) {
                $cut = New-Object byte[] $size
                [Array]::Copy($data, $cut, $size)
                $data = $cut
            }
            [IO.File]::WriteAllBytes($path, $data)
            if ($when) { (Get-Item $path).LastWriteTime = $when }
            Write-Host ("  {0,-24} {1,9} bytes" -f $name, $size)
            $script:count++
        }
    }
}

$root = New-Object byte[] ($rootEnt * 32)
[Array]::Copy($b, $rootStart, $root, 0, $root.Length)

Write-Host "Image:  $Image  ($(if ($isFat12) {'FAT12'} else {'FAT16'}))"
Write-Host "Output: $OutDir"
ExtractDir $root $OutDir
Write-Host "Done: $script:count file(s) extracted."
